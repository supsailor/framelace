// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <sessionlog.h>
#include <chiaki/log.h>

#include <QStandardPaths>
#include <QDir>
#include <QRegularExpression>
#include <QDateTime>
#include <QFile>
#include <QPair>
#include <QVector>
#include <QThread>
#include <QWaitCondition>
#include <deque>
#include <utility>

static void LogCb(ChiakiLogLevel level, const char *msg, void *user);
static QString SanitizeLogMessage(const QString &msg);

// Consumers own the file and console. Producers only copy bounded messages.
class LabLogWriter final : public QThread
{
    struct Entry { qint64 time; ChiakiLogLevel level; QByteArray message; };
    QString path;
    bool sanitize;
    QMutex mutex;
    QWaitCondition ready;
    std::deque<Entry> queue;
    unsigned skipped = 0;
    bool stopping = false;

    void run() override
    {
        QFile file(path);
        if(!path.isEmpty() && !file.open(QIODevice::WriteOnly | QIODevice::Append))
            chiaki_log_cb_print(CHIAKI_LOG_ERROR, "Cannot open session log", nullptr);
        for(;;) {
            std::deque<Entry> batch;
            unsigned dropped;
            bool final;
            {
                QMutexLocker lock(&mutex);
                while(queue.empty() && !stopping) ready.wait(&mutex);
                if(!stopping && queue.size() < 128) ready.wait(&mutex, 40);
                batch.swap(queue);
                dropped = std::exchange(skipped, 0u);
                final = stopping;
            }
            QByteArray bytes;
            if(dropped) bytes += QByteArray("[lab13] log_dropped=") + QByteArray::number(dropped) + '\n';
            for(const auto &e : batch) {
                QString message = QString::fromUtf8(e.message);
                if(sanitize) message = SanitizeLogMessage(message);
                const auto utf8 = message.toUtf8();
                chiaki_log_cb_print(e.level, utf8.constData(), nullptr);
                if(file.isOpen()) {
                    const auto stamp = QDateTime::fromMSecsSinceEpoch(e.time).toString("yyyy-MM-dd HH:mm:ss:zzzzzz");
                    bytes += QString("[%1] [%2] %3\n").arg(stamp, QString(chiaki_log_level_char(e.level)), message).toLocal8Bit();
                }
            }
            if(file.isOpen() && !bytes.isEmpty()) {
                if(file.write(bytes)!=bytes.size() || !file.flush()) {
                    file.close();
                    chiaki_log_cb_print(CHIAKI_LOG_ERROR, "Session log write failed", nullptr);
                }
            }
            if(final) return;
        }
    }
public:
    LabLogWriter(QString filename, bool clean) : path(std::move(filename)), sanitize(clean) { start(); }
    ~LabLogWriter() override {
        { QMutexLocker lock(&mutex); stopping = true; ready.wakeOne(); }
        wait();
    }
    void post(ChiakiLogLevel level, const char *message) {
        QMutexLocker lock(&mutex);
        const size_t limit = level == CHIAKI_LOG_ERROR ? 1024 : 960;
        if(queue.size() >= limit || qstrlen(message)>16384) { ++skipped; return; }
        queue.push_back({QDateTime::currentMSecsSinceEpoch(), level, QByteArray(message)});
        if(queue.size()==1 || queue.size()==128) ready.wakeOne();
    }
};

SessionLog::SessionLog(StreamSession *session, uint32_t level_mask, const QString &filename, bool sanitize)
	: session(session), shutdown(false), sanitize(sanitize)
{
	chiaki_log_init(&log, level_mask, LogCb, this);

	writer.reset(new LabLogWriter(filename, sanitize));
	CHIAKI_LOGI(&log, "[lab13] asynchronous logging enabled");
	CHIAKI_LOGI(&log, "Chiaki Version " CHIAKI_VERSION);
}

SessionLog::~SessionLog()
{
	PrepareShutdown();
}

void SessionLog::PrepareShutdown()
{
    std::unique_ptr<LabLogWriter> retiring;
    {
        QMutexLocker lock(&file_mutex);
        shutdown.storeRelaxed(true);
        retiring = std::move(writer);
    }
}

void SessionLog::Log(ChiakiLogLevel level, const char *msg)
{
    QMutexLocker lock(&file_mutex);
    if(writer && !shutdown.loadRelaxed() && msg) writer->post(level, msg);
}

class SessionLogPrivate
{
	public:
		static void Log(SessionLog *log, ChiakiLogLevel level, const char *msg) { log->Log(level, msg); }
};

static void LogCb(ChiakiLogLevel level, const char *msg, void *user)
{
	auto log = reinterpret_cast<SessionLog *>(user);
	SessionLogPrivate::Log(log, level, msg);
}

