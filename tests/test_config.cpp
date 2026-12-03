// SPDX-License-Identifier: MIT
#include "config.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace {

// Lines 1-6: the required keys.
const std::string kLinks =
    "[wired]\n"
    "interface = eth0.100\n"
    "peer_mac = 02:00:00:00:00:01\n"
    "[wifi]\n"
    "interface = wlan0.100\n"
    "peer_mac = 02:00:00:00:00:02\n";

std::string error_of(const std::string& text) {
    try {
        hylink::parse_config(text, "f");
    } catch (const std::runtime_error& error) {
        return error.what();
    }
    return "no error";
}

std::string replaced(const std::string& from, const std::string& to) {
    std::string text = kLinks;
    return text.replace(text.find(from), from.size(), to);
}

}  // namespace

TEST(Config, RequiredKeysAndDefaults) {
    const auto c = hylink::parse_config(kLinks, "f");
    EXPECT_EQ(c.wired.interface, "eth0.100");
    EXPECT_EQ(c.wifi.peer_mac[5], 2);
    EXPECT_EQ(c.listen_port, 6000);
    EXPECT_EQ(c.controller.hold_ns, 2'000'000'000u);
    EXPECT_FALSE(c.controller.always_redundant);
    EXPECT_EQ(c.thresholds.up_cycles, 50);
}

TEST(Config, OptionalKeysAndComments) {
    const auto c = hylink::parse_config(kLinks +
                                            "# comment\r\n\n[controller]\nhold_ms=500 # half a second\n"
                                            "always_redundant = true\n[thresholds]\nfailed_loss = 0.3\n",
                                        "f");
    EXPECT_EQ(c.controller.hold_ns, 500'000'000u);
    EXPECT_TRUE(c.controller.always_redundant);
    EXPECT_DOUBLE_EQ(c.thresholds.failed_loss, 0.3);
}

TEST(Config, ExampleFileIsValidAndShowsTheDefaults) {
    const auto example = hylink::load_config(HYLINK_EXAMPLE_CONFIG);
    const hylink::Config defaults;
    EXPECT_EQ(example.listen_port, defaults.listen_port);
    EXPECT_EQ(example.deliver_port, defaults.deliver_port);
    EXPECT_EQ(example.controller.hold_ns, defaults.controller.hold_ns);
    EXPECT_EQ(example.controller.always_redundant, defaults.controller.always_redundant);
    EXPECT_DOUBLE_EQ(example.thresholds.degraded_loss, defaults.thresholds.degraded_loss);
    EXPECT_DOUBLE_EQ(example.thresholds.failed_loss, defaults.thresholds.failed_loss);
    EXPECT_DOUBLE_EQ(example.thresholds.degraded_rtt_ms, defaults.thresholds.degraded_rtt_ms);
    EXPECT_DOUBLE_EQ(example.thresholds.failed_rtt_ms, defaults.thresholds.failed_rtt_ms);
    EXPECT_EQ(example.thresholds.down_cycles, defaults.thresholds.down_cycles);
    EXPECT_EQ(example.thresholds.up_cycles, defaults.thresholds.up_cycles);
}

TEST(Config, FormatMistakes) {
    EXPECT_EQ(error_of("[wired\n"), "f:1: expected [section]");
    EXPECT_EQ(error_of("[wired]\nhello\n"), "f:2: expected key = value");
    EXPECT_EQ(error_of("[wired]\ninterface =\n"), "f:2: expected key = value");
    EXPECT_EQ(error_of("a = 1\n"), "f:1: \"a\" is before the first [section]");
    EXPECT_EQ(error_of(kLinks + "peer_mac = 02:00:00:00:00:03\n"), "f:7: \"peer_mac\" already set on line 6");
}

TEST(Config, UnknownAndMissingKeys) {
    EXPECT_EQ(error_of(kLinks + "[controller]\nhold_msec = 5\n"), "f:8: unknown key \"hold_msec\" in [controller]");
    EXPECT_EQ(error_of(kLinks + "[extra]\na = 5\n"), "f:8: unknown key \"a\" in [extra]");
    EXPECT_EQ(error_of(replaced("interface = wlan0.100\n", "")), "f: missing \"interface\" in [wifi]");
}

TEST(Config, BadValues) {
    EXPECT_EQ(error_of(replaced("02:00:00:00:00:01", "02:00:zz")), "f:3: peer_mac: not a MAC address: \"02:00:zz\"");
    EXPECT_NE(error_of(replaced("02:00:00:00:00:01", "01:00:5e:00:00:01")).find("f:3: peer_mac: must not be"),
              std::string::npos);
    EXPECT_NE(error_of(replaced("eth0.100", "a_name_that_is_too_long")).find("f:2: interface"), std::string::npos);
    const std::string head = kLinks + "[controller]\n";
    EXPECT_EQ(error_of(head + "always_redundant = yes\n"), "f:8: always_redundant: must be true or false: \"yes\"");
    EXPECT_EQ(error_of(head + "hold_ms = 5s\n"), "f:8: hold_ms: not a valid number: \"5s\"");
    EXPECT_EQ(error_of(head + "hold_ms = -1\n"), "f:8: hold_ms: not a valid number: \"-1\"");
    EXPECT_NE(error_of(kLinks + "[app]\nlisten_port = 70000\n").find("f:8: listen_port"), std::string::npos);
    EXPECT_NE(error_of(kLinks + "[thresholds]\nfailed_loss = nan\n").find("f:8: failed_loss"), std::string::npos);
    EXPECT_NE(error_of(kLinks + "[thresholds]\nfailed_loss = 1.5\n").find("f:8: failed_loss"), std::string::npos);
}

TEST(Config, ValuesThatContradictEachOther) {
    EXPECT_EQ(error_of(replaced("wlan0.100", "eth0.100")), "f: [wired] and [wifi] must use different interfaces");
    EXPECT_EQ(error_of(kLinks + "[thresholds]\ndegraded_loss = 0.6\n"), "f: degraded_loss must be below failed_loss");
}

TEST(Config, MissingFile) {
    EXPECT_THROW(hylink::load_config("/does/not/exist"), std::runtime_error);
}
