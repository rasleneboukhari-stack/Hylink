#!/bin/sh
# SPDX-License-Identifier: MIT
# Inside the QEMU image: the two-node lab with a simulated Wi-Fi link (real mac80211 code).
#   nsA eth0.100 -- veth, VLAN 100 -- nsB eth0.100
#   nsA wlan0 (client)  ~~ hwsim ~~  nsB wlan0 (access point itself, so nothing has to forward)
set -eu
HYLINK_WIFI=hwsim sh /tmp/setup.sh
modprobe mac80211_hwsim radios=2

n=0
for phy in $(ls /sys/class/ieee80211 | sort); do
    ns=nsA; [ "$n" = 1 ] && ns=nsB
    old="$(ls "/sys/class/ieee80211/$phy/device/net" | head -1)"
    iw phy "$phy" set netns name "$ns"
    ip -n "$ns" link set "$old" down
    [ "$old" = wlan0 ] || ip -n "$ns" link set "$old" name wlan0
    n=$((n + 1))
done

# A password only for this simulation.
cat >/tmp/hostapd.conf <<'CONF'
interface=wlan0
driver=nl80211
ssid=hylink
hw_mode=g
channel=1
wmm_enabled=1
wpa=2
wpa_key_mgmt=WPA-PSK
rsn_pairwise=CCMP
wpa_passphrase=hylink-simulation
CONF
cat >/tmp/wpa.conf <<'CONF'
network={
    ssid="hylink"
    psk="hylink-simulation"
    scan_freq=2412
}
CONF
ip netns exec nsB hostapd -B -P /tmp/hostapd.pid /tmp/hostapd.conf >/dev/null
ip netns exec nsA wpa_supplicant -B -i wlan0 -c /tmp/wpa.conf >/dev/null
i=0
until ip -n nsA link show wlan0 | grep -q LOWER_UP; do
    i=$((i + 1)); [ "$i" -lt 30 ] || { echo "Wi-Fi did not connect" >&2; exit 1; }
    sleep 1
done
# Power saving would make the client sleep and delay frames to it.
ip netns exec nsA iw dev wlan0 set power_save off
ip link set hwsim0 up   # sees every radio frame
echo "Wi-Fi connected after about $i s"
