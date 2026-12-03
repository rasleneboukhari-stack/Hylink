#!/bin/sh
# SPDX-License-Identifier: MIT
# Checks remote debugging from end to end. Needs a freshly booted QEMU image.
set -eu
. "$(dirname "$0")/target.sh"
TMP="$(mktemp -d)"
failures=0
check() {
    if grep -Eq "$2" "$TMP/out"; then echo "PASS  $1"
    else echo "FAIL  $1 (no '$2')"; failures=$((failures + 1)); tail -n 25 "$TMP/out"; fi
}
"$ROOT/scripts/deploy.sh" >/dev/null

# 1. Breakpoint in main.cpp
cat >"$TMP/main.gdb" <<'GDB'
break main
continue
print argc
next
print role
kill
quit
GDB
HYLINK_GDB="-batch -x $TMP/main.gdb" "$ROOT/scripts/debug.sh" start --role sender >"$TMP/out" 2>&1 </dev/null || true
check "breakpoint in main.cpp" "main\.cpp:[0-9]+"
check "variables are readable" '\$1 = 3'

# The lab inside the machine, with the services running the debug build
"$ROOT/scripts/debug-lab.sh" >/dev/null

# 2. + 3. Attach to the running sender, stop in tick(), look, step, leave it running
cat >"$TMP/tick.gdb" <<'GDB'
break hylink::Sender::tick
continue
print controller_.mode_
next
backtrace
quit
GDB
before="$(target systemctl show -p MainPID --value hylinkd@sender)"
HYLINK_GDB="-batch -x $TMP/tick.gdb" "$ROOT/scripts/debug.sh" attach sender >"$TMP/out" 2>&1 </dev/null || true
check "breakpoint in Sender::tick" "hylink::Sender::tick .*sender\.cpp:[0-9]+"
check "mode is readable" "= hylink::Mode::WiredOnly"
check "backtrace reaches main" "#[0-9]+ .* main .*main\.cpp"
sleep 3
target "echo pid \$(systemctl show -p MainPID --value hylinkd@sender) \$(systemctl is-active hylinkd@sender);
    . /tmp/lab.sh; traffic 200; end_traffic; echo received \$(received)" >"$TMP/out" 2>&1
check "hylinkd keeps running after leaving gdb" "pid $before active"
check "and still forwards every frame" "received 200"

# The safety check: a service that runs another build is refused
target ". /tmp/lab.sh; configure wlan0.100 false; systemctl restart hylinkd@sender"
"$ROOT/scripts/debug.sh" attach sender >"$TMP/out" 2>&1 </dev/null || true
check "refuses a different build" "does not run the deployed debug build"
rm -rf "$TMP"
exit "$failures"
