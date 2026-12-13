// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include "updater.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>
#include <QVersionNumber>

#ifndef FRAMELACE_VERSION
#define FRAMELACE_VERSION "0.0.0"
#endif

#ifdef Q_OS_WIN
static const char *kLatestReleaseUrl = "https://api.github.com/repos/supsailor/framelace-rtx/releases?per_page=50";
#else
static const char *kLatestReleaseUrl = "https://api.github.com/repos/supsailor/framelace-rtx/releases/latest";
#endif

static QVersionNumber versionFromTag(const QString &tag)
{
    static const QRegularExpression re(QStringLiteral("(\\d+)\\.(\\d+)\\.(\\d+)"));
    const auto m = re.match(tag);
    if (!m.hasMatch())
        return {};
    return QVersionNumber(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
}

// The first "### " heading of the release notes, e.g. "New in 1.4.1: faster recovery".
static QString summaryFromNotes(const QString &body)
{
    for (const QString &line : body.split('\n')) {
        const QString t = line.trimmed();
        if (t.startsWith(QStringLiteral("### ")))
            return t.mid(4).trimmed();
    }
    return {};
}

Updater::Updater(QObject *parent)
    : QObject(parent)
    , net(new QNetworkAccessManager(this))
{
    if (supported()) {
        QTimer::singleShot(4000, this, &Updater::check);
        // The app may stay open for days: look again every few hours. A found
        // update stays on screen until it is installed.
        auto *again = new QTimer(this);
        again->setInterval(6 * 60 * 60 * 1000);
        connect(again, &QTimer::timeout, this, [this]() {
            if (state_ == QStringLiteral("idle") || state_ == "current" || state_ == "error")
                check();
        });
        again->start();
    }
}

QString Updater::currentVersion() const
{
    return QStringLiteral(FRAMELACE_VERSION);
}

bool Updater::supported() const
{
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    return true;
#else
    return false;
#endif
}

void Updater::setState(const QString &s)
{
    state_ = s;
    emit changed();
}

void Updater::fail(const QString &message)
{
    error_string = message;
    setState(QStringLiteral("error"));
}

void Updater::check()
{
    if (state_ == QStringLiteral("checking") || state_ == QStringLiteral("downloading") || state_ == QStringLiteral("installing"))
        return;
    if (sessionActive && sessionActive()) return;
    latest_version.clear();
    asset_url.clear();
    error_string.clear();
    setState(QStringLiteral("checking"));
    QNetworkRequest req{QUrl(QString::fromLatin1(kLatestReleaseUrl))};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Framelace-Updater"));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    QNetworkReply *reply = net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onReleaseReply(reply); });
}

void Updater::onReleaseReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        fail(tr("Could not check for updates: %1").arg(reply->errorString()));
        return;
    }
#ifdef Q_OS_WIN
    const auto doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isArray()) { fail(tr("Invalid release list")); return; }
    QVersionNumber best = QVersionNumber::fromString(currentVersion());
    static const QRegularExpression tagPattern(QStringLiteral("^lab-v([1-9][0-9]{0,3}\\.[0-9]{1,4}\\.[0-9]{1,4})$"));
    static const QRegularExpression digestPattern(QStringLiteral("^sha256:[a-f0-9]{64}$"));
    for (const auto &entry : doc.array()) {
        const auto release = entry.toObject();
        if (release.value("draft").toBool()) continue;
        const auto tag = release.value("tag_name").toString();
        const auto match = tagPattern.match(tag);
        if (!match.hasMatch()) continue;
        const auto version = QVersionNumber::fromString(match.captured(1));
        if (QVersionNumber::compare(version,best) <= 0) continue;
        const auto name = QStringLiteral("Framelace-RTX-Lab-%1-Windows-x64-setup.exe").arg(version.toString());
        const auto expected = QStringLiteral("https://github.com/supsailor/framelace-rtx/releases/download/") + tag + "/" + name;
        for (const auto &item : release.value("assets").toArray()) {
            const auto asset = item.toObject();
            const auto digest = asset.value("digest").toString();
            if (asset.value("name").toString() != name || asset.value("browser_download_url").toString() != expected
                || !digestPattern.match(digest).hasMatch()) continue;
            best = version;
            asset_name = name;
            asset_url = QUrl(expected);
            asset_sha256 = digest.mid(7).toLatin1();
            latest_version = best.toString();
            summary_ = summaryFromNotes(release.value("body").toString()).left(120);
            if (summary_.isEmpty()) summary_ = tr("Lab preview · Restart required");
            break;
        }
    }
    progress_ = 0.0;
    setState(latest_version.isEmpty() ? QStringLiteral("current") : QStringLiteral("available"));
