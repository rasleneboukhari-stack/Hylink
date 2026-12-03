// SPDX-License-Identifier: MIT
#include "carrier.hpp"

#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace hylink {

std::vector<LinkEvent> parse_link_messages(const std::uint8_t* buffer, std::size_t length) {
    std::vector<LinkEvent> events;
    // A buffer can hold several messages back to back. NLMSG_OK checks that the next one is
    // complete; NLMSG_NEXT jumps over it (and lowers `remaining`).
    int remaining = static_cast<int>(length);
    for (auto* message = reinterpret_cast<const nlmsghdr*>(buffer); NLMSG_OK(message, remaining);
         message = NLMSG_NEXT(message, remaining)) {
        if (message->nlmsg_type != RTM_NEWLINK && message->nlmsg_type != RTM_DELLINK) continue;
        if (message->nlmsg_len < NLMSG_LENGTH(sizeof(ifinfomsg))) continue;  // too short

        // Payload: a fixed ifinfomsg (index, flags), then attributes (type-length-value).
        const auto* info = static_cast<const ifinfomsg*>(NLMSG_DATA(message));
        LinkEvent event;
        event.carrier = message->nlmsg_type == RTM_NEWLINK && (info->ifi_flags & IFF_UP) &&
                        (info->ifi_flags & IFF_RUNNING);

        // Find the IFLA_IFNAME attribute: the interface name as a C string.
        int attributes_left = static_cast<int>(IFLA_PAYLOAD(message));
        for (auto* attribute = IFLA_RTA(info); RTA_OK(attribute, attributes_left);
             attribute = RTA_NEXT(attribute, attributes_left)) {
            if (attribute->rta_type == IFLA_IFNAME) {
                const auto* name = static_cast<const char*>(RTA_DATA(attribute));
                event.name.assign(name, strnlen(name, RTA_PAYLOAD(attribute)));
            }
        }
        if (!event.name.empty()) events.push_back(event);
    }
    return events;
}

CarrierWatcher::CarrierWatcher(const std::vector<std::string>& names) {
    for (const auto& name : names) interfaces_.push_back({name, false});

    // Subscribe FIRST, then read the current state: a change in between is not missed.
    fd_ = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    if (fd_ < 0) throw std::runtime_error("netlink socket: " + std::string(std::strerror(errno)));
    sockaddr_nl address{};
    address.nl_family = AF_NETLINK;
    address.nl_groups = RTMGRP_LINK;  // "tell me about every interface change"
    if (::bind(fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        const std::string error = std::strerror(errno);
        ::close(fd_);
        throw std::runtime_error("netlink bind: " + error);
    }
    read_current_state();
}

CarrierWatcher::~CarrierWatcher() {
    if (fd_ >= 0) ::close(fd_);
}

void CarrierWatcher::read_current_state() {
    // Netlink only reports CHANGES, so ask once directly: SIOCGIFFLAGS = "give me the flags".
    const int s = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    for (auto& watched : interfaces_) {
        ifreq request{};
        std::strncpy(request.ifr_name, watched.name.c_str(), IFNAMSIZ - 1);
        watched.carrier = s >= 0 && ::ioctl(s, SIOCGIFFLAGS, &request) == 0 &&
                          (request.ifr_flags & IFF_UP) && (request.ifr_flags & IFF_RUNNING);
    }
    if (s >= 0) ::close(s);
}

void CarrierWatcher::poll() {
    alignas(nlmsghdr) std::uint8_t buffer[8192];
    for (int i = 0; i < 64; ++i) {  // bounded, like the probe replies
        const ssize_t n = ::recv(fd_, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (n < 0) {
            // ENOBUFS: too many changes at once, the kernel dropped some messages.
            // We no longer know what we missed, so ask for the current state again.
            if (errno == ENOBUFS) {
                read_current_state();
                continue;
            }
            return;  // EAGAIN: nothing waiting
        }
        for (const LinkEvent& event : parse_link_messages(buffer, static_cast<std::size_t>(n))) {
            for (auto& watched : interfaces_) {
                if (watched.name == event.name) watched.carrier = event.carrier;
            }
        }
    }
}

bool CarrierWatcher::carrier(const std::string& name) const {
    for (const auto& watched : interfaces_) {
        if (watched.name == name) return watched.carrier;
    }
    return false;
}

}  // namespace hylink
