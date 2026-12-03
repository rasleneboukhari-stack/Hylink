// SPDX-License-Identifier: MIT
// Reads "[section]" / "key = value" text. Only the format; what the keys mean is decided by the
// caller (src/hylinkd/config.cpp). A '#' at the start of a line or after a space is a comment.
#pragma once

#include <string>
#include <vector>

namespace hylink {

struct ConfigEntry {
    std::string section;
    std::string key;
    std::string value;
    int line = 0;
};

// "file:12: message" (line 0: "file: message")
[[noreturn]] void config_error(const std::string& file, int line, const std::string& message);

// Throws std::runtime_error on a broken line or a key given twice.
std::vector<ConfigEntry> parse_config_text(const std::string& text, const std::string& file);

}  // namespace hylink