// Heap-allocated regexes that intentionally outlive static destruction,
// preventing use-after-free when background threads (e.g. takion) log
// while the process is shutting down.
static const QRegularExpression &sanitize_ipv4_re()
{
	static const auto *re = new QRegularExpression(
		R"(\b(?:(?:25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\.){3}(?:25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\b)");
	return *re;
}
static const QRegularExpression &sanitize_ipv6_re()
{
	static const auto *re = new QRegularExpression(
		R"((?<![0-9A-Za-z])\[?(?:(?:[0-9A-Fa-f]{1,4}:){3,7}[0-9A-Fa-f]{1,4}|(?:[0-9A-Fa-f]{0,4}:){0,7}::(?:[0-9A-Fa-f]{0,4}:){0,7}[0-9A-Fa-f]{0,4})\]?(?![0-9A-Za-z]))");
	return *re;
}
static const QRegularExpression &sanitize_labeled_secret_re()
{
	static const auto *re = new QRegularExpression(
		R"((((?:console|host|server|session|account|psn|public|remote)\s+(?:id|ip|address)|duid)\s*:\s*)([^\s,;]+))",
		QRegularExpression::CaseInsensitiveOption);
	return *re;
}
static const QRegularExpression &sanitize_session_id_token_re()
{
	static const auto *re = new QRegularExpression(
		R"((session\s+id\s+)([A-Za-z0-9+/=_-]{8,}))",
		QRegularExpression::CaseInsensitiveOption);
	return *re;
}
static const QRegularExpression &sanitize_uuid_re()
{
	static const auto *re = new QRegularExpression(
		R"(\b[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[1-5][0-9a-fA-F]{3}-[89abAB][0-9a-fA-F]{3}-[0-9a-fA-F]{12}\b)");
	return *re;
}
static const QRegularExpression &sanitize_long_hex_re()
{
	static const auto *re = new QRegularExpression(
		R"(\b[a-fA-F0-9]{16,}\b)");
	return *re;
}
static const QRegularExpression &sanitize_account_id_re()
{
	static const auto *re = new QRegularExpression(
		R"((account(?:_id)?\s*=\s*)([^\s,;]+))", QRegularExpression::CaseInsensitiveOption);
	return *re;
}
static const QRegularExpression &sanitize_duid_re()
{
	static const auto *re = new QRegularExpression(
		R"((duid\s*=\s*)([^\s,;]+))", QRegularExpression::CaseInsensitiveOption);
	return *re;
}
static const QRegularExpression &sanitize_session_id_eq_re()
{
	static const auto *re = new QRegularExpression(
		R"((session\s+id\s*=\s*)([^\s,;]+))", QRegularExpression::CaseInsensitiveOption);
	return *re;
}

static QString SanitizeLogMessage(const QString &msg)
{
	QString sanitized = msg;

	sanitized.replace(sanitize_ipv4_re(), QStringLiteral("<redacted-ipv4>"));
	sanitized.replace(sanitize_ipv6_re(), QStringLiteral("<redacted-ipv6>"));
	sanitized.replace(sanitize_labeled_secret_re(), QStringLiteral("\\1<redacted>"));
	sanitized.replace(sanitize_account_id_re(), QStringLiteral("\\1<redacted>"));
	sanitized.replace(sanitize_duid_re(), QStringLiteral("\\1<redacted>"));
	sanitized.replace(sanitize_session_id_eq_re(), QStringLiteral("\\1<redacted>"));
	sanitized.replace(sanitize_session_id_token_re(), QStringLiteral("\\1<redacted>"));
	sanitized.replace(sanitize_uuid_re(), QStringLiteral("<redacted-uuid>"));

	// Catch unlabeled long hex identifiers, which commonly occur in console IDs and device UIDs.
	sanitized.replace(sanitize_long_hex_re(), QStringLiteral("<redacted-hex>"));

	return sanitized;
}

#define KEEP_LOG_FILES_COUNT 5

QString GetLogBaseDir()
{
	auto base_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	if(base_dir.isEmpty())
		return QString();

	QDir dir(base_dir);
	if(!dir.mkpath("log"))
		return QString();
	if(!dir.cd("log"))
		return QString();

	return dir.absolutePath();
}

QString CreateLogFilename()
{
	static const QString date_format = "yyyy-MM-dd_HH-mm-ss-zzzzzz";
	static const QString session_log_wildcard = "framelace_session_*.log";
	static const QRegularExpression session_log_regex("framelace_session_(.*).log");

	QString dir_str = GetLogBaseDir();
	if(dir_str.isEmpty())
		return QString();
	QDir dir = QDir(dir_str);

	dir.setNameFilters({ session_log_wildcard });
	auto existing_files = dir.entryList();
	QVector<QPair<QString, QDateTime>> existing_files_date;
	existing_files_date.resize(existing_files.count());
	std::transform(existing_files.begin(), existing_files.end(), existing_files_date.begin(), [](const QString &filename) {
		QDateTime date;
		auto match = session_log_regex.match(filename);
		if(match.hasMatch())
			date = QDateTime::fromString(match.captured(1), date_format);
		return QPair<QString, QDateTime>(filename, date);
	});
	std::sort(existing_files_date.begin(), existing_files_date.end(), [](const QPair<QString, QDateTime> &a, const QPair<QString, QDateTime> &b) {
		return a.second > b.second;
	});

	for(int i=KEEP_LOG_FILES_COUNT; i<existing_files_date.count(); i++)
	{
		const auto &pair = existing_files_date[i];
		if(!pair.second.isValid())
			break;
		dir.remove(pair.first);
	}

	QString filename = "framelace_session_" + QDateTime::currentDateTime().toString(date_format) + ".log";
	return dir.absoluteFilePath(filename);
}
