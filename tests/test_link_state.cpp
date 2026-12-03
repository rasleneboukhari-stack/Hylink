// SPDX-License-Identifier: MIT
#include "link_state.hpp"

#include <gtest/gtest.h>

#include <string>

using hylink::classify;
using hylink::LinkHealth;
using hylink::LinkSample;
using hylink::LinkState;
using hylink::LinkThresholds;

namespace {

// Short streaks keep the tests readable: 3 bad cycles down, 5 good cycles up.
LinkThresholds small() {
    LinkThresholds t;
    t.down_cycles = 3;
    t.up_cycles = 5;
    return t;
}

const LinkSample kGood{true, 0.0, 1.0};
const LinkSample kDegraded{true, 0.10, 1.0};  // 10 % loss
const LinkSample kDead{true, 0.90, 1.0};      // 90 % loss
const LinkSample kNoCarrier{false, 0.0, 1.0};

// Feeds the same sample n times, returns how many times the state changed.
int feed(LinkState& link, const LinkSample& sample, int n) {
    int changes = 0;
    for (int i = 0; i < n; ++i) changes += link.update(sample) ? 1 : 0;
    return changes;
}

LinkState healthy_link() {
    LinkState link(small());
    feed(link, kGood, 5);
    return link;
}

}  // namespace

TEST(LinkState, ClassifyUsesLossRttAndCarrier) {
    const LinkThresholds t;
    EXPECT_EQ(classify({true, 0.0, 1.0}, t), LinkHealth::Healthy);
    EXPECT_EQ(classify({true, 0.02, 1.0}, t), LinkHealth::Degraded);  // threshold itself counts
    EXPECT_EQ(classify({true, 0.0, 20.0}, t), LinkHealth::Degraded);
    EXPECT_EQ(classify({true, 0.5, 1.0}, t), LinkHealth::Failed);
    EXPECT_EQ(classify({true, 0.0, 200.0}, t), LinkHealth::Failed);
    EXPECT_EQ(classify({true, 0.1, 500.0}, t), LinkHealth::Failed);  // worst of loss and rtt
    EXPECT_EQ(classify({false, 0.0, 1.0}, t), LinkHealth::Failed);
}

TEST(LinkState, NamesForLogging) {
    EXPECT_EQ(std::string(to_string(LinkHealth::Healthy)), "HEALTHY");
    EXPECT_EQ(std::string(to_string(LinkHealth::Degraded)), "DEGRADED");
    EXPECT_EQ(std::string(to_string(LinkHealth::Failed)), "FAILED");
}

TEST(LinkState, StartsFailedAndMustProveItself) {
    LinkState link(small());
    EXPECT_EQ(link.state(), LinkHealth::Failed);
    EXPECT_EQ(feed(link, kGood, 4), 0);  // 4 good: not yet
    EXPECT_EQ(link.state(), LinkHealth::Failed);
    EXPECT_TRUE(link.update(kGood));     // 5th good: HEALTHY, update says "changed"
    EXPECT_EQ(link.state(), LinkHealth::Healthy);
}

TEST(LinkState, GoesDownAfterDownCycles) {
    LinkState link = healthy_link();
    EXPECT_EQ(feed(link, kDegraded, 2), 0);
    EXPECT_EQ(link.state(), LinkHealth::Healthy);
    EXPECT_TRUE(link.update(kDegraded));
    EXPECT_EQ(link.state(), LinkHealth::Degraded);
}

TEST(LinkState, OneGoodSampleResetsTheStreak) {
    LinkState link = healthy_link();
    feed(link, kDegraded, 2);
    link.update(kGood);  // streak broken
    EXPECT_EQ(feed(link, kDegraded, 2), 0);
    EXPECT_EQ(link.state(), LinkHealth::Healthy);
}

TEST(LinkState, CarrierLossFailsImmediately) {
    LinkState link = healthy_link();
    EXPECT_TRUE(link.update(kNoCarrier));
    EXPECT_EQ(link.state(), LinkHealth::Failed);
}

TEST(LinkState, MixedBadStreakMovesToItsMildestLevel) {
    LinkState link = healthy_link();
    link.update(kDegraded);
    link.update(kDead);
    link.update(kDead);  // 3 worse samples, mildest = DEGRADED
    EXPECT_EQ(link.state(), LinkHealth::Degraded);
    EXPECT_EQ(feed(link, kDead, 3), 1);  // 3 more dead: now FAILED
    EXPECT_EQ(link.state(), LinkHealth::Failed);
}

TEST(LinkState, RecoversStepByStep) {
    LinkState link = healthy_link();
    link.update(kNoCarrier);
    EXPECT_EQ(feed(link, kDegraded, 5), 1);  // better than FAILED, but only DEGRADED
    EXPECT_EQ(link.state(), LinkHealth::Degraded);
    EXPECT_EQ(feed(link, kGood, 5), 1);
    EXPECT_EQ(link.state(), LinkHealth::Healthy);
}

TEST(LinkState, RecoveryStreakIsBrokenBySameLevel) {
    LinkState link = healthy_link();
    feed(link, kDegraded, 3);  // DEGRADED
    feed(link, kGood, 4);
    link.update(kDegraded);    // same as state: streak starts over
    EXPECT_EQ(feed(link, kGood, 4), 0);
    EXPECT_EQ(link.state(), LinkHealth::Degraded);
}

TEST(LinkState, FlappingLinkDoesNotFlap) {
    LinkState link = healthy_link();
    int changes = 0;
    for (int i = 0; i < 1000; ++i) changes += link.update(i % 2 ? kDegraded : kGood) ? 1 : 0;
    EXPECT_EQ(changes, 0);
    EXPECT_EQ(link.state(), LinkHealth::Healthy);
}
