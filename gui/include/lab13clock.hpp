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

namespace lab13 {
// Network silence is not motion. Only bypass interpolation for a hard gap.
inline bool discontinuity(double ms, double nominal) {
    return nominal > 0 && ms >= nominal * 2.5;
}
// Each sample represents 200 ms. Set a recommendation for the next local
// connection only. Never reconnect in play or compound cuts on a fixed stream.
struct LocalRate {
    int samples = 0, bad = 0, severe = 0, clean = 0, previousBad = 0;
    int sample(int start, int saved, double loss) {
        if (!(loss >= 0 && loss <= 1)) return saved;
        bad += loss >= .01;
        severe += loss >= .04;
        clean = loss < .001 ? (clean < 450 ? clean + 1 : clean) : 0;
        if (++samples < 25) return saved;
        int result = saved;
        if (severe >= 4 || (bad >= 6 && previousBad >= 6)) {
            const int cut = start * 4 / 5;
            if (cut < result) result = cut;
        } else if (bad >= 4 && previousBad >= 4) {
            const int cut = start * 9 / 10;
            if (cut < result) result = cut;
        } else if (bad >= 4 && saved > start) {
            result = start;
        } else if (clean >= 450 && saved >= start) {
            result = start + 2500;
        }
        previousBad = bad;
        samples = bad = severe = 0;
        return result < 15000 ? 15000 : result > 50000 ? 50000 : result;
    }
};
}
