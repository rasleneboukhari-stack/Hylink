# SPDX-License-Identifier: MIT
# Shared helpers for the fault scenarios. Sourced by each scenario, which runs inside the lab
# (experiments/netns/lab.sh). Sender = nsA, receiver = nsB. One log, one time format:
#   hylinkd:      YYYY-MM-DD 12:00:01.234 INFO  eth0.100 HEALTHY -> FAILED (...)
#   fault lines:  YYYY-MM-DD 12:00:01.224 >> eth0 down
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${HYLINK_BUILD:-$ROOT/build}"
TMP="$(mktemp -d)"
LOG="$TMP/sender.log"
failures=0

mac() { ip netns exec "$1" ip -o link show "$2" | sed 's/.*link\/ether \([0-9a-f:]*\).*/\1/'; }

# config PEER_NAMESPACE ALWAYS_REDUNDANT
config() {
    printf '[wired]\ninterface = eth0.100\npeer_mac = %s\n' "$(mac "$1" eth0.100)"
    printf '[wifi]\ninterface = wlan0.100\npeer_mac = %s\n' "$(mac "$1" wlan0.100)"
    printf '[controller]\nhold_ms = 500\nalways_redundant = %s\n' "$2"
}

# start_hylink [always_redundant]: both daemons, then wait until the mode is stable
start_hylink() {
    config nsB "${1:-false}" >"$TMP/a.conf"
    config nsA "${1:-false}" >"$TMP/b.conf"
    : >"$LOG"
    ip netns exec nsB "$BUILD/src/hylinkd/hylinkd" --role receiver --config "$TMP/b.conf" 2>"$TMP/receiver.log" &
    receiver=$!
    ip netns exec nsA "$BUILD/src/hylinkd/hylinkd" --role sender --config "$TMP/a.conf" 2>>"$LOG" &
    sender=$!
    sleep 2
}

stop_hylink() {
    kill -INT "$sender" "$receiver" 2>/dev/null || true
    wait "$sender" "$receiver" 2>/dev/null || true
}

# start_traffic COUNT: talker -> hylinkd -> hylinkd -> listener, 1 frame per ms
start_traffic() {
    ip netns exec nsB "$BUILD/src/tools/hylink-listener" >"$TMP/listener.log" &
    listener=$!
    sleep 0.3
    ip netns exec nsA "$BUILD/src/tools/hylink-talker" --dst 127.0.0.1 --port 6000 --count "$1" >"$TMP/talker.log" &
    talker=$!
}

stop_traffic() {
    wait "$talker" || true
    sleep 0.5
    kill -INT "$listener"
    wait "$listener" || true
}

# Runs one fault command and writes it into the log first.
fault() {
    text="$1"; shift
    echo "$(date '+%F %T.%3N') >> $text" >>"$LOG"
    "$@"
}

# Numbers from the summaries
received() { sed -n 's/^received \([0-9]*\),.*/\1/p' "$TMP/listener.log"; }
lost() { sed -n 's/.* lost \([0-9]*\),.*/\1/p' "$TMP/listener.log"; }
counter() { sed -n "s/.*stopped:.* $1=\([0-9]*\).*/\1/p" "$TMP/receiver.log"; }

# New states of a link ("eth0.100") or of "mode", in order, between two fault lines
# ("" = start / end of the log).
states() {
    awk -v link="$1" -v from="${2:-}" -v to="${3:-}" '
        BEGIN { on = (from == "") }
        from != "" && index($0, ">> " from) { on = 1; next }
        to != "" && index($0, ">> " to) { on = 0 }
        on && $4 == link && $6 == "->" { printf "%s ", $7 }' "$LOG" | sed 's/ $//'
}

# Milliseconds from a fault line to the link's first move to <state> after it.
reaction_ms() {
    awk -v marker="$1" -v link="$2" -v state="$3" '
        function ms(t,  a) { split(t, a, /[:.]/); return ((a[1] * 60 + a[2]) * 60 + a[3]) * 1000 + a[4] }
        index($0, ">> " marker) { t0 = ms($2) }
        t0 != "" && $4 == link && $6 == "->" && $7 == state { print ms($2) - t0; exit }' "$LOG"
}

# check "what" "actual" "extended regex the actual value must match"
check() {
    if printf '%s\n' "$2" | grep -Eqx -e "$3"; then
        echo "PASS  $1: $2"
    else
        echo "FAIL  $1: got '$2', expected '$3'"
        failures=$((failures + 1))
        tail -n 20 "$TMP"/*.log
    fi
}

finish() {
    rm -rf "$TMP"
    exit "$failures"
}
