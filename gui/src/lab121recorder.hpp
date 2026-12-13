// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once
#include <chiaki/time.h>
#include <QThread>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <atomic>
#include <algorithm>
#include <QMutex>
#include <QStringList>
#include <cmath>
#include <deque>
#include <vector>

class Lab121Recorder final : public QThread {
    struct Sample { double t; QString line; };
    const QString name;
    const uint64_t origin = chiaki_time_now_monotonic_us();
    QMutex guard;
    std::deque<Sample> pending;
    std::atomic<unsigned> dropped{0};
    std::atomic<bool> stopRequested{false};
    QString profile, pendingProfile;
    QJsonObject totals;
    std::deque<QJsonObject> recent;
    std::deque<QJsonArray> traces;
    std::vector<double> onsets;
    double until = -1, worst = 0, lastWait = -1;
    double weightedLatency = 0, updates = 0, measuredSeconds = 0;
    qint64 latencySamples = 0;
    int gaps = 0, longGaps = 0, failures = 0, recoveries = 0;
    unsigned discarded = 0;
    const QRegularExpression fields{QStringLiteral("([a-z0-9_]+)= *([0-9]+[.]?[0-9]*)")};

    double now() const { return (chiaki_time_now_monotonic_us() - origin) / 1000000.0; }
    void consume(const Sample &sample) {
        const auto &s = sample.line;
        QJsonObject item;
        auto matches = fields.globalMatch(s);
        while(matches.hasNext()) {
            auto m = matches.next();
            const auto key = m.captured(1);
            if(key != "profile") item.insert(key,m.captured(2).toDouble());
        }
        if(item.contains("input_v")) {
            if(!totals.value("input").toObject().value("final_input").toInt())
                totals.insert("input", item);
            return;
        }
        double t = sample.t;
        if(item.contains("t_us")) t = (item.take("t_us").toDouble() - double(origin))/1e6;
        if(t < 0) return;
        const double gap = item.value("gap_us").toDouble()/1e3;
        const double begin = t - gap/1000;
        QString stage = "stats";
        if(s.startsWith("[lab12] stage=")) stage=s.section('=',1,1).section(' ',0,0);
        else if(s.startsWith("FEC failed, waiting")) { stage="wait"; lastWait=t; }
        else if(s=="FEC failed") { stage="fec"; ++failures; }
        else if(s.startsWith("Received IDR frame")) {
            stage="resume";
            if(lastWait>=0){item["wait_ms"]=(t-lastWait)*1000; ++recoveries; lastWait=-1;}
        }
        for(const auto &key : {"requested_kbps","fast_retry","initial_rtt_us","received_mbps","loss","multiplier","screen_hz"})
            if(item.contains(key)) totals.insert(key,item.value(key));
        if(s.startsWith("[fgmeasure]") && t>11) {
            double rate=item.value("present_rate").toDouble();
            if(rate>0) {
                updates+=item.value("img_n").toDouble();
                measuredSeconds+=item.value("presents").toDouble()/rate;
            }
            int n=item.value("lat_n").toInt();
            latencySamples+=n;
            weightedLatency+=n*item.value("lat_avg_ms").toDouble();
        }
        bool present=stage=="present" && gap>50 && begin>=10;
        if(present) {
            ++gaps;
            worst=qMax(worst,gap);
            if(gap>100) {
                ++longGaps;
                if(onsets.empty() || begin-onsets.back()>1) {
                    if(onsets.size()<8192) onsets.push_back(begin);
                    else ++discarded;
                }
            }
        }
        item["stage"]=stage;
        item["sec"]=t;
        const bool trigger=present || stage=="fec" || stage=="wait";
        if(trigger) {
            if(begin-2>until) {
                if(traces.size()>=256){traces.pop_front(); ++discarded;}
                traces.emplace_back();
                for(const auto &e:recent)
                    if(e.value("sec").toDouble()>=begin-2) traces.back().append(e);
            } else if(t>until && !traces.empty()) {
                for(const auto &e:recent)
                    if(e.value("sec").toDouble()>until && traces.back().size()<512) traces.back().append(e);
            }
            until=qMax(until,t+2);
        }
        if(!traces.empty() && t<=until) {
            if(traces.back().size()<512) traces.back().append(item);
            else ++discarded;
        }
        recent.push_back(item);
        while(recent.size()>256 || t-recent.front().value("sec").toDouble()>5) recent.pop_front();
    }
    QJsonObject detect(double duration) const {
        const double mid=(duration+10)/2;
        double best=0, period=0, phase=0;
        int n=0, hits=0;
        for(double t:onsets) if(t<mid) ++n;
        if(n<5 || int(onsets.size())-n<3) return {};
        for(int p : {15,30,60,120}) {
            std::vector<int> bins(p*10);
            for(double t:onsets) if(t<mid) ++bins[int(t*10)%(p*10)];
            int peak=0, idx=0;
            for(int i=0;i<p*10;++i) {
                int count=0;
                for(int j=-10;j<=10;++j) count+=bins[(i+j+p*10)%(p*10)];
                if(count>peak){peak=count;idx=i;}
            }
            double center=(idx+0.5)/10.;
            std::vector<double> dev;
            for(double t:onsets) if(t<mid && std::abs(std::remainder(t-center,p))<=1.05)
                dev.push_back(std::remainder(t-center,p));
            if(dev.empty()) continue;
            std::sort(dev.begin(),dev.end());
            center+=dev[dev.size()/2];
            int count=0,cycles=0,last=-999;
            for(double t:onsets) if(t<mid && std::abs(std::remainder(t-center,p))<=1) {
                int k=int(std::round((t-center)/p));
                if(k!=last){++cycles;last=k;}
                ++count;
            }
            const double score=count*double(cycles)/qMax(1.,std::ceil((mid-center)/p)-std::ceil((10-center)/p));
            if(cycles>=5 && count>=0.7*n && score>best) {
                best=score;period=p;phase=center;hits=count;
            }
        }
        if(!period) return {};
        int ok=0,cycles=0,last=-999;
        for(double t:onsets) if(t>=mid && std::abs(std::remainder(t-phase,period))<=1) {
            int k=int(std::round((t-phase)/period));
            if(k!=last){++cycles;last=k;}
            ++ok;
        }
        int tests=int(onsets.size())-n;
        if(cycles<3 || ok<0.7*tests) return {};
        return {{"period_s",period},{"phase_s",std::fmod(phase+period,period)},{"fit_hits",hits},
            {"fit_count",n},{"validation_hits",ok},{"validation_count",tests}};
    }
    void save(bool final) {
        if(profile.isEmpty())return;
        QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
        const QString sub="Lab121/"+profile;
        if(!dir.mkpath(sub) || !dir.cd(sub)) return;
        const double duration=now();
        totals["build"]="12.1.1";
        totals["seconds"]=duration;
        totals["final"]=final;
        totals["gaps50"]=gaps;
        totals["gaps100"]=longGaps;
        totals["worst_ms"]=worst;
        totals["fec_failures"]=failures;
        totals["recovered"]=recoveries;
        totals["dropped"]=int(dropped.load());
        totals["truncated"]=int(discarded);
        totals["pattern"]=detect(duration);
        if(measuredSeconds>0) totals["image_hz"]=updates/measuredSeconds;
        if(latencySamples>0) totals["client_ms"]=weightedLatency/latencySamples;
        auto write=[&](QString suffix,const QJsonDocument &doc) {
            QSaveFile f(dir.filePath(name+suffix));
            if(!f.open(QIODevice::WriteOnly))return false;
            const auto bytes=doc.toJson(QJsonDocument::Compact);
            return bytes.size()<=10485760 && f.write(bytes)==bytes.size() && f.commit();
        };
        QJsonArray groups;
        for(const auto &g:traces)groups.append(g);
        if(!write(".trace.json",QJsonDocument(groups)))totals["trace_failed"]=true;
        const QString summary = duration<60 ? ".short.json" : ".summary.json";
        if(!write(summary,QJsonDocument(totals)))return;
        if(duration>=60)dir.remove(name+".short.json");
        if(!final)return;
        for(const QString &suffix:{QString(".trace.json"),QString(".summary.json"),QString(".short.json")}) {
            const auto names=dir.entryList(QStringList{"framelace_session_*"+suffix},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::Reversed);
            for(int i=suffix==".trace.json"?5:suffix==".short.json"?10:50;i<names.size();++i)
                if(!dir.exists(names[i]+".pin"))dir.remove(names[i]);
        }
    }
    void run() override {
        double next=10;
        for(;;) {
            std::deque<Sample> batch;
            bool final;
            {
                QMutexLocker lock(&guard);
                if(!pendingProfile.isEmpty()) profile = pendingProfile;
                pendingProfile.clear();
                batch.swap(pending);
                final=stopRequested.load();
            }
            for(const auto &s:batch)consume(s);
            if(final || now()>=next) {save(final);next=now()+10;}
            if(final)return;
            msleep(50);
        }
    }
public:
    explicit Lab121Recorder(const QString &file):name(QFileInfo(file).completeBaseName()) {start();}
    ~Lab121Recorder() override {stopRequested=true;wait();}
    // Hand off only the validated host hash, independently of sanitized log messages.
    void setProfile(const QString &key) {
        if(!QRegularExpression("^[a-f0-9]{1,16}$").match(key).hasMatch()) return;
        QMutexLocker lock(&guard);
        pendingProfile = key;
    }
    void post(const QString &msg) {
        if(!(msg.startsWith("[lab12]") || msg.startsWith("[lab121]") ||
             msg.startsWith("[fgmeasure]") || msg.startsWith("[FrameLab]") ||
             msg.startsWith("FEC failed") || msg.startsWith("Received IDR frame")))return;
        if(!guard.tryLock()){++dropped;return;}
        if(pending.size()<2048)pending.push_back({now(),msg.left(2048)});
        else ++dropped;
        guard.unlock();
    }
};
