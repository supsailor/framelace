#include "../gui/include/lab13clock.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main() {
    lab13::PhaseClock clock;
    const double period = 1000000.0/30;
    for(int i=0;i<108000;++i) {
        const int64_t t = int64_t(1000000+i*period+0.5);
        assert(clock.next(t,period,!i)==t);
    }
    for(int k=0;k<=3;k++) {
        int calls=0;
        for(int i=lab13::firstPhase(k,3);i<3;i++) ++calls;
        assert(calls==3-k);
    }
    int64_t t=5000000000;
    assert(clock.next(t,period,false)==t);
    for(int i=1;i<=1800;i++){
        int64_t arrival=t+int64_t(i*period)+(i%2?1750:-1750);
        auto due=clock.next(arrival,period,false);
        assert(due<=arrival && arrival-due<=2000);
    }
    assert(clock.next(t+60200000,period,false)==t+60200000);
    assert(clock.next(t+60201000,period,true)==t+60201000);
    assert(!lab13::discontinuity(67,33.333));
    assert(lab13::discontinuity(90,33.333));
    assert(lab13::discontinuity(1200,33.333));
    lab13::LocalRate policy;
    int rate = 30000;
    auto sample = [&](int n, double loss) {
        while(n--) rate = policy.sample(30000,rate,loss);
    };
    sample(25, .02); assert(rate==30000);
    sample(25, .02); assert(rate==24000);
    sample(500, .0); assert(rate==24000);
    policy = {}; rate = 30000;
    sample(449,0); assert(rate==30000);
    sample(1,0); assert(rate==32500);
    sample(25,.011); assert(rate==30000);
    sample(25,.08); assert(rate==24000);
    for(int start : {15000,50000}) {
        policy = {}; rate = start;
        for(int i=0;i<1000;++i) {
            rate = policy.sample(start,rate,i<500 ? 0. : .05);
            assert(rate>=15000 && rate<=50000);
        }
    }
    puts("PASS Lab 13 timing and phase selection");
}
