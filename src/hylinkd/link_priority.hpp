// SPDX-License-Identifier: MIT
#pragma once

#include "wifi_stats.hpp"

#include <string>

namespace hylink {

// SO_PRIORITY for our frames: priority 5 on the link, whatever its type.
//   VLAN interface: 5 becomes the PCP (egress-qos-map).
//   Wi-Fi interface: the kernel reads the priority from the IP header, and our frames have none.
//   256 + 5 asks for Wi-Fi user priority 5 (WMM, video queue) directly.
inline int link_priority(const std::string& interface_name) {
    constexpr int kPriority = 5;
    return WifiStatsReader(interface_name).is_wifi() ? 256 + kPriority : kPriority;
}

}  // namespace hylink
