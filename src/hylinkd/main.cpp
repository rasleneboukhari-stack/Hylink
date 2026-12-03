// SPDX-License-Identifier: MIT
// hylinkd --role sender|receiver [--config /etc/hylink/hylinkd.conf]
#include "config.hpp"
#include "log.hpp"
#include "receiver.hpp"
#include "sender.hpp"

#include <csignal>
#include <exception>
#include <stdexcept>
#include <string>

namespace {

volatile sig_atomic_t stop_requested = 0;

extern "C" void handle_signal(int) {
    stop_requested = 1;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        // 1. Options
        std::string role;
        std::string path = "/etc/hylink/hylinkd.conf";
        for (int i = 1; i < argc; i += 2) {
            const std::string name = argv[i];
            if (i + 1 >= argc) throw std::invalid_argument("missing value for " + name);
            if (name == "--role") {
                role = argv[i + 1];
            } else if (name == "--config") {
                path = argv[i + 1];
            } else {
                throw std::invalid_argument("unknown option " + name);
            }
        }
        if (role != "sender" && role != "receiver") throw std::invalid_argument("--role sender|receiver is required");
        const hylink::Config config = hylink::load_config(path);

        // 2. Ctrl+C and systemctl stop (no SA_RESTART: they also wake poll()).
        struct sigaction action {};
        action.sa_handler = handle_signal;
        sigemptyset(&action.sa_mask);
        sigaction(SIGINT, &action, nullptr);
        sigaction(SIGTERM, &action, nullptr);

        // 3. Run until stopped
        if (role == "sender") {
            hylink::Sender(config).run(stop_requested);
        } else {
            hylink::Receiver(config).run(stop_requested);
        }
        return 0;
    } catch (const std::exception& error) {
        hylink::log_error(error.what());
        return 1;
    }
}
