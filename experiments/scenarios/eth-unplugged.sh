#!/bin/sh
# SPDX-License-Identifier: MIT
# Scenario: the Ethernet cable is pulled at the FAR end for 2 s, default mode (not redundant).
# Expected: detected within 50 ms, traffic moves to Wi-Fi and back. A few frames may be lost.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "${HYLINK_LAB:-}" = 1 ] || exec "$HERE/../netns/lab.sh" "sh $HERE/eth-unplugged.sh"
. "$HERE/common.sh"

start_hylink
start_traffic 5000
sleep 1
fault "eth0 down" ip netns exec nsB ip link set eth0 down
sleep 2
fault "eth0 up" ip netns exec nsB ip link set eth0 up
stop_traffic
sleep 1
stop_hylink

echo "eth-unplugged (default mode)"
check "eth0.100 states" "$(states eth0.100)" "HEALTHY FAILED (DEGRADED )?HEALTHY"
check "reaction ms" "$(reaction_ms "eth0 down" eth0.100 FAILED)" "[0-4]?[0-9]"
check "wlan0.100 states" "$(states wlan0.100)" "HEALTHY"
check "modes before" "$(states mode "" "eth0 down")" "REDUNDANCY WIRED_ONLY"
check "modes while down" "$(states mode "eth0 down" "eth0 up")" "REDUNDANCY FAILOVER"
check "modes after" "$(states mode "eth0 up")" "REDUNDANCY WIRED_ONLY"
check "frames lost" "$(lost)" "[0-4]?[0-9]"
finish
