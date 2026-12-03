// SPDX-License-Identifier: MIT
// One link at the Ethernet layer (no IP): an AF_PACKET socket on one interface, for our
// EtherType only, talking to one peer MAC. The kernel writes the Ethernet header (SOCK_DGRAM),
// and on a VLAN interface also the tag, with the priority taken from SO_PRIORITY.
//
// Unicast on purpose: Wi-Fi acknowledges and retries unicast frames, not multicast ones.
// Needs CAP_NET_RAW. A link that is down only counts errors, it never stops the program.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace hylink {

constexpr std::uint16_t kEtherType = 0x88B5;  // IEEE 802: local experimental

using MacAddress = std::array<std::uint8_t, 6>;
std::optional<MacAddress> parse_mac(const std::string& text);  // "02:00:00:00:00:01"

class EthSocket {
public:
    // Throws std::runtime_error (no such interface, no permission).
    EthSocket(const std::string& interface_name, const MacAddress& peer, int priority);
    ~EthSocket();
    EthSocket(const EthSocket&) = delete;
    EthSocket& operator=(const EthSocket&) = delete;

    bool send(const std::uint8_t* data, std::size_t len);
    struct Received {
        std::size_t len = 0;
        std::uint64_t arrived_ns = 0;  // CLOCK_REALTIME, stamped by the kernel
    };
    // Never waits. Returns one frame from the peer, or nullopt if there is none.
    std::optional<Received> receive(std::uint8_t* buffer, std::size_t capacity);

    int fd() const { return fd_; }  // for poll()
    std::uint64_t send_errors() const { return send_errors_; }

private:
    int fd_ = -1;
    int ifindex_ = 0;
    MacAddress peer_{};
    std::uint64_t send_errors_ = 0;
};

}  // namespace hylink
