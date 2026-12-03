// SPDX-License-Identifier: MIT
// One GPIO output, through the kernel's GPIO interface (/dev/gpiochipN), no library needed.
#pragma once

#include "fd.hpp"

#include <cstdint>
#include <string>

namespace hylink {

struct GpioName {
    std::string chip;  // device name ("gpiochip0") or label ("pinctrl-rp1")
    std::uint32_t line = 0;
};
GpioName parse_gpio(const std::string& text);  // "gpiochip0:17"; throws std::invalid_argument

class GpioLine {
public:
    explicit GpioLine(const GpioName& name);  // output, starts low; throws std::runtime_error
    ~GpioLine() { set(false); }
    GpioLine(const GpioLine&) = delete;
    GpioLine& operator=(const GpioLine&) = delete;

    bool set(bool high);

private:
    UniqueFd line_;
};

}  // namespace hylink
