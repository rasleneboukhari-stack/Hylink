#!/bin/sh
# SPDX-License-Identifier: MIT
# Scenario: the temperature travels through hylinkd, and the receiver knows when not to trust it.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "${HYLINK_LAB:-}" = 1 ] || exec "$HERE/../netns/lab.sh" "sh $HERE/sensor.sh"
. "$HERE/common.sh"

# run COUNT [talker options]
run() {
    count="$1"; shift
    ip netns exec nsB "$BUILD/src/tools/hylink-listener" >"$TMP/listener.log" & listener=$!
    sleep 0.3
    ip netns exec nsA "$BUILD/src/tools/hylink-talker" --dst 127.0.0.1 --port 6000 --count "$count" "$@" \
        >"$TMP/talker.log" 2>&1 & talker=$!
}
field() { sed -n "s/.*, sensor $1 \(-\{0,1\}[0-9]*\).*/\1/p" "$TMP/listener.log"; }

start_hylink
echo 21500 >"$TMP/t"
run 2000 --sensor "$TMP/t"; sleep 1; echo -4250 >"$TMP/t.new"; mv "$TMP/t.new" "$TMP/t"; stop_traffic
check "received" "$(received)" 2000
check "new temperature arrived" "$(field mC)" -4250
check "flagged frames (first ms only)" "$(field invalid)" "[0-9]"

run 4000 --sensor "$TMP/t"; sleep 0.5; mv "$TMP/t" "$TMP/gone"; sleep 2; mv "$TMP/gone" "$TMP/t"; stop_traffic
check "received" "$(received)" 4000
# 2 s gone: last good read 0-250 ms before, flag 1 s after that, recovery 0-250 ms late = 1000-1500 (+-50)
check "sensor gone 2 s: flagged after 1 s" "$(field invalid)" "9[5-9][0-9]|1[0-4][0-9][0-9]|15[0-4][0-9]"
check "one warning, one recovery" "$(grep -c 'sensor .*cannot read' "$TMP/talker.log") $(grep -c 'works again' "$TMP/talker.log")" "1 1"

run 500; stop_traffic
check "no --sensor: every frame flagged" "$(field invalid)" 500

for options in "" "--sensor $TMP/t" "" "--sensor $TMP/t"; do
    # shellcheck disable=SC2086
    run 5000 $options; stop_traffic
    echo "      ${options:-no sensor}: $(sed 's/.*\(max lateness.*\)/\1/' "$TMP/talker.log" | tail -1)"
done
stop_hylink
finish
