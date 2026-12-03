# SPDX-License-Identifier: MIT
# Helpers for the checks that run INSIDE the QEMU image. Sourced.
# 200 frames/s: QEMU emulates the CPU, so its timing says nothing about real boards.
failures=0
check() {
    if printf '%s\n' "$2" | grep -Eqx -e "$3"; then echo "PASS  $1: $2"
    else echo "FAIL  $1: got '$2', expected '$3'"; failures=$((failures + 1)); fi
}
mac() { ip -n "$1" -o link show "$2" | sed 's/.*link\/ether \([0-9a-f:]*\).*/\1/'; }
pid() { systemctl show -p MainPID --value "hylinkd@$1"; }

# configure WIFI_INTERFACE ALWAYS_REDUNDANT: one namespace and one config per role (only for this lab)
configure() {
    mkdir -p /etc/hylink
    for side in "sender nsA nsB" "receiver nsB nsA"; do
        set -- "$1" "$2" $side
        { printf '[wired]\ninterface = eth0.100\npeer_mac = %s\n' "$(mac "$5" eth0.100)"
          printf '[wifi]\ninterface = %s\npeer_mac = %s\n' "$1" "$(mac "$5" "$1")"
          printf '[controller]\nhold_ms = 500\nalways_redundant = %s\n' "$2"; } >"/etc/hylink/$3.conf"
        mkdir -p "/run/systemd/system/hylinkd@$3.service.d"
        printf '[Service]\nNetworkNamespacePath=/run/netns/%s\nExecStart=\nExecStart=%s --role %%i --config /etc/hylink/%s.conf\n' \
            "$4" "${HYLINKD:-/usr/bin/hylinkd}" "$3" >"/run/systemd/system/hylinkd@$3.service.d/lab.conf"
        set -- "$1" "$2"
    done
    systemctl daemon-reload
    touch /etc/hylink/hylinkd.conf
}

# traffic COUNT
traffic() {
    ip netns exec nsB hylink-listener >/tmp/listener.log & listener=$!
    sleep 1
    ip netns exec nsA hylink-talker --dst 127.0.0.1 --port 6000 --period-us 5000 --count "$1" >/tmp/talker.log & talker=$!
}
end_traffic() { wait "$talker"; sleep 1; kill -INT "$listener"; wait "$listener" || true; }
received() { sed -n 's/^received \([0-9]*\),.*/\1/p' /tmp/listener.log; }
finish() {
    systemctl stop hylinkd@sender hylinkd@receiver
    [ "$failures" -eq 0 ] || journalctl -u 'hylinkd@*' -o cat | tail -n 40
    exit "$failures"
}
