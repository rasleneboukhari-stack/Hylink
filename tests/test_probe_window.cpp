// SPDX-License-Identifier: MIT
#include "probe_window.hpp"

#include <gtest/gtest.h>

using hylink::ProbeWindow;

namespace {
constexpr std::uint64_t ms = 1'000'000;  // nanoseconds per millisecond
}

TEST(ProbeWindow, EmptyWindowReportsNothing) {
    const ProbeWindow w(10, 100 * ms);
    const auto s = w.stats(0);
    EXPECT_EQ(s.finished, 0u);
    EXPECT_DOUBLE_EQ(s.loss, 0.0);
    EXPECT_DOUBLE_EQ(s.rtt_ms, 0.0);
}

TEST(ProbeWindow, AnsweredProbesGiveAverageRtt) {
    ProbeWindow w(10, 100 * ms);
    w.sent(0, 0);
    w.replied(0, 2 * ms);
    w.sent(1, 10 * ms);
    w.replied(1, 14 * ms);
    const auto s = w.stats(20 * ms);
    EXPECT_EQ(s.finished, 2u);
    EXPECT_DOUBLE_EQ(s.loss, 0.0);
    EXPECT_DOUBLE_EQ(s.rtt_ms, 3.0);  // (2 + 4) / 2
}

TEST(ProbeWindow, WaitingProbeCountsOnlyAfterTimeout) {
    ProbeWindow w(10, 100 * ms);
    w.sent(0, 0);
    EXPECT_EQ(w.stats(100 * ms).finished, 0u);  // still allowed to answer
    const auto s = w.stats(101 * ms);
    EXPECT_EQ(s.finished, 1u);
    EXPECT_DOUBLE_EQ(s.loss, 1.0);
}

TEST(ProbeWindow, LateDuplicateAndUnknownRepliesAreIgnored) {
    ProbeWindow w(10, 100 * ms);
    w.sent(0, 0);
    w.replied(0, 150 * ms);  // too late: stays lost
    w.sent(1, 0);
    w.replied(1, 5 * ms);
    w.replied(1, 6 * ms);    // duplicate: RTT stays 5
    w.replied(7, 6 * ms);    // never sent
    const auto s = w.stats(200 * ms);
    EXPECT_EQ(s.finished, 2u);
    EXPECT_DOUBLE_EQ(s.loss, 0.5);
    EXPECT_DOUBLE_EQ(s.rtt_ms, 5.0);
}

TEST(ProbeWindow, OnlyTheLastNProbesCount) {
    ProbeWindow w(4, 100 * ms);
    for (std::uint32_t seq = 0; seq < 4; ++seq) w.sent(seq, 0);  // 4 lost probes
    for (std::uint32_t seq = 4; seq < 8; ++seq) {                // replaced by 4 good ones
        w.sent(seq, 200 * ms);
        w.replied(seq, 201 * ms);
    }
    w.replied(0, 201 * ms);  // reply to an overwritten probe: ignored
    const auto s = w.stats(210 * ms);
    EXPECT_EQ(s.finished, 4u);
    EXPECT_DOUBLE_EQ(s.loss, 0.0);
}

TEST(ProbeWindow, TenPercentLoss) {
    ProbeWindow w(50, 100 * ms);
    for (std::uint32_t seq = 0; seq < 50; ++seq) {
        w.sent(seq, seq * 10 * ms);
        if (seq % 10 != 0) w.replied(seq, seq * 10 * ms + ms);
    }
    EXPECT_NEAR(w.stats(1000 * ms).loss, 0.10, 1e-9);
}
