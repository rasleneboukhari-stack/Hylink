#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs INSIDE the QEMU image (as root): the sensor driver on a fake chip (i2c-stub).
#   experiments/qemu/run.sh check-sensor.sh      (from the host, with the image running)
set -eu
. /tmp/lab.sh

modprobe i2c-stub chip_addr=0x48
bus="$(i2cdetect -l | sed -n 's/^i2c-\([0-9]*\).*SMBus stub.*/\1/p')"
DEV="/sys/bus/i2c/devices/$bus-0048"
# The chip sends the high byte first, i2cset words are low byte first: 0x1900 is written as 0x0019.
chip() { i2cset -f -y "$bus" 0x48 0x00 "0x$(echo "$1" | sed 's/\(..\)\(..\)/\2\1/')" w; }
temp() { cat "$DEV"/hwmon/hwmon*/temp1_input 2>/dev/null || echo error; }
problems() { dmesg | grep -cE "WARNING|BUG:|Oops|Call trace" || true; }

chip 1900
modprobe hylink_sensor
echo hylink_sensor 0x48 >"/sys/bus/i2c/devices/i2c-$bus/new_device"
check "name" "$(cat "$DEV"/hwmon/hwmon*/name)" hylink_sensor
check "read-only" "$(ls -l "$DEV"/hwmon/hwmon*/temp1_input | cut -c1-10)" "-r--r--r--"

#     register  milli-degrees (rounded to whole milli-degrees)
while read -r register expected; do
    chip "$register"
    check "register 0x$register" "$(temp)" "$expected"
done <<'EOT'
1900 25000
0000 0
0010 63
fff0 -63
e700 -25000
7ff0 127938
8000 -128000
EOT

echo hylink_sensor 0x49 >"/sys/bus/i2c/devices/i2c-$bus/new_device"
check "missing chip: no sensor" "$(ls -d /sys/bus/i2c/devices/"$bus"-0049/hwmon 2>/dev/null | wc -l)" 0
check "missing chip: reported" "$(dmesg | grep -c 'hylink_sensor.*no answer from the sensor')" "[1-9][0-9]*"
echo 0x49 >"/sys/bus/i2c/devices/i2c-$bus/delete_device"

# Load and unload while another process keeps reading
chip 1900
( while [ ! -e /tmp/stop ]; do temp >/dev/null; done ) & reader=$!
i=0
while [ "$i" -lt 20 ]; do rmmod hylink_sensor; modprobe hylink_sensor; i=$((i + 1)); done
touch /tmp/stop; wait "$reader"; rm -f /tmp/stop
check "works after 20 unloads during reads" "$(temp)" 25000
rmmod hylink_sensor
check "unloaded: file is gone" "$(temp)" error
check "kernel warnings" "$(problems)" 0
exit "$failures"
