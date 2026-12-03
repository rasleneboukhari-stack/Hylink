# SPDX-License-Identifier: MIT
# Replays the recorded default-mode run in real time as a GIF (docs/images/failover.gif). Needs Pillow and ffmpeg.
#   python3 experiments/plot/replay.py [FOLDER]
import os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont
from common import Run

here = os.path.dirname(os.path.abspath(__file__))
run = Run(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "../results"), "default")
MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
f13, f15, f20 = (ImageFont.truetype(MONO, n) for n in (13, 15, 20))
bold = ImageFont.truetype(MONO.replace("Mono.ttf", "Mono-Bold.ttf"), 20)
W, H, FPS, INK, DIM = 900, 420, 10, "#d6d6d2", "#8d8d88"
COLOR = {"HEALTHY": "#4ec96f", "WIRED_ONLY": "#4ec96f", "DEGRADED": "#f2c14e", "REDUNDANCY": "#f2c14e",
         "FAILED": "#ff7b72", "FAILOVER": "#ff7b72", "NO_LINK": "#ff7b72"}
log = [(t, s) for t, s in run.log if t >= 0 and "->" in s]


def frame(t):
    img = Image.new("RGB", (W, H), "#16181d")
    d = ImageDraw.Draw(img)
    mode = [m for s, m in run.modes if s <= t][-1]
    d.text((24, 18), "mode", font=f15, fill=DIM)
    d.text((80, 14), mode, font=bold, fill=COLOR[mode])
    d.text((W - 110, 16), f"{t:4.1f} s", font=f20, fill=INK)
    if run.down <= t < run.up:
        d.rounded_rectangle((330, 10, 660, 42), 6, fill="#5a1f1f")
        d.text((347, 18), "Ethernet cable is unplugged", font=f15, fill="#ffd0cc")
    for i, (link, label, color) in enumerate((("eth0.100", "Ethernet", "#3987e5"), ("wlan0.100", "Wi-Fi", "#d95926"))):
        y = 66 + 42 * i
        r = min(run.rate(link, t - 0.1, t), 1000) if t >= 0.1 else 0
        d.text((24, y + 3), label, font=f15, fill=INK)
        d.rounded_rectangle((124, y, 724, y + 24), 4, fill="#25282f")
        if r > 5:
            d.rounded_rectangle((124, y, 124 + 0.6 * r, y + 24), 4, fill=color)
        d.text((738, y + 3), f"{r:5.0f} frames/s", font=f15, fill=INK)
    got = sum(a <= t for a in run.arrivals)
    lost = sum(s / 1000 <= t for s in run.lost)
    d.text((24, 158), f"received {got:5d}   lost {lost}", font=f20, fill=INK)
    d.line((24, 198, W - 24, 198), fill="#34373f")
    d.text((24, 206), "hylinkd log (sender)", font=f13, fill=DIM)
    for i, (s, line) in enumerate([e for e in log if e[0] <= t][-8:]):
        px = 24
        for word in f"{s:6.3f} {line}".split(" "):
            d.text((px, 230 + 21 * i), word, font=f13, fill=COLOR.get(word.strip(",()"), INK))
            px += (len(word) + 1) * 7.83
    d.text((24, H - 20), "Replay of a recorded run in the network lab, in real time", font=f13, fill=DIM)
    return img


with tempfile.TemporaryDirectory() as tmp:
    times = [i / FPS for i in range(int(7 * FPS) + 1)] + [7.0] * 20
    for i, t in enumerate(times):
        frame(t).save(f"{tmp}/{i:04d}.png")
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(FPS), "-i", f"{tmp}/%04d.png", "-vf",
                    "split[a][b];[a]palettegen=max_colors=48[p];[b][p]paletteuse=dither=none",
                    os.path.join(here, "../../docs/images/failover.gif")], check=True)
