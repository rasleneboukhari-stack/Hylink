// SPDX-License-Identifier: MIT
#include "gpio_line.hpp"

#include <fcntl.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>

#include <charconv>
#include <cstring>
#include <filesystem>

namespace hylink {
namespace {

// 1. The chip's number can differ between boots, its label does not: accept both.
int open_chip(const std::string& chip) {
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator("/dev", error)) {
        if (entry.path().filename().string().rfind("gpiochip", 0) != 0) continue;
        const int fd = ::open(entry.path().c_str(), O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        gpiochip_info info{};
        if (::ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) == 0 && (chip == info.name || chip == info.label)) return fd;
        ::close(fd);
    }
    throw std::runtime_error("GPIO chip " + chip + ": not found, or no permission");
}

// 2. Ask for the line as an output that starts low. It stays ours until the fd is closed.
int request_line(const GpioName& name) {
    const UniqueFd chip(open_chip(name.chip));
    gpio_v2_line_request request{};
    request.offsets[0] = name.line;
    request.num_lines = 1;
    std::strncpy(request.consumer, "hylink-talker", sizeof(request.consumer) - 1);
    request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
    check_call(::ioctl(chip.get(), GPIO_V2_GET_LINE_IOCTL, &request),
               "GPIO " + name.chip + ":" + std::to_string(name.line));
    return request.fd;
}

}  // namespace

GpioName parse_gpio(const std::string& text) {
    const auto colon = text.rfind(':');  // a label may contain ':'
    GpioName name;
    if (colon != std::string::npos && colon > 0) {
        name.chip = text.substr(0, colon);
        const char* end = text.data() + text.size();
        const auto result = std::from_chars(text.data() + colon + 1, end, name.line);
        if (result.ec == std::errc{} && result.ptr == end) return name;
    }
    throw std::invalid_argument("--gpio expects chip:line, e.g. gpiochip0:17");
}

GpioLine::GpioLine(const GpioName& name) : line_(request_line(name)) {}

// 3. Bit 0 = the only line we asked for.
bool GpioLine::set(bool high) {
    gpio_v2_line_values values{};
    values.mask = 1;
    values.bits = high ? 1 : 0;
    return ::ioctl(line_.get(), GPIO_V2_LINE_SET_VALUES_IOCTL, &values) == 0;
}

}  // namespace hylink