#else
    const QJsonObject rel = QJsonDocument::fromJson(reply->readAll()).object();
    const QString tag = rel.value(QStringLiteral("tag_name")).toString();
    const QVersionNumber latest = versionFromTag(tag);
    const QVersionNumber current = QVersionNumber::fromString(currentVersion());
    if (latest.isNull() || rel.value(QStringLiteral("draft")).toBool() || rel.value(QStringLiteral("prerelease")).toBool()
        || QVersionNumber::compare(latest, current) <= 0) {
        setState(QStringLiteral("idle"));
        return;
    }

    asset_url.clear();
    asset_sha256.clear();
    for (const QJsonValue &v : rel.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject a = v.toObject();
        const QString name = a.value(QStringLiteral("name")).toString();
#if defined(Q_OS_MACOS)
        const bool match = name.endsWith(QStringLiteral(".dmg"), Qt::CaseInsensitive) && name.contains(QStringLiteral("macos"), Qt::CaseInsensitive);
#elif defined(Q_OS_WIN)
        const bool match = name.endsWith(QStringLiteral("-setup.exe"), Qt::CaseInsensitive);
#else
        const bool match = false;
#endif
        if (!match)
            continue;
        const QString digest = a.value(QStringLiteral("digest")).toString();
        if (!digest.startsWith(QStringLiteral("sha256:")))
            continue; // never install a file we cannot check
        asset_name = name;
        asset_url = QUrl(a.value(QStringLiteral("browser_download_url")).toString());
        asset_sha256 = digest.mid(7).toLower().toLatin1();
        break;
    }
    if (!asset_url.isValid() || asset_sha256.isEmpty()) {
        setState(QStringLiteral("idle"));
        return;
    }
    latest_version = latest.toString();
    summary_ = summaryFromNotes(rel.value(QStringLiteral("body")).toString());
    error_string.clear();
    progress_ = 0.0;
    setState(QStringLiteral("available"));
#endif
}

void Updater::dismiss()
{
    if (state_ == QStringLiteral("available") || state_ == QStringLiteral("error"))
        setState(QStringLiteral("idle"));
}

void Updater::install()
{
    if (state_ != QStringLiteral("available") && state_ != QStringLiteral("error"))
        return;
    if ((sessionActive && sessionActive()) || !asset_url.isValid())
        return;

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QStringLiteral("/framelace-update");
    if (!QDir().mkpath(dir)) { fail(tr("Update folder unavailable")); return; }
    download_file.setFileName(dir + QStringLiteral("/") + QUuid::createUuid().toString(QUuid::WithoutBraces) + "-" + QFileInfo(asset_name).fileName());
    if (!download_file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        fail(tr("Could not save the update"));
        return;
    }
    hash.reset();
    progress_ = 0.0;
    error_string.clear();
    setState(QStringLiteral("downloading"));

    QNetworkRequest req(asset_url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Framelace-Updater"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(60000);
    download = net->get(req);
    connect(download, &QNetworkReply::readyRead, this, [this]() {
        const QByteArray chunk = download->readAll();
        hash.addData(chunk);
        if (download_file.write(chunk) != chunk.size()) download->abort();
    });
    connect(download, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        if (total > 0) {
            progress_ = double(got) / double(total);
            emit changed();
        }
    });
    connect(download, &QNetworkReply::finished, this, &Updater::onDownloadFinished);
}

