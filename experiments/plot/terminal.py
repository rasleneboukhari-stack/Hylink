# SPDX-License-Identifier: MIT
# Turns captured terminal output into an SVG picture.
#   python3 terminal.py OUT.svg "window title" < output.txt
import html, re, sys

lines = [l.rstrip("\n") for l in sys.stdin]
CW, LH, PAD, TOP = 8.43, 20, 18, 44
width = max(720, int(max(len(l) for l in lines) * CW + 2 * PAD))
height = TOP + LH * len(lines) + 14


def paint(line):
    s = html.escape(line)
    if line.startswith(("$ ", "(gdb) ")):
        p, rest = s.split(" ", 1)
        return f'<tspan class="g">{p}</tspan> <tspan class="b">{rest}</tspan>'
    s = re.sub(r"^PASS", '<tspan class="g">PASS</tspan>', s)
    s = re.sub(r"\b(HEALTHY|WIRED_ONLY)\b", r'<tspan class="g">\1</tspan>', s)
    s = re.sub(r"\b(DEGRADED|REDUNDANCY)\b", r'<tspan class="y">\1</tspan>', s)
    s = re.sub(r"\b(FAILED|FAILOVER|NO_LINK)\b", r'<tspan class="r">\1</tspan>', s)
    return s


body = "".join(f'<text x="{PAD}" y="{TOP+LH*(i+1)-6}" xml:space="preserve">{paint(l)}</text>' for i, l in enumerate(lines))
dots = "".join(f'<circle cx="{20+18*i}" cy="18" r="6" fill="{c}"/>' for i, c in enumerate(("#ff5f57", "#febc2e", "#28c840")))
open(sys.argv[1], "w").write(
    f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}"><style>'
    "text{font:14px ui-monospace,'DejaVu Sans Mono','Liberation Mono',Menlo,Consolas,monospace;fill:#d6d6d2}"
    ".g{fill:#4ec96f}.y{fill:#f2c14e}.r{fill:#ff7b72}.b{fill:#fff;font-weight:600}.c{fill:#8d8d88}</style>"
    f'<rect width="{width}" height="{height}" rx="10" fill="#16181d"/>{dots}'
    f'<text x="{width/2}" y="23" text-anchor="middle" class="c">{html.escape(sys.argv[2])}</text>{body}</svg>\n')
