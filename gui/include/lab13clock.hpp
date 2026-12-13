// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once
#include <cstdint>
namespace lab13 {
// Carry phase between source pairs, with bounded correction. Never defer
// the first dispatch beyond arrival or build a backlog after a stall.
struct PhaseClock {
    double phase = 0;
    int64_t next(int64_t arrival, double period, bool reset) {
        const double target = phase + period;
        const double error = double(arrival) - target;
        if (reset || !phase || period <= 0 || error < -period/4 || error > period/4) {
            phase = double(arrival);
            return arrival;
        }
        phase = target + error * 0.125;
        if (phase < arrival - 2000) phase = double(arrival - 2000);
        if (phase > arrival + 2000) phase = double(arrival + 2000);
        return phase >= arrival ? arrival : int64_t(phase + 0.5);
    }
};
inline int firstPhase(int expired, int count) {
    return expired < 0 ? 0 : (expired > count ? count : expired);
}
}
