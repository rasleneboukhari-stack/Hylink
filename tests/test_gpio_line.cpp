// SPDX-License-Identifier: MIT
// Setting a line is checked in QEMU with gpio-sim (experiments/qemu/check-gpio.sh).
#include "gpio_line.hpp"

#include <gtest/gtest.h>

TEST(GpioLine, ParseName) {
    const auto name = hylink::parse_gpio("gpiochip0:17");
    EXPECT_EQ(name.chip, "gpiochip0");
    EXPECT_EQ(name.line, 17u);
    EXPECT_EQ(hylink::parse_gpio("gpio-sim.0:node0:3").chip, "gpio-sim.0:node0");
    for (const char* bad : {"", "17", "gpiochip0", ":17", "gpiochip0:", "gpiochip0:x", "gpiochip0:1x", "gpiochip0:-1"}) {
        EXPECT_THROW(hylink::parse_gpio(bad), std::invalid_argument) << bad;
    }
}
