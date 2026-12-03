#!/bin/sh
# SPDX-License-Identifier: MIT
# Builds the two-node lab. Run it through lab.sh (it must be inside the sandbox).
#
#   nsA                                   nsB
#   eth0      10.10.1.1/24  ── veth ──    eth0      10.10.1.2/24   "Ethernet"
#   eth0.100  10.100.1.1/24               eth0.100  10.100.1.2/24  VLAN 100 (critical)
#   wlan0     10.10.2.1/24  ── veth ──    wlan0     10.10.2.2/24   "Wi-Fi" (netem later)
#   wlan0.100 10.100.2.1/24               wlan0.100 10.100.2.2/24  VLAN 100 (critical)
set -eu

ip netns add nsA
ip netns add nsB
for ns in nsA nsB; do ip -n "$ns" link set lo up; done

# link <name> <subnet index>
link() {
    # 4 TX queues so taprio/mqprio can be attached later.
    ip link add tmpA numtxqueues 4 numrxqueues 4 type veth peer name tmpB numtxqueues 4 numrxqueues 4
    ip link set tmpA netns nsA name "$1"
    ip link set tmpB netns nsB name "$1"
    for side in 1 2; do
        ns=nsA; [ "$side" = 2 ] && ns=nsB
        ip -n "$ns" addr add "10.10.$2.$side/24" dev "$1"
        ip -n "$ns" link set "$1" up
        # VLAN 100: socket priority N leaves the wire as PCP N.
        ip -n "$ns" link add link "$1" name "$1.100" type vlan id 100 \
            egress-qos-map 0:0 1:1 2:2 3:3 4:4 5:5 6:6 7:7
        ip -n "$ns" addr add "10.100.$2.$side/24" dev "$1.100"
        ip -n "$ns" link set "$1.100" up
    done
}

link eth0 1
[ "${HYLINK_WIFI:-veth}" = hwsim ] || link wlan0 2   # hwsim: experiments/qemu/setup-hwsim.sh
