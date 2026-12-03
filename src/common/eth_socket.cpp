// SPDX-License-Identifier: MIT
#include "eth_socket.hpp"

#include "clock.hpp"

#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace hylink {

std::optional<MacAddress> parse_mac(const std::string& text) {
    MacAddress mac{};
    int used = 0;
    if (std::sscanf(text.c_str(), "%2hhx:%2hhx:%2hhx:%2hhx:%2hhx:%2hhx%n", &mac[0], &mac[1], &mac[2], &mac[3],
                    &mac[4], &mac[5], &used) != 6 ||
        static_cast<std::size_t>(used) != text.size()) {
        return std::nullopt;
    }
    return mac;
}

EthSocket::EthSocket(const std::string& interface_name, const MacAddress& peer, int priority) : peer_(peer) {
    const auto fail = [&](const char* what) {
        const std::string error = std::strerror(errno);
        if (fd_ >= 0) ::close(fd_);
        throw std::runtime_error(interface_name + ": " + what + ": " + error);
    };

    // 1. Protocol 0 = receive nothing until bind(): otherwise frames from OTHER interfaces
    //    could slip in between socket() and bind().
    ifindex_ = static_cast<int>(if_nametoindex(interface_name.c_str()));
    if (ifindex_ == 0) fail("interface");
    fd_ = ::socket(AF_PACKET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd_ < 0) fail("packet socket");
    if (::setsockopt(fd_, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority)) < 0) fail("SO_PRIORITY");

    const int on = 1;
    if (::setsockopt(fd_, SOL_SOCKET, SO_TIMESTAMPNS, &on, sizeof(on)) < 0) fail("SO_TIMESTAMPNS");

    // 2. Only this interface, only our EtherType.
    sockaddr_ll address{};
    address.sll_family = AF_PACKET;
    address.sll_protocol = htons(kEtherType);
    address.sll_ifindex = ifindex_;
    if (::bind(fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) fail("bind");
}

EthSocket::~EthSocket() {
    if (fd_ >= 0) ::close(fd_);
}

bool EthSocket::send(const std::uint8_t* data, std::size_t len) {
    // 3. The kernel builds the Ethernet header from this address.
    sockaddr_ll to{};
    to.sll_family = AF_PACKET;
    to.sll_protocol = htons(kEtherType);
    to.sll_ifindex = ifindex_;
    to.sll_halen = 6;
    std::memcpy(to.sll_addr, peer_.data(), peer_.size());
    const ssize_t n =
        ::sendto(fd_, data, len, MSG_DONTWAIT, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    if (n == static_cast<ssize_t>(len)) return true;
    ++send_errors_;  // e.g. ENETDOWN: the other link carries on
    return false;
}

std::optional<EthSocket::Received> EthSocket::receive(std::uint8_t* buffer, std::size_t capacity) {
    for (int i = 0; i < 64; ++i) {  // bounded: skip at most 64 unwanted frames
        iovec data{buffer, capacity};
        alignas(cmsghdr) char control[CMSG_SPACE(sizeof(timespec))];
        sockaddr_ll from{};
        msghdr message{};
        message.msg_name = &from;
        message.msg_namelen = sizeof(from);
        message.msg_iov = &data;
        message.msg_iovlen = 1;
        message.msg_control = control;
        message.msg_controllen = sizeof(control);
        const ssize_t n = ::recvmsg(fd_, &message, MSG_DONTWAIT);
        if (n < 0) {
            // 4. ENETDOWN is reported once when the link goes down; reading it clears it.
            if (errno == ENETDOWN || errno == EINTR) continue;
            return std::nullopt;  // EAGAIN: nothing waiting
        }
        // 5. Only whole frames, addressed to us, from the peer.
        if ((message.msg_flags & MSG_TRUNC) || from.sll_pkttype != PACKET_HOST || from.sll_halen != 6 ||
            std::memcmp(from.sll_addr, peer_.data(), peer_.size()) != 0) {
            continue;
        }
        // 6. The kernel's arrival time (our loop may read the frame much later).
        Received received{static_cast<std::size_t>(n), now_ns()};
        for (cmsghdr* c = CMSG_FIRSTHDR(&message); c != nullptr; c = CMSG_NXTHDR(&message, c)) {
            if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_TIMESTAMPNS) {
                timespec stamp{};
                std::memcpy(&stamp, CMSG_DATA(c), sizeof(stamp));
                received.arrived_ns = static_cast<std::uint64_t>(stamp.tv_sec) * 1'000'000'000ULL +
                                      static_cast<std::uint64_t>(stamp.tv_nsec);
            }
        }
        return received;
    }
    return std::nullopt;
}

}  // namespace hylink
