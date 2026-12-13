#include "../gui/include/lab13clock.hpp"
#include <cassert>
#include <cstdio>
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
    puts("PASS Lab 13 timing and phase selection");
}