void Updater::onDownloadFinished()
{
    QNetworkReply *reply = download;
    download = nullptr;
    reply->deleteLater();
    const QByteArray rest = reply->readAll();
    hash.addData(rest);
    const bool saved = download_file.write(rest) == rest.size() && download_file.flush();
    download_file.close();

    if (reply->error() != QNetworkReply::NoError) {
        download_file.remove();
        fail(tr("Download failed: %1").arg(reply->errorString()));
        return;
    }
    if (sessionActive && sessionActive()) {
        download_file.remove();
        setState(QStringLiteral("available"));
        return;
    }
    QFile persisted(download_file.fileName());
    QCryptographicHash disk(QCryptographicHash::Sha256);
    const bool verified = saved && persisted.open(QIODevice::ReadOnly) && disk.addData(&persisted)
        && disk.result().toHex() == asset_sha256;
    persisted.close();
    if (!verified || hash.result().toHex() != asset_sha256) {
        download_file.remove();
        fail(tr("The download did not match its checksum, so it was not installed"));
        return;
    }
    progress_ = 1.0;
    setState(QStringLiteral("installing"));
    if (launchInstaller(download_file.fileName()))
        QTimer::singleShot(300, qApp, &QCoreApplication::quit);
}

bool Updater::launchInstaller(const QString &file)
{
#if defined(Q_OS_MACOS)
    // .../Name.app/Contents/MacOS -> .../Name.app
    QDir d(QCoreApplication::applicationDirPath());
    d.cdUp();
    d.cdUp();
    const QString app = d.absolutePath();
    if (!app.endsWith(QStringLiteral(".app")) || !QFileInfo(QFileInfo(app).absolutePath()).isWritable()) {
        fail(tr("Move Framelace to a folder you can write to, such as Applications, and try again"));
        return false;
    }
    // Wait for this process to quit, copy the new app from the disk image over this one, reopen it.
    const QString script = QFileInfo(file).absolutePath() + QStringLiteral("/install.sh");
    QFile f(script);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(tr("Could not prepare the update"));
        return false;
    }
    f.write(R"SH(#!/bin/bash
PID="$1"; DMG="$2"; APP="$3"
while kill -0 "$PID" 2>/dev/null; do sleep 0.3; done
MNT="$(mktemp -d)"
hdiutil attach -nobrowse -readonly -mountpoint "$MNT" "$DMG" >/dev/null || { open "$APP"; exit 1; }
SRC="$(find "$MNT" -maxdepth 1 -name '*.app' | head -n 1)"
NEW="$APP.new"; OLD="$APP.old"
rm -rf "$NEW" "$OLD"
if [ -n "$SRC" ] && ditto "$SRC" "$NEW"; then
  hdiutil detach "$MNT" -quiet
  mv "$APP" "$OLD" && mv "$NEW" "$APP" && rm -rf "$OLD"
  [ -d "$APP" ] || mv "$OLD" "$APP"
else
  hdiutil detach "$MNT" -quiet
  rm -rf "$NEW"
fi
rm -f "$DMG"
open "$APP"
)SH");
    f.close();
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    const bool ok = QProcess::startDetached(QStringLiteral("/bin/bash"),
        { script, QString::number(QCoreApplication::applicationPid()), file, app });
    if (!ok)
        fail(tr("Could not start the update"));
    return ok;
#elif defined(Q_OS_WIN)
    // The installer replaces this install and reopens the app (see scripts/framelace.iss).
    const bool ok = QProcess::startDetached(file,
        { QStringLiteral("/VERYSILENT"), QStringLiteral("/REOPEN=1"), QStringLiteral("/DIR=") + QDir::toNativeSeparators(QCoreApplication::applicationDirPath()), QStringLiteral("/SUPPRESSMSGBOXES"), QStringLiteral("/NORESTART"), QStringLiteral("/SP-") });
    if (!ok)
        fail(tr("Could not start the installer"));
    return ok;
#else
    Q_UNUSED(file);
    return false;
#endif
}
