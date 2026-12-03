// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <ctime>

namespace hylink {

// Current time of the given clock in nanoseconds.
// CLOCK_REALTIME is shared by namespaces on one host; between boards it is only
// comparable once ptp4l + phc2sys have synchronized the clocks.
inline std::uint64_t now_ns(clockid_t clk = CLOCK_REALTIME) {
    timespec ts{};
    clock_gettime(clk, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1'000'000'000ULL +
           static_cast<std::uint64_t>(ts.tv_nsec);
}

}  // namespace hylink
