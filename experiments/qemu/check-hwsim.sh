#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs INSIDE the QEMU image (as root): hylinkd over simulated Wi-Fi, started by systemd.
#   experiments/qemu/run.sh check-hwsim.sh      (from the host, with the image running)
set -eu
. /tmp/lab.sh
[ -e /run/netns/nsA ] || sh /tmp/setup-hwsim.sh

start() { configure wlan0 "$1"; systemctl restart hylinkd@receiver; systemctl restart hylinkd@sender; sleep 4; }
# Last state of a link ("wlan0") or of "mode" logged by the sender
last() {
    journalctl -u hylinkd@sender -o cat | awk -v x="$1" '$4 == x && $6 == "->" { s = $7 } END { print s }'
}
# Radio frames from the client with Wi-Fi priority $1 (header + 2 bytes QoS at offset 24, client to AP)
radio_frames() {
    tcpdump -Z root -n -i hwsim0 "wlan type data subtype qos-data and wlan addr2 $(mac nsA wlan0) and wlan[24] & 0x0f = $1" \
        >/tmp/radio.txt 2>/tmp/radio.err & dump=$!
    sleep 4; kill -INT "$dump"; wait "$dump" || true
    sed -n 's/^\([0-9]*\) packets captured/\1/p' /tmp/radio.err   # nothing if tcpdump did not run
}

check "hylink-wifi reads nl80211" "$(ip netns exec nsA hylink-wifi wlan0 1)" "wlan0 signal -[0-9]+ dBm, .*"

start true
check "only CAP_NET_RAW" "$(awk '/^CapEff/ {print $2}' "/proc/$(pid sender)/status")" 0000000000002000
check "wlan0" "$(last wlan0)" HEALTHY
traffic 1000; end_traffic
check "received, no fault" "$(received)" 1000
check "radio frames with priority 5 (4 s of probes)" "$(radio_frames 5)" "[1-9][0-9]{2}"
check "radio frames with priority 0" "$(radio_frames 0)" 0

traffic 1000
sleep 1; ip -n nsB link set eth0 down; sleep 2; ip -n nsB link set eth0 up
end_traffic
check "received, eth0 unplugged" "$(received)" 1000

traffic 1000
sleep 1; kill "$(cat /tmp/hostapd.pid)"; sleep 2
check "wlan0 while the access point is off" "$(last wlan0)" FAILED
end_traffic
check "received, access point off" "$(received)" 1000
ip netns exec nsB hostapd -B -P /tmp/hostapd.pid /tmp/hostapd.conf >/dev/null
i=0; until [ "$(last wlan0)" = HEALTHY ] || [ "$i" -ge 40 ]; do sleep 1; i=$((i + 1)); done
check "wlan0 recovers by itself" "$(last wlan0)" HEALTHY
echo "      after about $i s"

start false
check "default mode" "$(last mode)" WIRED_ONLY
traffic 1000
sleep 1; ip -n nsB link set eth0 down; sleep 2
check "mode while eth0 is unplugged" "$(last mode)" FAILOVER
ip -n nsB link set eth0 up
end_traffic
check "received, default mode (a few lost)" "$(received)" "(99[0-9]|1000)"
finish
