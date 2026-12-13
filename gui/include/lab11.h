// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once
namespace lab11 {
constexpr int skip(long long late, long long step, int count) {
    return late <= 0 || step <= 0 ? 0 : late / step >= count ? count : int(late / step);
}
constexpr int jitter(int prev, int error) {
    return error > 16000 ? 0 : (7 * prev + (error > 8000 ? 8000 : error)) / 8;
}
constexpr int recommend(int start, int saved, int bad, int clean) {
    return bad >= 4 ? (start < 18750 ? 15000 : start * 4 / 5)
        : clean >= 300 && saved >= start ? (start > 47500 ? 50000 : start + 2500) : saved;
}
static_assert(skip(8332,8333,3)==0 && skip(17100,8333,3)==2 && skip(99000,8333,3)==3, "deadline");
static_assert(jitter(8000,9000)==8000 && jitter(4000,30000)==0, "jitter");
static_assert(recommend(30000,30000,4,0)==24000 && recommend(30000,24000,0,300)==24000 && recommend(50000,50000,0,300)==50000, "rate");
}
