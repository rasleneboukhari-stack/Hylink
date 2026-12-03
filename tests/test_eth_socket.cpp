// SPDX-License-Identifier: MIT
// Sending and receiving is checked in the lab (experiments/scenarios/redundancy.sh).
#include "eth_socket.hpp"

#include <gtest/gtest.h>

TEST(EthSocket, ParseMac) {
    const auto mac = hylink::parse_mac("02:00:aB:cd:0e:ff");
    ASSERT_TRUE(mac);
    EXPECT_EQ(*mac, (hylink::MacAddress{0x02, 0x00, 0xAB, 0xCD, 0x0E, 0xFF}));
    for (const char* bad : {"", "02:00:ab:cd:0e", "02:00:ab:cd:0e:ff:01", "02:00:ab:cd:0e:gg", "02-00-ab-cd-0e-ff"}) {
        EXPECT_FALSE(hylink::parse_mac(bad)) << bad;
    }
}
