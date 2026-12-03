#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs INSIDE the QEMU image (as root): the two-namespace lab with hylinkd started by systemd.
#   experiments/qemu/run.sh check-hylinkd.sh      (from the host, with the image running)
set -eu
. /tmp/lab.sh

[ -e /run/netns/nsA ] || sh /tmp/setup.sh
configure wlan0.100 true

check "not enabled by default" "$(systemctl is-enabled hylinkd@sender 2>/dev/null || true)" disabled
rm -f /etc/hylink/hylinkd.conf
systemctl start hylinkd@sender || true
check "does not start without a config" "$(systemctl is-active hylinkd@sender || true)" inactive

touch /etc/hylink/hylinkd.conf
systemctl restart hylinkd@receiver hylinkd@sender
sleep 4
check "sender running" "$(systemctl is-active hylinkd@sender || true)" active
check "not root (uid)" "$(awk '/^Uid/ {print ($2 != 0)}' "/proc/$(pid sender)/status")" 1
check "only CAP_NET_RAW" "$(awk '/^CapEff/ {print $2}' "/proc/$(pid sender)/status")" 0000000000002000

traffic 1000; end_traffic
check "received, no fault" "$(received)" 1000

traffic 1000
sleep 1; ip -n nsB link set eth0 down; sleep 2; ip -n nsB link set eth0 up
end_traffic
check "received, eth0 unplugged" "$(received)" 1000

old=$(pid sender)
kill -9 "$old"; sleep 6
check "restarted after kill -9" "$([ "$(pid sender)" != "$old" ] && systemctl is-active hylinkd@sender)" active
traffic 500; end_traffic
check "received after restart" "$(received)" 500

systemctl stop hylinkd@sender hylinkd@receiver
check "clean stop" "$(systemctl show -p Result --value hylinkd@sender)" success
check "summary in the journal" "$(journalctl -u hylinkd@receiver -o cat | grep -c 'receiver stopped: delivered=2500')" 1
finish
