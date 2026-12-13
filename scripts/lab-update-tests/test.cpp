// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <QtCore>
#include <QtNetwork>
// White-box test of the actual updater. No real network calls or installer.
#include "updater.h"
#define CHECK(expr) do { if (!(expr)) qFatal("Failed: %s", #expr); } while (false)

class Reply final : public QNetworkReply {
    QByteArray data;
public:
    explicit Reply(QByteArray body) : data(body) { open(ReadOnly); setFinished(true); }
    void abort() override { close(); }
    qint64 bytesAvailable() const override { return data.size()+QNetworkReply::bytesAvailable(); }
    qint64 readData(char *dst, qint64 n) override {
        if (data.isEmpty()) return -1;
        n = std::min<qint64>(n, data.size());
        memcpy(dst, data.constData(), n);
        data.remove(0,n);
        return n;
    }
};
static QJsonObject release(QString v, bool draft=false, QString host="github.com", int digits=64) {
    QString name = "Framelace-RTX-Lab-"+v+"-Windows-x64-setup.exe";
    QString tag = "lab-v"+v;
    QString url = "https://"+host+"/supsailor/framelace-rtx/releases/download/"+tag+"/"+name;
    QJsonObject asset{{"name",name},{"browser_download_url",url},{"digest","sha256:"+QString(digits,QChar('a'))}};
    return {{"tag_name",tag},{"prerelease",true},{"draft",draft},{"assets",QJsonArray{asset}}};
}
struct UpdateFixture {
static int run(int argc, char **argv) {
    QCoreApplication app(argc,argv);
    Updater u;
    bool playing = true;
    u.sessionActive = [&]{ return playing; };
    u.check();
    CHECK(u.state()=="idle");
    auto feed = [&](QJsonArray list) {
        u.onReleaseReply(new Reply(QJsonDocument(list).toJson()));
    };
    feed({release("13.0.0"),release("13.1.0"),release("13.1.1",true),
          release("13.2.0",false,"invalid.example"),release("13.3.0",false,"github.com",63)});
    CHECK(u.state()=="current");
    feed({release("13.1.2"),release("13.1.10"),release("13.1.3")});
    CHECK(u.latestVersion()=="13.1.10" && u.state()=="available");
    u.install();
    CHECK(!u.download);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    auto finish = [&] {
        u.download_file.setFileName(tmp.filePath("payload.bin"));
        CHECK(u.download_file.open(QIODevice::WriteOnly));
        u.download = new Reply("not an executable");
        u.hash.reset();
        u.onDownloadFinished();
        CHECK(!u.download_file.exists());
    };
    finish();
    CHECK(u.state()=="available");
    playing=false;
    finish();
    CHECK(u.state()=="error" && u.errorString().contains("checksum"));
    u.onReleaseReply(new Reply("invalid"));
    CHECK(u.state()=="error" && u.errorString().contains("release list"));
    qInfo() << "Lab update tests passed";
    return 0;
}
};
int main(int argc, char **argv) { return UpdateFixture::run(argc,argv); }
