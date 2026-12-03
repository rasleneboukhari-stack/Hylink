// SPDX-License-Identifier: MIT
#include "wifi_stats.hpp"

#include <linux/nl80211.h>
#include <net/if.h>
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>
#include <netlink/netlink.h>

#include <utility>

namespace hylink {

namespace {

// libnl calls these for each reply message (they must return int).
int ignore_reply(nl_msg*, void*) {
    return NL_OK;
}

int keep_first_station(nl_msg* reply, void* result) {
    auto& out = *static_cast<std::optional<StationInfo>*>(result);
    if (!out) out = parse_station(reply);
    return NL_OK;
}

}  // namespace

std::optional<StationInfo> parse_station(nl_msg* message) {
    // 1. Top level: a generic netlink header, then attributes. We want NL80211_ATTR_STA_INFO.
    auto* header = static_cast<genlmsghdr*>(nlmsg_data(nlmsg_hdr(message)));
    nlattr* top[NL80211_ATTR_MAX + 1];
    if (nla_parse(top, NL80211_ATTR_MAX, genlmsg_attrdata(header, 0), genlmsg_attrlen(header, 0), nullptr) < 0 ||
        top[NL80211_ATTR_STA_INFO] == nullptr) {
        return std::nullopt;
    }

    // 2. Inside it: the station values. The policy makes libnl check each value is long
    //    enough before we read it.
    nla_policy policy[NL80211_STA_INFO_MAX + 1] = {};
    policy[NL80211_STA_INFO_SIGNAL].type = NLA_U8;
    policy[NL80211_STA_INFO_TX_RETRIES].type = NLA_U32;
    policy[NL80211_STA_INFO_TX_FAILED].type = NLA_U32;
    policy[NL80211_STA_INFO_TX_BITRATE].type = NLA_NESTED;
    nlattr* station[NL80211_STA_INFO_MAX + 1];
    if (nla_parse_nested(station, NL80211_STA_INFO_MAX, top[NL80211_ATTR_STA_INFO], policy) < 0) {
        return std::nullopt;
    }

    StationInfo info;
    if (station[NL80211_STA_INFO_SIGNAL]) {
        info.signal_dbm = static_cast<std::int8_t>(nla_get_u8(station[NL80211_STA_INFO_SIGNAL]));  // signed dBm
    }
    if (station[NL80211_STA_INFO_TX_RETRIES]) info.tx_retries = nla_get_u32(station[NL80211_STA_INFO_TX_RETRIES]);
    if (station[NL80211_STA_INFO_TX_FAILED]) info.tx_failed = nla_get_u32(station[NL80211_STA_INFO_TX_FAILED]);

    // 3. Bitrate is one more level down, in units of 100 kbit/s. BITRATE32 replaced the
    //    16-bit BITRATE (too small for modern Wi-Fi); use whichever the kernel sent.
    if (station[NL80211_STA_INFO_TX_BITRATE]) {
        nla_policy rate_policy[NL80211_RATE_INFO_MAX + 1] = {};
        rate_policy[NL80211_RATE_INFO_BITRATE].type = NLA_U16;
        rate_policy[NL80211_RATE_INFO_BITRATE32].type = NLA_U32;
        nlattr* rate[NL80211_RATE_INFO_MAX + 1];
        if (nla_parse_nested(rate, NL80211_RATE_INFO_MAX, station[NL80211_STA_INFO_TX_BITRATE], rate_policy) == 0) {
            if (rate[NL80211_RATE_INFO_BITRATE32]) {
                info.bitrate_mbps = nla_get_u32(rate[NL80211_RATE_INFO_BITRATE32]) / 10.0;
            } else if (rate[NL80211_RATE_INFO_BITRATE]) {
                info.bitrate_mbps = nla_get_u16(rate[NL80211_RATE_INFO_BITRATE]) / 10.0;
            }
        }
    }
    return info;
}

WifiStats to_stats(const StationInfo& now, const std::optional<StationInfo>& last) {
    WifiStats stats;
    stats.signal_dbm = now.signal_dbm;
    stats.bitrate_mbps = now.bitrate_mbps;
    if (last) {
        stats.tx_retries = now.tx_retries - last->tx_retries;
        stats.tx_failed = now.tx_failed - last->tx_failed;
    }
    return stats;
}

WifiStatsReader::WifiStatsReader(std::string interface_name) : name_(std::move(interface_name)) {
    // 1. Connect to generic netlink and look up nl80211's family id. Every failure below just
    //    means "no Wi-Fi stats": the link is still monitored by probes and carrier.
    ifindex_ = if_nametoindex(name_.c_str());
    socket_ = nl_socket_alloc();
    if (ifindex_ == 0 || socket_ == nullptr || genl_connect(socket_) < 0) return;
    // No extra ACK after each answer: an unread ACK would be taken as the next reply.
    nl_socket_disable_auto_ack(socket_);
    family_ = genl_ctrl_resolve(socket_, "nl80211");
    if (family_ < 0) return;  // no Wi-Fi driver stack in this kernel

    // 2. Ask nl80211 about this interface. A non-Wi-Fi interface gets an error back.
    nl_msg* message = nlmsg_alloc();
    if (message == nullptr) return;
    genlmsg_put(message, NL_AUTO_PORT, NL_AUTO_SEQ, family_, 0, 0, NL80211_CMD_GET_INTERFACE, 0);
    nla_put_u32(message, NL80211_ATTR_IFINDEX, ifindex_);
    nl_socket_modify_cb(socket_, NL_CB_VALID, NL_CB_CUSTOM, ignore_reply, nullptr);
    is_wifi_ = nl_send_auto(socket_, message) >= 0 && nl_recvmsgs_default(socket_) >= 0;
    nlmsg_free(message);
}

WifiStatsReader::~WifiStatsReader() {
    if (socket_ != nullptr) nl_socket_free(socket_);
}

std::optional<WifiStats> WifiStatsReader::read() {
    if (!is_wifi_) return std::nullopt;

    // GET_STATION, dump: "every station this interface talks to". A connected client has
    // exactly one: its access point. Not connected: none.
    nl_msg* message = nlmsg_alloc();
    if (message == nullptr) return std::nullopt;
    genlmsg_put(message, NL_AUTO_PORT, NL_AUTO_SEQ, family_, 0, NLM_F_DUMP, NL80211_CMD_GET_STATION, 0);
    nla_put_u32(message, NL80211_ATTR_IFINDEX, ifindex_);

    std::optional<StationInfo> found;
    nl_socket_modify_cb(socket_, NL_CB_VALID, NL_CB_CUSTOM, keep_first_station, &found);
    const bool ok = nl_send_auto(socket_, message) >= 0 && nl_recvmsgs_default(socket_) >= 0;
    nlmsg_free(message);
    if (!ok || !found) {
        last_.reset();  // disconnected: counters restart when we reconnect
        return std::nullopt;
    }

    const WifiStats stats = to_stats(*found, last_);
    last_ = found;
    return stats;
}

}  // namespace hylink
