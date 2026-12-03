#!/bin/sh
# SPDX-License-Identifier: MIT
# Scenario: a loose connector. eth0 goes down/up every 100 ms for 3 s.
# Expected: eth0.100 goes FAILED and STAYS FAILED while flapping (going up needs 500 ms of good
# samples), then recovers once the link is stable. The mode does not flap either.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "${HYLINK_LAB:-}" = 1 ] || exec "$HERE/../netns/lab.sh" "sh $HERE/flapping.sh"
. "$HERE/common.sh"

start_hylink
fault "flapping starts" true
i=0
while [ "$i" -lt 15 ]; do
    ip netns exec nsA ip link set eth0 down; sleep 0.1
    ip netns exec nsA ip link set eth0 up;   sleep 0.1
    i=$((i + 1))
done
fault "flapping stops" true
sleep 3
stop_hylink

echo "flapping"
check "eth0.100 before" "$(states eth0.100 "" "flapping starts")" "HEALTHY"
check "eth0.100 while flapping" "$(states eth0.100 "flapping starts" "flapping stops")" "FAILED"
check "eth0.100 after" "$(states eth0.100 "flapping stops")" "(DEGRADED )?HEALTHY"
check "modes while flapping" "$(states mode "flapping starts" "flapping stops")" "REDUNDANCY FAILOVER"
check "modes after" "$(states mode "flapping stops")" "REDUNDANCY WIRED_ONLY"
check "wlan0.100 states" "$(states wlan0.100)" "HEALTHY"
finish
