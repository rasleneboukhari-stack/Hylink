# SPDX-License-Identifier: MIT
# Reads one recorded run (record.sh). Times are seconds since the first frame was sent.
import csv, datetime, os, re


class Run:
    def __init__(self, folder, name):
        path = lambda what: os.path.join(folder, f"readme-{name}-{what}.csv")
        frames = list(csv.DictReader(open(path("frames"))))
        self.t0 = int(frames[0]["tx_ns"]) / 1e9
        self.seqs = {int(f["seq"]) for f in frames}
        self.received = len(frames)
        self.arrivals = [int(f["rx_ns"]) / 1e9 - self.t0 for f in frames]
        self.total = max(self.seqs) + 1
        self.lost = [s for s in range(self.total) if s not in self.seqs]
        self.sent = {"eth0.100": [], "wlan0.100": []}
        for line in open(path("sent")):
            t, link = line.split()
            self.sent[link].append(float(t) - self.t0)
        self.down, self.up = (float(l.split()[1]) - self.t0 for l in open(path("events")))
        self.log = []  # (time, text)
        for line in open(path("sender")):
            stamp, text = re.match(r"(\S+ \S+) (.*)", line).groups()
            t = datetime.datetime.strptime(stamp, "%Y-%m-%d %H:%M:%S.%f").timestamp() - self.t0
            self.log.append((t, text))
        self.modes = [(-9.0, "NO_LINK")]
        for t, text in self.log:
            m = re.match(r"INFO\s+mode \w+ -> (\w+)", text)
            if m:
                self.modes.append((t, m.group(1)))

    def rate(self, link, start, end):
        """Frames per second sent on this link between two times."""
        return sum(start <= t < end for t in self.sent[link]) / (end - start)
