#!/bin/sh
# SPDX-License-Identifier: MIT
# Scenario: what happens to the frames (talker -> hylinkd -> hylinkd -> listener).
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "${HYLINK_LAB:-}" = 1 ] || exec "$HERE/../netns/lab.sh" "sh $HERE/redundancy.sh"
. "$HERE/common.sh"

echo "default mode, no fault: Ethernet only"
cap="$TMP/cap"
start_hylink
ip netns exec nsB timeout 8 tcpdump -Z root -l -n -e -c 400 -i eth0 'vlan 100 and ether proto 0x88b5' >"$cap" 2>/dev/null &
dump=$!
start_traffic 2000; stop_traffic; stop_hylink; wait "$dump" || true
check "received" "$(received)" 2000
check "lost" "$(lost)" 0
check "copies over wifi" "$(counter wifi_rx)" 0
check "VLAN 100 priority 5 on all captured frames" "$(grep -c 'vlan 100, p 5' "$cap")" 400
sed -n 's/.*\(latency us.*\)/      \1/p' "$TMP/listener.log"

echo "always_redundant, eth0 unplugged at the far end for 1 s in a 4 s run"
start_hylink true
start_traffic 4000
sleep 1; ip netns exec nsB ip link set eth0 down
sleep 1; ip netns exec nsB ip link set eth0 up
stop_traffic; stop_hylink
check "received" "$(received)" 4000
check "lost" "$(lost)" 0
# 1 s before + 2 s after, minus about 0.75 s in which eth0 proves itself again
check "copies over eth (came back)" "$(counter wired_rx)" "2[0-4][0-9][0-9]"

echo "always_redundant, 20% loss on wlan0"
ip netns exec nsA tc qdisc add dev wlan0 root netem loss 20%
start_hylink true
start_traffic 2000; stop_traffic; stop_hylink
ip netns exec nsA tc qdisc del dev wlan0 root
check "received" "$(received)" 2000
check "lost" "$(lost)" 0

echo "only VLAN 100 breaks on eth0 (the cable and eth0 itself stay up)"
start_hylink
start_traffic 4000
sleep 1
fault "vlan broken" ip netns exec nsB ip link set eth0.100 down
sleep 2
check "plain eth0 still works" "$(ip netns exec nsA ping -c 1 -W 1 10.10.1.2 >/dev/null && echo yes)" yes
ip netns exec nsB ip link set eth0.100 up
stop_traffic
sleep 2
stop_hylink
check "eth0.100 states" "$(states eth0.100)" "HEALTHY (DEGRADED )?FAILED (DEGRADED )?HEALTHY"
check "detected after ms" "$(reaction_ms "vlan broken" eth0.100 FAILED)" "[0-9]{1,3}"
check "lost until Wi-Fi was added (default mode)" "$(lost)" "[0-9]{1,3}"

echo "talker restarts"
start_hylink
start_traffic 500; wait "$talker"
ip netns exec nsA "$BUILD/src/tools/hylink-talker" --dst 127.0.0.1 --port 6000 --count 500 >/dev/null
talker=$!; sleep 0.5; kill -INT "$listener"; wait "$listener" || true
stop_hylink
check "received" "$(received)" 1000
check "restarts" "$(counter restarts)" 1
finish
