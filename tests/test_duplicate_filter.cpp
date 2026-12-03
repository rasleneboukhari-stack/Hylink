// SPDX-License-Identifier: MIT
#include "duplicate_filter.hpp"

#include <gtest/gtest.h>

using hylink::DuplicateFilter;

namespace {
constexpr std::uint32_t A = 0xAAAA;
constexpr std::uint32_t B = 0xBBBB;
constexpr std::uint32_t C = 0xCCCC;
}  // namespace

TEST(DuplicateFilter, SecondCopyIsDropped) {
    DuplicateFilter f;
    for (std::uint32_t seq = 0; seq < 5000; ++seq) {
        EXPECT_TRUE(f.accept(1, A, seq));
        EXPECT_FALSE(f.accept(1, A, seq));
    }
    EXPECT_EQ(f.counters().delivered, 5000u);
    EXPECT_EQ(f.counters().duplicates, 5000u);
}

TEST(DuplicateFilter, LateButNewIsDeliveredOnce) {
    DuplicateFilter f;  // 3 was lost on the fast link
    for (std::uint32_t seq : {1u, 2u, 4u}) EXPECT_TRUE(f.accept(1, A, seq));
    EXPECT_TRUE(f.accept(1, A, 3));
    EXPECT_FALSE(f.accept(1, A, 3));
    EXPECT_FALSE(f.accept(1, A, 4));
}

TEST(DuplicateFilter, WindowEdge) {
    DuplicateFilter f;
    f.accept(1, A, 0);
    f.accept(1, A, 2000);                   // window is now 977 .. 2000
    EXPECT_TRUE(f.accept(1, A, 977));       // oldest inside
    EXPECT_FALSE(f.accept(1, A, 976));      // just behind
    EXPECT_EQ(f.counters().too_old, 1u);
}

TEST(DuplicateFilter, SkippedNumbersAreCleared) {
    DuplicateFilter f;
    for (std::uint32_t seq = 0; seq < 1024; ++seq) f.accept(1, A, seq);  // every bit set
    EXPECT_TRUE(f.accept(1, A, 1030));                                   // skips 1024 .. 1029
    for (std::uint32_t seq = 1024; seq < 1030; ++seq) EXPECT_TRUE(f.accept(1, A, seq)) << seq;
    EXPECT_FALSE(f.accept(1, A, 1023));  // still remembered
}

TEST(DuplicateFilter, WrapAround) {
    DuplicateFilter f;
    for (std::uint32_t seq : {0xFFFFFFFDu, 0xFFFFFFFFu, 0u, 1u}) EXPECT_TRUE(f.accept(1, A, seq));
    EXPECT_TRUE(f.accept(1, A, 0xFFFFFFFEu));  // late but new, across the wrap
    EXPECT_FALSE(f.accept(1, A, 0xFFFFFFFFu));
    EXPECT_FALSE(f.accept(1, A, 0));
    EXPECT_EQ(f.counters().restarts, 0u);
}

TEST(DuplicateFilter, RestartIsImmediateAndOldFramesStillWork) {
    DuplicateFilter f;
    EXPECT_TRUE(f.accept(1, A, 500));
    EXPECT_TRUE(f.accept(1, B, 0));     // restart: no waiting
    EXPECT_TRUE(f.accept(1, B, 1));
    EXPECT_TRUE(f.accept(1, A, 499));   // slow link: late but new
    EXPECT_FALSE(f.accept(1, A, 500));  // slow link: duplicate
    EXPECT_FALSE(f.accept(1, B, 0));    // no flip-flop
    EXPECT_FALSE(f.accept(1, B, 1));
    EXPECT_EQ(f.counters().restarts, 1u);
}

TEST(DuplicateFilter, RestartWithOverlappingNumbers) {
    DuplicateFilter f;  // restarts right at the beginning: the same numbers come again
    for (std::uint32_t seq = 0; seq < 3; ++seq) EXPECT_TRUE(f.accept(1, A, seq));
    for (std::uint32_t seq = 0; seq < 3; ++seq) EXPECT_TRUE(f.accept(1, B, seq));
}

TEST(DuplicateFilter, OnlyTwoSessionsAreRemembered) {
    DuplicateFilter f;
    f.accept(1, A, 0);
    f.accept(1, B, 0);
    f.accept(1, C, 0);
    EXPECT_FALSE(f.accept(1, B, 0));
    EXPECT_TRUE(f.accept(1, A, 0));  // known limit: A was forgotten after two restarts
}

TEST(DuplicateFilter, StreamsAreIndependentAndLimited) {
    DuplicateFilter f;
    for (std::uint16_t id = 0; id < DuplicateFilter::kMaxStreams; ++id) EXPECT_TRUE(f.accept(id, A, 7));
    EXPECT_FALSE(f.accept(1000, A, 7));
    EXPECT_EQ(f.counters().too_many_streams, 1u);
    EXPECT_TRUE(f.accept(5, A, 8));  // known streams keep working
}
