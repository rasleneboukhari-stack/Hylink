# SPDX-License-Identifier: MIT
# Draws docs/images/failover.svg from two recorded runs. Standard library only.
#   python3 experiments/plot/plot.py [FOLDER]
import os, sys
from common import Run

here = os.path.dirname(os.path.abspath(__file__))
folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "../results")
W, LEFT, RIGHT, END, STEP = 880, 92, 24, 7.0, 0.1
x = lambda t: LEFT + (W - LEFT - RIGHT) * t / END
out = []


def text(px, py, s, cls="s", anchor="start"):
    out.append(f'<text x="{px:.1f}" y="{py:.1f}" class="{cls}" text-anchor="{anchor}">{s}</text>')


def lane(run, link, label, css, top, height=58):
    y = lambda v: top + height - height * v / 1000
    for v in (0, 1000):
        out.append(f'<line x1="{LEFT}" x2="{W-RIGHT}" y1="{y(v):.1f}" y2="{y(v):.1f}" class="{"axis" if v == 0 else "grid"}"/>')
        text(LEFT - 8, y(v) + 4, f"{v:,}", "m", "end")
    n = round(END / STEP)
    rates = [min(run.rate(link, i * STEP, (i + 1) * STEP), 1000) for i in range(n)]
    pts = " ".join(f"{x(i*STEP):.1f},{y(r):.1f} {x((i+1)*STEP):.1f},{y(r):.1f}" for i, r in enumerate(rates))
    out.append(f'<polygon points="{x(0)},{y(0):.1f} {pts} {x(END)},{y(0):.1f}" class="{css} wash"/>')
    out.append(f'<polyline points="{pts}" class="{css} line"/>')
    out.append(f'<rect x="4" y="{top+height/2-12}" width="10" height="10" rx="2" class="{css} key"/>')
    text(18, top + height / 2 - 3, label, "s")


def panel(run, title, top):
    text(4, top, title, "h")
    n = len(run.lost)
    text(W - RIGHT, top, f"{run.received:,} of {run.total:,} frames received, {n} lost", "h", "end")
    y = top + 34
    out.append(f'<rect x="{x(run.down):.1f}" y="{y-14}" width="{x(run.up)-x(run.down):.1f}" height="196" class="fault"/>')
    text((x(run.down) + x(run.up)) / 2, y - 1, "Ethernet unplugged", "s", "middle")
    lane(run, "eth0.100", "Ethernet", "eth", y + 14)
    lane(run, "wlan0.100", "Wi-Fi", "wifi", y + 88)
    my = y + 164
    text(4, my + 14, "Mode", "s")
    spans = [(max(t, 0), min(run.modes[i + 1][0] if i + 1 < len(run.modes) else END, END), m)
             for i, (t, m) in enumerate(run.modes)]
    for a, b, m in spans:
        if b <= a:
            continue
        out.append(f'<rect x="{x(a)+1:.1f}" y="{my}" width="{x(b)-x(a)-2:.1f}" height="20" rx="4" class="mode"/>')
        if x(b) - x(a) > 8 * len(m):
            text((x(a) + x(b)) / 2, my + 14, m, "t", "middle")
    return my + 20


text(4, 22, "Frames sent on each link, per second", "title")
text(4, 42, "1,000 frames per second from the talker; the Ethernet cable is pulled at the far end for 2 s", "s")
b = panel(Run(folder, "default"), "Default mode", 82)
b = panel(Run(folder, "redundant"), "always_redundant", b + 52)
for t in range(0, 8):
    text(x(t), b + 22, f"{t} s" if t else "0", "m", "middle")
H = b + 34
css = """
text{font:13px system-ui,-apple-system,'Segoe UI',sans-serif}.title{font-size:17px;font-weight:600}.h{font-size:14px;font-weight:600}
.t{font-size:11px}.m{font-size:12px}.wash{fill-opacity:.12}.line{fill:none!important;stroke-width:2;stroke-linejoin:round}
.bg{fill:#fcfcfb}.title,.h{fill:#0b0b0b}.s,.t{fill:#52514e}.m{fill:#6f6d68}.grid{stroke:#e1e0d9}.axis{stroke:#c3c2b7}
.eth{fill:#2a78d6;stroke:#2a78d6}.wifi{fill:#eb6834;stroke:#eb6834}.wash,.key{stroke:none}.fault{fill:#f0efec}.mode{fill:#e1e0d9}
@media (prefers-color-scheme:dark){.bg{fill:#1a1a19}.title,.h{fill:#f0efec}.s,.t{fill:#c3c2b7}.m{fill:#a3a19a}.grid{stroke:#2c2c2a}
.axis{stroke:#4a4a47}.eth{fill:#3987e5;stroke:#3987e5}.wifi{fill:#d95926;stroke:#d95926}.wash,.key{stroke:none}.fault{fill:#2c2c2a}.mode{fill:#4a4a47}}
"""
target = os.path.join(here, "../../docs/images/failover.svg")
os.makedirs(os.path.dirname(target), exist_ok=True)
with open(target, "w") as f:
    f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H:.0f}" role="img" aria-label="Frames per second on each link while Ethernet is unplugged">'
            f"<style>{css}</style><rect width=\"{W}\" height=\"{H:.0f}\" rx=\"8\" class=\"bg\"/>{''.join(out)}</svg>\n")
