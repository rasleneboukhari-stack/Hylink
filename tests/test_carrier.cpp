// SPDX-License-Identifier: MIT
// Netlink parsing with hand-made kernel messages (no kernel needed).
#include "carrier.hpp"

#include <gtest/gtest.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>

#include <cstring>
#include <vector>

using hylink::parse_link_messages;

namespace {

// Appends one link message (header + ifinfomsg + IFLA_IFNAME attribute), aligned like the kernel does.
void add_link_message(std::vector<std::uint8_t>& out, std::uint16_t type, const char* name, unsigned flags) {
    const std::size_t name_len = std::strlen(name) + 1;
    const std::size_t total = NLMSG_LENGTH(sizeof(ifinfomsg)) + RTA_SPACE(name_len);
    std::vector<std::uint8_t> message(NLMSG_ALIGN(total), 0);

    auto* header = reinterpret_cast<nlmsghdr*>(message.data());
    header->nlmsg_len = static_cast<std::uint32_t>(total);
    header->nlmsg_type = type;

    auto* info = static_cast<ifinfomsg*>(NLMSG_DATA(header));
    info->ifi_flags = flags;

    auto* attribute = IFLA_RTA(info);
    attribute->rta_type = IFLA_IFNAME;
    attribute->rta_len = static_cast<unsigned short>(RTA_LENGTH(name_len));
    std::memcpy(RTA_DATA(attribute), name, name_len);

    out.insert(out.end(), message.begin(), message.end());
}

}  // namespace

TEST(Carrier, UpAndRunningMeansCarrier) {
    std::vector<std::uint8_t> buffer;
    add_link_message(buffer, RTM_NEWLINK, "eth0", IFF_UP | IFF_RUNNING);
    const auto events = parse_link_messages(buffer.data(), buffer.size());
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].name, "eth0");
    EXPECT_TRUE(events[0].carrier);
}

TEST(Carrier, UpWithoutRunningIsNoCarrier) {
    std::vector<std::uint8_t> buffer;
    add_link_message(buffer, RTM_NEWLINK, "wlan0", IFF_UP);  // switched on, cable pulled
    add_link_message(buffer, RTM_NEWLINK, "eth0", 0);        // switched off
    const auto events = parse_link_messages(buffer.data(), buffer.size());
    ASSERT_EQ(events.size(), 2u);  // two messages in one buffer
    EXPECT_FALSE(events[0].carrier);
    EXPECT_FALSE(events[1].carrier);
}

TEST(Carrier, DeletedInterfaceHasNoCarrier) {
    std::vector<std::uint8_t> buffer;
    add_link_message(buffer, RTM_DELLINK, "wlan0", IFF_UP | IFF_RUNNING);
    const auto events = parse_link_messages(buffer.data(), buffer.size());
    ASSERT_EQ(events.size(), 1u);
    EXPECT_FALSE(events[0].carrier);
}

TEST(Carrier, OtherMessagesAndTruncatedDataAreIgnored) {
    std::vector<std::uint8_t> buffer;
    add_link_message(buffer, RTM_NEWADDR, "eth0", IFF_UP | IFF_RUNNING);  // address change, not link
    EXPECT_TRUE(parse_link_messages(buffer.data(), buffer.size()).empty());

    buffer.clear();
    add_link_message(buffer, RTM_NEWLINK, "eth0", IFF_UP | IFF_RUNNING);
    EXPECT_TRUE(parse_link_messages(buffer.data(), buffer.size() - 8).empty());  // cut off
    EXPECT_TRUE(parse_link_messages(buffer.data(), 4).empty());
}
