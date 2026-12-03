#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs INSIDE the QEMU image (as root): the talker's GPIO pulse on a fake chip (gpio-sim).
#   experiments/qemu/run.sh check-gpio.sh      (from the host, with the image running)
set -eu
. /tmp/lab.sh

modprobe gpio-sim
mountpoint -q /sys/kernel/config || mount -t configfs none /sys/kernel/config
bank=/sys/kernel/config/gpio-sim/hylink/bank0
mkdir -p "$bank"
echo 8 >"$bank/num_lines"; echo hylink-sim >"$bank/label"; echo 1 >/sys/kernel/config/gpio-sim/hylink/live
dev="$(cat /sys/kernel/config/gpio-sim/hylink/dev_name)"; chip="$(cat "$bank/chip_name")"
pin="/sys/devices/platform/$dev/$chip/sim_gpio3/value"

# Looks at the pin as fast as the shell can while the talker sends; counts highs and lows.
sample() {
    hylink-talker --dst 127.0.0.1 --port 6999 --period-us 2000 --count 1500 "$@" >/tmp/talker.log 2>&1 & talker=$!
    sleep 0.5; user="$(gpioinfo -c "$chip" 3 2>/dev/null || true)"
    high=0; low=0
    while kill -0 "$talker" 2>/dev/null; do
        read -r v <"$pin"
        if [ "$v" = 1 ]; then high=$((high + 1)); else low=$((low + 1)); fi
    done
    wait "$talker" || true
}

sample
check "without --gpio the pin stays low" "$high" 0
sample --gpio "$chip:3"
check "pin seen high and low while sending" "$([ "$high" -gt 0 ] && [ "$low" -gt 0 ] && echo yes || echo "high $high low $low")" yes
echo "      high $high, low $low samples"
check "line belongs to the talker" "$(echo "$user" | grep -c 'output.*hylink-talker')" 1
check "all sent, no GPIO errors" "$(grep -c '^sent 1500, send errors 0, gpio errors 0' /tmp/talker.log)" 1
check "low afterwards" "$(cat "$pin")" 0

sample --gpio hylink-sim:3
check "chip by label works too" "$([ "$high" -gt 0 ] && echo yes)" yes
hylink-talker --dst 127.0.0.1 --port 6999 --gpio "$chip:99" >/tmp/talker.log 2>&1 && code=0 || code=$?
check "wrong line: stops with an error" "$code $(grep -c 'GPIO' /tmp/talker.log)" "1 1"
gpioset -c "$chip" 3=0 & other=$!; sleep 0.5
hylink-talker --dst 127.0.0.1 --port 6999 --gpio "$chip:3" >/tmp/talker.log 2>&1 && code=0 || code=$?
kill "$other"; wait "$other" 2>/dev/null || true
check "line used by another program: stops with an error" "$code $(grep -c 'busy' /tmp/talker.log)" "1 1"

hylink-talker --dst 127.0.0.1 --port 6999 --gpio "$chip:3" >/dev/null 2>&1 & talker=$!
sleep 0.5; kill -INT "$talker"; wait "$talker" || true
check "low after Ctrl+C" "$(cat "$pin")" 0
exit "$failures"
