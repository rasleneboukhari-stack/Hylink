// SPDX-License-Identifier: MIT
// Wi-Fi radio stats from the kernel (nl80211): signal strength, retries, failed sends, bitrate.
// They often get worse BEFORE probes start getting lost. For now they are read and shown only;
// they do not change the link state yet (needs real measurements first, see M6).
//
// An interface that is not Wi-Fi (Ethernet, veth in the lab) simply has no stats: no error.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

struct nl_msg;   // libnl, only used in the .cpp
struct nl_sock;

namespace hylink {

// What the kernel reports about the access point we are connected to.
// Retries and failed are counters since connecting: they only grow. Missing values are 0.
struct StationInfo {
    int signal_dbm = 0;            // e.g. -45 (strong) .. -85 (weak)
    std::uint32_t tx_retries = 0;  // frames that needed to be sent again
    std::uint32_t tx_failed = 0;   // frames that never got through
    double bitrate_mbps = 0.0;     // current transmit rate
};

// What we report: counters turned into "since the last read".
struct WifiStats {
    int signal_dbm = 0;
    std::uint32_t tx_retries = 0;
    std::uint32_t tx_failed = 0;
    double bitrate_mbps = 0.0;
};

// Picks the station values out of one nl80211 message. nullopt if it holds no station info.
std::optional<StationInfo> parse_station(nl_msg* message);

// now − last for the counters (unsigned, so a counter wrapping around still works).
// First read (no last): the counters are reported as 0.
WifiStats to_stats(const StationInfo& now, const std::optional<StationInfo>& last);

class WifiStatsReader {
public:
    explicit WifiStatsReader(std::string interface_name);
    ~WifiStatsReader();
    WifiStatsReader(const WifiStatsReader&) = delete;
    WifiStatsReader& operator=(const WifiStatsReader&) = delete;

    bool is_wifi() const { return is_wifi_; }

    // nullopt: not Wi-Fi, or Wi-Fi but not connected to an access point.
    std::optional<WifiStats> read();

private:
    std::string name_;
    unsigned ifindex_ = 0;
    nl_sock* socket_ = nullptr;
    int family_ = -1;  // nl80211's id, asked from the kernel at start
    bool is_wifi_ = false;
    std::optional<StationInfo> last_;
};

}  // namespace hylink
