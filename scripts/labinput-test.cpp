// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "../gui/src/labinput.hpp"
#include <cassert>
#include <cstdio>
int main() {
    labinput::Monitor m;
    m.start(1);
    m.poll(10,4000); m.poll(4010,4000); m.poll(20010,4000);
    m.input(20500); m.input(21000); m.present(20900);
    m.processed(20500,28500);
    m.sent(21000,29000,33000);
    m.sent(20000,10000,30000);
    m.present(54000);
    auto s=m.snapshot(true);
    assert(s.poll.count==2 && s.poll.sum==20000 && s.poll.stalls==1);
    assert(s.jitter.sum==12000 && s.jitter.stalls==1);
    assert(s.processing.stalls==1 && s.processing.p95Upper()==8191);
    assert(s.queue.count==1 && s.queue.stalls==1 && s.dispatch.stalls==1);
    assert(s.present.count==2 && s.present.sum==33400 && s.present.stalls==1);
    assert(!s.pending && !s.dropped && !m.active());
    m.start(100000);
    m.sent(1,2,3);
    for(unsigned i=0;i<257;++i) m.input(100001+i);
    assert(m.snapshot().dropped==1);
    m.present(120000);
    s=m.snapshot(true);
    assert(s.present.count==256 && !s.queue.count && !s.pending);
    puts("PASS controller timing, stalls, bounded storage, session isolation");
}
