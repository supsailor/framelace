// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>

// One active Remote Play surface. No input values or device identifiers.
namespace labinput {
struct Metric {
    uint64_t count=0, sum=0, peak=0, stalls=0, buckets[32]={};
    void add(uint64_t us, uint64_t limit) {
        ++count;
        sum+=us;
        if(us>peak) peak=us;
        if(us>=limit) ++stalls;
        unsigned bin=0;
        for(uint64_t v=us; v && bin<31; v>>=1) ++bin;
        ++buckets[bin];
    }
    uint64_t p95Upper() const {
        uint64_t n=0;
        for(unsigned i=0;i<32;++i) {
            n+=buckets[i];
            if(n*100>=count*95) return i==31 ? peak : (uint64_t(1)<<i)-1;
        }
        return peak;
    }
};
struct Stats {
    Metric poll, jitter, processing, queue, dispatch, present;
    uint64_t dropped=0, pending=0;
};
class Monitor {
    std::mutex guard;
    std::atomic<bool> enabled{false};
    std::atomic<unsigned> missed{0};
    Stats stats;
    uint64_t first=0, lastPoll=0, pending[256]={};
    unsigned head=0, size=0;
    template<class Fn> void record(uint64_t t, Fn fn) {
        if(!enabled.load(std::memory_order_relaxed)) return;
        std::unique_lock<std::mutex> lock(guard,std::try_to_lock);
        if(!lock) { ++missed; return; }
        if(first && t>=first) fn();
    }
public:
    bool active() const { return enabled.load(std::memory_order_relaxed); }
    void start(uint64_t t) {
        std::lock_guard<std::mutex> lock(guard);
        stats=Stats{};
        first=t;
        lastPoll=head=size=0;
        missed=0;
        enabled=true;
    }
    Stats snapshot(bool stop=false) {
        std::lock_guard<std::mutex> lock(guard);
        if(stop) { enabled=false; first=0; }
        Stats result=stats;
        result.pending=size;
        result.dropped+=missed.load();
        return result;
    }
    void poll(uint64_t t,uint64_t target) {
        record(t,[&]{
            if(lastPoll && t>=lastPoll) {
                auto dt=t-lastPoll;
                stats.poll.add(dt,16000);
                stats.jitter.add(dt>target ? dt-target : target-dt,12000);
            }
            lastPoll=t;
        });
    }
    // Register the timestamp before emitting StateChanged so a concurrent
    // presentation during a slow handler is still observed.
    void input(uint64_t t) {
        record(t,[&]{
            if(size==256) { ++stats.dropped; return; }
            pending[(head+size++)%256]=t;
        });
    }
    void processed(uint64_t t,uint64_t end) {
        record(t,[&]{ if(end>=t) stats.processing.add(end-t,8000); });
    }
    void sent(uint64_t queued,uint64_t begin,uint64_t end) {
        record(queued,[&]{
            if(begin<queued || end<begin) return;
            stats.queue.add(begin-queued,8000);
            stats.dispatch.add(end-begin,4000);
        });
    }
    void present(uint64_t t) {
        record(t,[&]{
            while(size && pending[head]<=t) {
                stats.present.add(t-pending[head],33000);
                head=(head+1)%256;
                --size;
            }
        });
    }
};
inline Monitor &monitor() { static Monitor instance; return instance; }
}
