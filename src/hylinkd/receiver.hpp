// SPDX-License-Identifier: MIT
// hylinkd --role receiver: frames from both links, without the duplicates, go to the local
// application. Probes are answered by RedundantLink.
#pragma once

#include "config.hpp"
#include "fd.hpp"
#include "redundant_link.hpp"

#include <csignal>
#include <cstdint>

namespace hylink {

class Receiver {
public:
    explicit Receiver(const Config& config);  // throws std::runtime_error
    void run(const volatile sig_atomic_t& stop);

private:
    void deliver(const RedundantLink::Received& frame);
    void log_counters(const char* title) const;

    EthSocket wired_;
    EthSocket wifi_;
    RedundantLink both_;
    UniqueFd app_;    // UDP to the application on 127.0.0.1
    UniqueFd timer_;  // 10 s
    std::uint64_t not_delivered_ = 0;
};

}  // namespace hylink
