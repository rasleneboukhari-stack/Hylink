#!/bin/sh
# SPDX-License-Identifier: MIT
# Records two failover runs for the README (default mode and always_redundant): what each link carried, what
# arrived, and hylinkd's log. Then: python3 experiments/plot/plot.py
#   experiments/plot/record.sh [OUTPUT_FOLDER]      default: experiments/results
set -eu
HERE="$(cd "$(dirname "$0")/../scenarios" && pwd)"
RESULTS="${1:-$HERE/../results}"
[ "${HYLINK_LAB:-}" = 1 ] || { mkdir -p "$RESULTS"; exec "$HERE/../netns/lab.sh" "sh $HERE/../plot/record.sh $RESULTS"; }
cd "$HERE"
set -- "$HERE/record.sh"
ROOT="$(cd "$HERE/../.." && pwd)"
. ./common.sh 2>/dev/null
BUILD="${HYLINK_BUILD:-$ROOT/build}"

for mode in false true; do
    name=default; [ "$mode" = true ] && name=redundant
    out="$RESULTS/readme-$name"
    start_hylink "$mode"
    ip netns exec nsA python3 "$ROOT/experiments/plot/sniff.py" eth0.100 wlan0.100 >"$out-sent.csv" & sniffer=$!
    sleep 0.5
    ip netns exec nsB "$BUILD/src/tools/hylink-listener" --csv "$out-frames.csv" >"$TMP/listener.log" & listener=$!
    sleep 0.3
    ip netns exec nsA "$BUILD/src/tools/hylink-talker" --dst 127.0.0.1 --port 6000 --count 7000 >"$TMP/talker.log" & talker=$!
    sleep 1.5
    date '+down %s.%N' >"$out-events.csv"; ip netns exec nsB ip link set eth0 down
    sleep 2
    date '+up %s.%N' >>"$out-events.csv"; ip netns exec nsB ip link set eth0 up
    wait "$talker"; sleep 0.5
    kill -INT "$listener"; wait "$listener" || true
    sleep 0.5
    kill -INT "$sniffer"; wait "$sniffer" || true
    stop_hylink
    cp "$LOG" "$out-sender.csv"; cp "$TMP/receiver.log" "$out-receiver.csv"; cp "$TMP/listener.log" "$out-listener.csv"
    echo "$name: $(cat "$TMP/listener.log")"
done
rm -rf "$TMP"
