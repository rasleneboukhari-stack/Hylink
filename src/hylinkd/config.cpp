// SPDX-License-Identifier: MIT
#include "config.hpp"

#include "config_file.hpp"

#include <net/if.h>

#include <charconv>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>

namespace hylink {
namespace {

// Returned by a setter: empty = fine, otherwise what is wrong with the value.
using Setter = std::function<std::string(const std::string& value)>;

// A number of type T within [min, max], nothing after it. NaN fails the comparison.
template <typename T>
Setter number(T& out, T min, T max) {
    return [&out, min, max](const std::string& value) -> std::string {
        T parsed{};
        const char* end = value.data() + value.size();
        const auto result = std::from_chars(value.data(), end, parsed);
        if (result.ec != std::errc{} || result.ptr != end) return "not a valid number";
        if (!(parsed >= min && parsed <= max)) {
            std::ostringstream range;
            range << "must be between " << min << " and " << max;
            return range.str();
        }
        out = parsed;
        return "";
    };
}

Setter interface_name(std::string& out) {
    return [&out](const std::string& value) -> std::string {
        if (value.size() >= IFNAMSIZ || value.find_first_of(" \t/") != std::string::npos) {
            return "not an interface name";
        }
        out = value;
        return "";
    };
}

Setter mac_address(MacAddress& out) {
    return [&out](const std::string& value) -> std::string {
        const auto mac = parse_mac(value);
        if (!mac) return "not a MAC address";
        if ((*mac)[0] & 1) return "must not be a multicast address";
        out = *mac;
        return "";
    };
}

Setter boolean(bool& out) {
    return [&out](const std::string& value) -> std::string {
        if (value != "true" && value != "false") return "must be true or false";
        out = value == "true";
        return "";
    };
}

}  // namespace

Config parse_config(const std::string& text, const std::string& file) {
    Config c;

    // 1. Every key we know, and where its value goes.
    std::uint64_t hold_ms = c.controller.hold_ns / 1'000'000;
    const std::uint16_t any_port = 65535;
    std::map<std::pair<std::string, std::string>, Setter> known;
    for (auto [name, link] : {std::pair{"wired", &c.wired}, std::pair{"wifi", &c.wifi}}) {
        known[{name, "interface"}] = interface_name(link->interface);
        known[{name, "peer_mac"}] = mac_address(link->peer_mac);
    }
    // 2. Up to here: the link keys, which are all required. Everything below is optional.
    std::set<std::pair<std::string, std::string>> missing;
    for (const auto& item : known) missing.insert(item.first);

    known[{"app", "listen_port"}] = number<std::uint16_t>(c.listen_port, 1, any_port);
    known[{"app", "deliver_port"}] = number<std::uint16_t>(c.deliver_port, 1, any_port);
    known[{"controller", "hold_ms"}] = number<std::uint64_t>(hold_ms, 0, 3'600'000);
    known[{"controller", "always_redundant"}] = boolean(c.controller.always_redundant);
    known[{"thresholds", "degraded_loss"}] = number(c.thresholds.degraded_loss, 0.001, 1.0);
    known[{"thresholds", "failed_loss"}] = number(c.thresholds.failed_loss, 0.001, 1.0);
    known[{"thresholds", "degraded_rtt_ms"}] = number(c.thresholds.degraded_rtt_ms, 0.001, 60'000.0);
    known[{"thresholds", "failed_rtt_ms"}] = number(c.thresholds.failed_rtt_ms, 0.001, 60'000.0);
    known[{"thresholds", "down_cycles"}] = number(c.thresholds.down_cycles, 1, 100'000);
    known[{"thresholds", "up_cycles"}] = number(c.thresholds.up_cycles, 1, 100'000);

    // 3. Read the file: each entry must be a known key with a good value.
    for (const auto& entry : parse_config_text(text, file)) {
        const auto setter = known.find({entry.section, entry.key});
        if (setter == known.end()) {
            config_error(file, entry.line, "unknown key \"" + entry.key + "\" in [" + entry.section + "]");
        }
        const std::string problem = setter->second(entry.value);
        if (!problem.empty()) config_error(file, entry.line, entry.key + ": " + problem + ": \"" + entry.value + "\"");
        missing.erase(setter->first);
    }
    if (!missing.empty()) {
        config_error(file, 0, "missing \"" + missing.begin()->second + "\" in [" + missing.begin()->first + "]");
    }
    c.controller.hold_ns = hold_ms * 1'000'000;

    // 4. Values that only make sense together.
    if (c.wired.interface == c.wifi.interface) {
        config_error(file, 0, "[wired] and [wifi] must use different interfaces");
    }
    if (c.thresholds.degraded_loss >= c.thresholds.failed_loss) {
        config_error(file, 0, "degraded_loss must be below failed_loss");
    }
    if (c.thresholds.degraded_rtt_ms >= c.thresholds.failed_rtt_ms) {
        config_error(file, 0, "degraded_rtt_ms must be below failed_rtt_ms");
    }
    return c;
}

Config load_config(const std::string& path) {
    std::ifstream input(path);
    if (!input) config_error(path, 0, "cannot open");
    std::ostringstream text;
    text << input.rdbuf();
    if (input.bad() || text.fail()) config_error(path, 0, "cannot read");
    return parse_config(text.str(), path);
}

}  // namespace hylink
