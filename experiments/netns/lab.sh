#!/bin/sh
# SPDX-License-Identifier: MIT
# Rootless network lab: two namespaces (nsA, nsB) joined by an "Ethernet" and a
# "Wi-Fi" link. Needs no sudo; everything disappears when the command exits.
#
#   lab.sh                    interactive shell inside the lab
#   lab.sh 'command ...'      run a command inside the lab
#   lab.sh --check            self-test: ping all links, verify VLAN 100 / PCP 5
#
# Inside, run programs with:  ip netns exec nsA <prog>
# Capture with:  ip netns exec nsB tcpdump -Z root -e -i eth0 -w eth.pcap
#   (-Z root: the tcpdump user does not exist inside the sandbox)
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"

if [ "${HYLINK_LAB:-}" != 1 ]; then
    # Become "root" in a private user + network + mount namespace.
    HYLINK_LAB=1 exec unshare -Urnm --propagation private "$0" "$@"
fi

mount -t tmpfs lab-netns /run/netns   # private, so `ip netns` works without root
sh "$HERE/setup.sh"

check() {
    fail=0
    for dst in 10.10.1.2 10.10.2.2 10.100.1.2 10.100.2.2; do
        if ip netns exec nsA ping -c 1 -W 1 "$dst" >/dev/null; then echo "ping $dst ok"
        else echo "ping $dst FAILED"; fail=1; fi
    done

    # One UDP packet with socket priority 5 over eth0.100; capture on nsB's eth0.
    cap="$(mktemp)"
    ip netns exec nsB tcpdump -Z root -l -n -e -c 1 -i eth0 vlan 100 and udp port 9999 >"$cap" 2>/dev/null &
    sleep 1
    ip netns exec nsA python3 -c '
import socket
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_PRIORITY, 5)
s.sendto(b"hylink", ("10.100.1.2", 9999))'
    wait
    if grep -q "vlan 100, p 5" "$cap"; then echo "VLAN 100 PCP 5 ok"
    else echo "VLAN 100 PCP 5 FAILED:"; cat "$cap"; fail=1; fi
    rm -f "$cap"
    return "$fail"
}

case "${1:-}" in
    --check) check ;;
    "")      echo "HyLink lab: nsA, nsB ready (exit to tear down)"; exec "${SHELL:-/bin/sh}" ;;
    *)       exec sh -c "$1" ;;
esac
