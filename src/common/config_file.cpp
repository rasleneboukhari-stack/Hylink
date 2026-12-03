// SPDX-License-Identifier: MIT
#include "config_file.hpp"

#include <sstream>
#include <stdexcept>

namespace hylink {
namespace {

std::string trim(const std::string& text) {
    const char* spaces = " \t\r";
    const auto first = text.find_first_not_of(spaces);
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

std::string without_comment(const std::string& line) {
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '#' && (i == 0 || line[i - 1] == ' ' || line[i - 1] == '\t')) return line.substr(0, i);
    }
    return line;
}

}  // namespace

void config_error(const std::string& file, int line, const std::string& message) {
    throw std::runtime_error(file + ":" + (line > 0 ? std::to_string(line) + ":" : "") + " " + message);
}

std::vector<ConfigEntry> parse_config_text(const std::string& text, const std::string& file) {
    std::vector<ConfigEntry> entries;
    std::istringstream input(text);
    std::string raw;
    std::string section;
    for (int number = 1; std::getline(input, raw); ++number) {
        // 1. Nothing left after removing comment and spaces: skip.
        const std::string line = trim(without_comment(raw));
        if (line.empty()) continue;

        // 2. [section]
        if (line.front() == '[') {
            section = line.back() == ']' ? trim(line.substr(1, line.size() - 2)) : "";
            if (section.empty()) config_error(file, number, "expected [section]");
            continue;
        }

        // 3. key = value
        const auto equals = line.find('=');
        ConfigEntry entry;
        entry.section = section;
        entry.line = number;
        if (equals != std::string::npos) {
            entry.key = trim(line.substr(0, equals));
            entry.value = trim(line.substr(equals + 1));
        }
        if (entry.key.empty() || entry.value.empty()) config_error(file, number, "expected key = value");
        if (section.empty()) config_error(file, number, "\"" + entry.key + "\" is before the first [section]");
        for (const auto& other : entries) {
            if (other.section == section && other.key == entry.key) {
                config_error(file, number, "\"" + entry.key + "\" already set on line " + std::to_string(other.line));
            }
        }
        entries.push_back(entry);
    }
    return entries;
}

}  // namespace hylink
