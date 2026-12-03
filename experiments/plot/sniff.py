# SPDX-License-Identifier: MIT
# Prints "time interface" for every HyLink data frame that leaves on the given interfaces (until SIGINT).
import select, signal, socket, sys, time

ETH_P_ALL, OUTGOING = 3, 4
running = True


def stop(*_):
    global running
    running = False


signal.signal(signal.SIGINT, stop)
sockets = {}
for name in sys.argv[1:]:
    s = socket.socket(socket.AF_PACKET, socket.SOCK_DGRAM, socket.htons(ETH_P_ALL))
    s.bind((name, ETH_P_ALL))
    sockets[s] = name
while running:
    for s in select.select(list(sockets), [], [], 0.2)[0]:
        try:
            data, (_, proto, kind, _, _) = s.recvfrom(2048)
        except OSError:  # link went down
            continue
        # HyLink frame (0x88B5, magic) that is not a probe or an answer (flags in byte 5)
        if kind == OUTGOING and proto == 0x88B5 and data[:4] == b"HYLK" and not data[5] & 0x03:
            print(f"{time.time():.6f} {sockets[s]}")
