#!/bin/sh
# SPDX-License-Identifier: MIT
# Debug hylinkd on the running machine from this terminal. Run deploy.sh first.
#   scripts/debug.sh start [HYLINKD OPTIONS]      start it under gdb, stopped before main
#   scripts/debug.sh attach sender|receiver       attach to the running service; quitting lets it continue
# More gdb options: HYLINK_GDB="-x my-commands.gdb" scripts/debug.sh ...
set -eu
. "$(dirname "$0")/target.sh"
LOCAL="$ROOT/build-arm64/src/hylinkd/hylinkd"
REMOTE="$REMOTE_DIR/hylinkd"

usage() { sed -n '3,6p' "$0" >&2; exit 1; }
case "${1:-}" in
    start)
        shift
        [ "$(sha256sum <"$LOCAL")" = "$(target "sha256sum < $REMOTE")" ] ||
            { echo "The machine has another build: run scripts/deploy.sh first." >&2; exit 1; }
        command="gdbserver --once :2345 $REMOTE $*"
        ;;
    attach)
        case "${2:-}" in sender|receiver) ;; *) usage ;; esac
        pid="$(target "systemctl show -p MainPID --value hylinkd@$2")"
        [ "$pid" != 0 ] || { echo "hylinkd@$2 is not running." >&2; exit 1; }
        # The symbols must come from exactly this program, or gdb shows nonsense.
        [ "$(sha256sum <"$LOCAL")" = "$(target "sha256sum < /proc/$pid/exe")" ] ||
            { echo "hylinkd@$2 does not run the deployed debug build (see docs/setup.md)." >&2; exit 1; }
        command="gdbserver --once --attach :2345 $pid"
        ;;
    *) usage ;;
esac

# gdbserver on the machine. Its messages and hylinkd's log go to a file, shown at the end.
log="$(mktemp)"
target "$command" >"$log" 2>&1 </dev/null &
server=$!
trap 'kill "$server" 2>/dev/null || true; echo "--- output on the machine ---"; cat "$log"; rm -f "$log"' EXIT
i=0
until grep -q "Listening on port" "$log"; do
    i=$((i + 1))
    { [ "$i" -lt 50 ] && kill -0 "$server" 2>/dev/null; } || { echo "gdbserver did not start" >&2; exit 1; }
    sleep 0.2
done

# shellcheck disable=SC2086
gdb-multiarch -q -ex "set sysroot $OUT/staging" -ex "set confirm off" -ex "target remote $HOST:$GDB_PORT" \
    ${HYLINK_GDB:-} "$LOCAL"
