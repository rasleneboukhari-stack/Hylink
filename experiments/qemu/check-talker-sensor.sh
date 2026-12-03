#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs INSIDE the QEMU image (as root): driver -> talker -> hylinkd -> hylinkd -> listener.
#   experiments/qemu/run.sh check-talker-sensor.sh      (from the host, with the image running)
set -eu
. /tmp/lab.sh
[ -e /run/netns/nsA ] || sh /tmp/setup.sh
configure wlan0.100 false
systemctl restart hylinkd@receiver hylinkd@sender
sleep 4

modprobe i2c-stub chip_addr=0x48
bus="$(i2cdetect -l | sed -n 's/^i2c-\([0-9]*\).*SMBus stub.*/\1/p')"
chip() { i2cset -f -y "$bus" 0x48 0x00 "$1" w; }   # low byte first: 0x1900 = 0x0019
chip 0x0019
modprobe hylink_sensor
echo hylink_sensor 0x48 >"/sys/bus/i2c/devices/i2c-$bus/new_device"
run() {
    ip netns exec nsB hylink-listener >/tmp/listener.log & listener=$!
    sleep 1
    ip netns exec nsA hylink-talker --dst 127.0.0.1 --port 6000 --period-us 5000 --count "$1" --sensor hylink_sensor \
        >/tmp/talker.log 2>&1 & talker=$!
}
field() { sed -n "s/.*, sensor $1 \(-\{0,1\}[0-9]*\).*/\1/p" /tmp/listener.log; }

run 400; sleep 1; chip 0x00e7; end_traffic
check "received" "$(received)" 400
check "chip changed while sending: -25 C arrives" "$(field mC)" -25000
check "flagged (start only)" "$(field invalid)" "[0-9]|[1-4][0-9]"

run 1200; sleep 1; rmmod hylink_sensor; sleep 3; modprobe hylink_sensor; end_traffic
check "driver unloaded while sending: received" "$(received)" 1200
check "flagged while it was gone" "$(field invalid)" "[2-6][0-9][0-9]"
check "trusted again at the end" "$(field mC)" -25000
check "one warning, one recovery" "$(grep -c 'cannot read' /tmp/talker.log) $(grep -c 'works again' /tmp/talker.log)" "1 1"
finish
