// SPDX-License-Identifier: MIT
#include "stream_stats.hpp"

#include <gtest/gtest.h>

using hylink::StreamStats;

TEST(StreamStats, InOrderHasNoLoss) {
    StreamStats s;
    for (std::uint32_t seq = 0; seq < 10; ++seq) EXPECT_TRUE(s.add(seq, 1000));
    EXPECT_EQ(s.received, 10u);
    EXPECT_EQ(s.lost, 0u);
    EXPECT_EQ(s.late_or_duplicate, 0u);
    EXPECT_EQ(s.jitter_ns(), 0);
}

TEST(StreamStats, GapCountsLostFrames) {
    StreamStats s;
    s.add(5, 1000);   // first frame: nothing to compare with
    s.add(6, 1000);
    s.add(10, 1000);  // 7, 8, 9 missing
    EXPECT_EQ(s.lost, 3u);
}

TEST(StreamStats, DuplicateAndLateDoNotMoveBackwards) {
    StreamStats s;
    s.add(0, 1000);
    s.add(2, 1000);                 // 1 lost
    EXPECT_FALSE(s.add(1, 5000));   // late: not lost after all
    EXPECT_FALSE(s.add(2, 1000));   // duplicate
    EXPECT_TRUE(s.add(3, 1000));    // still in order: no extra loss
    EXPECT_EQ(s.lost, 0u);
    EXPECT_EQ(s.late_or_duplicate, 2u);
    EXPECT_EQ(s.received, 5u);
}

TEST(StreamStats, LatencyMinAvgMaxAndJitter) {
    StreamStats s;
    s.add(0, 100);
    s.add(1, 300);  // change 200
    s.add(2, 200);  // change 100
    EXPECT_EQ(s.latency_min_ns, 100);
    EXPECT_EQ(s.latency_max_ns, 300);
    EXPECT_EQ(s.latency_avg_ns(), 200);
    EXPECT_EQ(s.jitter_ns(), 150);  // (200 + 100) / 2
}

TEST(StreamStats, NegativeLatencyIsKept) {
    StreamStats s;  // clocks of two boards can disagree slightly
    s.add(0, -50);
    EXPECT_EQ(s.latency_min_ns, -50);
}

TEST(StreamStats, RestartIsNotLateAndOldSessionIs) {
    StreamStats s;
    s.add(500, 1000, 0xA);
    EXPECT_TRUE(s.add(0, 1000, 0xB));     // talker restarted
    EXPECT_FALSE(s.add(501, 1000, 0xA));  // slow frame from before the restart
    EXPECT_TRUE(s.add(1, 1000, 0xB));
    EXPECT_EQ(s.restarts, 1u);
    EXPECT_EQ(s.lost, 0u);
    EXPECT_EQ(s.late_or_duplicate, 1u);
}
