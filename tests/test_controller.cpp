// SPDX-License-Identifier: MIT
#include "controller.hpp"

#include <gtest/gtest.h>

#include <string>

using hylink::choose_mode;
using hylink::Controller;
using hylink::ControllerConfig;
using hylink::Mode;

namespace {

constexpr auto H = hylink::LinkHealth::Healthy;
constexpr auto D = hylink::LinkHealth::Degraded;
constexpr auto F = hylink::LinkHealth::Failed;

constexpr std::uint64_t kMs = 1'000'000;

// Controller with a 100 ms hold, already in WIRED_ONLY at t = 0.
Controller wired_only_controller() {
    ControllerConfig config;
    config.hold_ns = 100 * kMs;
    Controller controller(config);
    controller.update(H, H, 0);  // NO_LINK → wants WIRED_ONLY, which drops Wi-Fi: hold
    controller.update(H, H, 100 * kMs);
    return controller;
}

}  // namespace

TEST(Controller, RulesTable) {
    //                  wired wifi
    EXPECT_EQ(choose_mode(H, H, false), Mode::WiredOnly);
    EXPECT_EQ(choose_mode(H, D, false), Mode::WiredOnly);  // weak Wi-Fi: Ethernet still fine
    EXPECT_EQ(choose_mode(H, F, false), Mode::WiredOnly);
    EXPECT_EQ(choose_mode(D, H, false), Mode::Redundancy);
    EXPECT_EQ(choose_mode(D, D, false), Mode::Redundancy);
    EXPECT_EQ(choose_mode(D, F, false), Mode::WiredOnly);  // Wi-Fi copy would be useless
    EXPECT_EQ(choose_mode(F, H, false), Mode::Failover);
    EXPECT_EQ(choose_mode(F, D, false), Mode::Failover);
    EXPECT_EQ(choose_mode(F, F, false), Mode::NoLink);
    EXPECT_EQ(choose_mode(H, H, true), Mode::Redundancy);   // always_redundant
    EXPECT_EQ(choose_mode(H, F, true), Mode::WiredOnly);    // ... but not on a failed link
}

TEST(Controller, ModesAndLinks) {
    EXPECT_EQ(std::string(to_string(Mode::WiredOnly)), "WIRED_ONLY");
    EXPECT_EQ(std::string(to_string(Mode::NoLink)), "NO_LINK");
    EXPECT_TRUE(uses_wired(Mode::WiredOnly) && !uses_wifi(Mode::WiredOnly));
    EXPECT_TRUE(!uses_wired(Mode::Failover) && uses_wifi(Mode::Failover));
    EXPECT_TRUE(uses_wired(Mode::Redundancy) && uses_wifi(Mode::Redundancy));
    EXPECT_TRUE(uses_wired(Mode::NoLink) && uses_wifi(Mode::NoLink));
}

TEST(Controller, StartsWithNoLinkAndHoldsBeforeDroppingWifi) {
    ControllerConfig config;
    config.hold_ns = 100 * kMs;
    Controller controller(config);
    EXPECT_EQ(controller.mode(), Mode::NoLink);
    EXPECT_TRUE(controller.update(H, H, 0));  // links up: both used while waiting
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
    EXPECT_FALSE(controller.update(H, H, 99 * kMs));
    EXPECT_TRUE(controller.update(H, H, 100 * kMs));
    EXPECT_EQ(controller.mode(), Mode::WiredOnly);
}

TEST(Controller, AddingALinkIsImmediate) {
    Controller controller = wired_only_controller();
    EXPECT_TRUE(controller.update(D, H, 101 * kMs));  // Ethernet degraded: protect at once
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
}

TEST(Controller, EthernetFailsThenFailoverAfterHold) {
    Controller controller = wired_only_controller();
    controller.update(F, H, 200 * kMs);  // dropping Ethernet: both links meanwhile
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
    controller.update(F, H, 300 * kMs);
    EXPECT_EQ(controller.mode(), Mode::Failover);
}

TEST(Controller, EthernetBackGoesThroughRedundancy) {
    Controller controller = wired_only_controller();
    controller.update(F, H, 200 * kMs);
    controller.update(F, H, 300 * kMs);  // FAILOVER
    EXPECT_TRUE(controller.update(H, H, 400 * kMs));  // Ethernet back: added at once
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
    controller.update(H, H, 499 * kMs);
    EXPECT_EQ(controller.mode(), Mode::Redundancy);  // Wi-Fi kept until Ethernet proved stable
    controller.update(H, H, 500 * kMs);
    EXPECT_EQ(controller.mode(), Mode::WiredOnly);
}

TEST(Controller, BreakInTheWishRestartsTheHold) {
    Controller controller = wired_only_controller();
    controller.update(D, H, 200 * kMs);  // REDUNDANCY
    controller.update(H, H, 210 * kMs);  // wants WIRED_ONLY: hold starts
    controller.update(D, H, 290 * kMs);  // wants REDUNDANCY again: hold cancelled
    controller.update(H, H, 300 * kMs);  // hold starts over
    controller.update(H, H, 399 * kMs);
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
    controller.update(H, H, 400 * kMs);
    EXPECT_EQ(controller.mode(), Mode::WiredOnly);
}

TEST(Controller, FlappingEthernetStaysRedundant) {
    Controller controller = wired_only_controller();
    int changes = 0;
    for (int i = 0; i < 1000; ++i) {  // Ethernet HEALTHY / DEGRADED every 10 ms for 10 s
        changes += controller.update(i % 2 ? D : H, H, (200 + 10 * i) * kMs) ? 1 : 0;
    }
    EXPECT_EQ(changes, 1);  // into REDUNDANCY once, then it stays
    EXPECT_EQ(controller.mode(), Mode::Redundancy);
}

TEST(Controller, BothFailedUsesBothLinks) {
    Controller controller = wired_only_controller();
    EXPECT_TRUE(controller.update(F, F, 200 * kMs));  // adds Wi-Fi: immediate
    EXPECT_EQ(controller.mode(), Mode::NoLink);
}
