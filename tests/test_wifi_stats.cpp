// SPDX-License-Identifier: MIT
// nl80211 station parsing with hand-made messages (no Wi-Fi card needed).
#include "wifi_stats.hpp"

#include <gtest/gtest.h>
#include <linux/nl80211.h>
#include <netlink/genl/genl.h>

using hylink::StationInfo;

namespace {

// Builds a GET_STATION answer like the kernel sends: STA_INFO { signal, retries, failed, TX_BITRATE { rate } }.
nl_msg* station_message(std::int8_t signal_dbm, std::uint32_t retries, std::uint32_t failed,
                        std::uint32_t bitrate_100kbit) {
    nl_msg* message = nlmsg_alloc();
    genlmsg_put(message, 0, 0, 42, 0, 0, NL80211_CMD_NEW_STATION, 0);
    nlattr* station = nla_nest_start(message, NL80211_ATTR_STA_INFO);
    nla_put_u8(message, NL80211_STA_INFO_SIGNAL, static_cast<std::uint8_t>(signal_dbm));
    nla_put_u32(message, NL80211_STA_INFO_TX_RETRIES, retries);
    nla_put_u32(message, NL80211_STA_INFO_TX_FAILED, failed);
    nlattr* rate = nla_nest_start(message, NL80211_STA_INFO_TX_BITRATE);
    nla_put_u32(message, NL80211_RATE_INFO_BITRATE32, bitrate_100kbit);
    nla_nest_end(message, rate);
    nla_nest_end(message, station);
    return message;
}

}  // namespace

TEST(WifiStats, ParsesStationValues) {
    nl_msg* message = station_message(-61, 12, 3, 8667);
    const auto info = hylink::parse_station(message);
    nlmsg_free(message);
    ASSERT_TRUE(info);
    EXPECT_EQ(info->signal_dbm, -61);  // the byte is signed
    EXPECT_EQ(info->tx_retries, 12u);
    EXPECT_EQ(info->tx_failed, 3u);
    EXPECT_DOUBLE_EQ(info->bitrate_mbps, 866.7);
}

TEST(WifiStats, MessageWithoutStationInfoIsIgnored) {
    nl_msg* message = nlmsg_alloc();
    genlmsg_put(message, 0, 0, 42, 0, 0, NL80211_CMD_NEW_STATION, 0);
    EXPECT_FALSE(hylink::parse_station(message));
    nlmsg_free(message);
}

TEST(WifiStats, CountersBecomeChangesSinceLastRead) {
    const StationInfo first{-60, 100, 5, 866.7};
    const StationInfo second{-62, 130, 6, 650.0};
    const auto start = hylink::to_stats(first, std::nullopt);
    EXPECT_EQ(start.tx_retries, 0u);  // first read: nothing to compare with
    const auto stats = hylink::to_stats(second, first);
    EXPECT_EQ(stats.signal_dbm, -62);
    EXPECT_EQ(stats.tx_retries, 30u);
    EXPECT_EQ(stats.tx_failed, 1u);
    EXPECT_DOUBLE_EQ(stats.bitrate_mbps, 650.0);

    const StationInfo before_wrap{-60, 0xFFFFFFF0u, 0, 0};
    const StationInfo after_wrap{-60, 0x10u, 0, 0};
    EXPECT_EQ(hylink::to_stats(after_wrap, before_wrap).tx_retries, 0x20u);  // counter wrapped around
}

TEST(WifiStats, NonWifiInterfaceHasNoStats) {
    hylink::WifiStatsReader reader("lo");
    EXPECT_FALSE(reader.is_wifi());
    EXPECT_FALSE(reader.read());
}
