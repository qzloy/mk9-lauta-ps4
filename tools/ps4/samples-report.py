#!/usr/bin/env python3
"""Sum SMW's sampler output (samples.log) per function: which code each guest thread spends its time in.

    tools/ps4/samples-report.py samples.log mk9.oelf [--from SECONDS] [--top N]

The addresses are offsets from .text (the oelf links .text at 0, so they are symbol values); "sys" samples are
system-library code, attributed to their eboot caller when the sampler found one.
"""
import argparse, bisect, collections, re, subprocess, sys

ap = argparse.ArgumentParser()
ap.add_argument("samples")
ap.add_argument("oelf")
ap.add_argument("--from", dest="start", type=float, default=0.0, help="skip windows before this second")
ap.add_argument("--top", type=int, default=12)
a = ap.parse_args()

nm = subprocess.run(["llvm-nm", "-n", "-C", "--defined-only", a.oelf], capture_output=True, text=True).stdout
addrs, names = [], []
for line in nm.splitlines():
    parts = line.split(" ", 2)
    if len(parts) == 3 and parts[1] in "tTwW":
        addrs.append(int(parts[0], 16)); names.append(parts[2])

def sym(x):
    i = bisect.bisect_right(addrs, x) - 1
    return names[i] if i >= 0 else "?"

threads = collections.defaultdict(lambda: [0, collections.Counter()])
total = collections.Counter()
head = re.compile(r"== (\d+) s, (.*): (\d+) samples")
cur = None
for line in open(a.samples, errors="replace"):
    m = head.match(line)
    if m:
        t = float(m.group(1))
        name = re.sub(r"^T\d+ ", "", m.group(2))
        cur = threads[name] if t >= a.start else None
        window = int(m.group(3))
        if cur is not None:
            cur[0] += window
        continue
    if cur is None:
        continue
    m = re.match(r"\s+([\d.]+)% (elf|sys|jit) 0x([0-9a-f]+)", line)
    if not m:
        continue
    # the percentage is of that window's samples: turned back into a sample count
    share = float(m.group(1)) * window / 100.0
    kind, x = m.group(2), int(m.group(3), 16)
    key = sym(x) if kind == "elf" else f"[{kind} 0x{x:x}]"
    cur[1][key] += share
    total[key] += share

busy = sorted(threads.items(), key=lambda kv: -kv[1][0])
for name, (n, c) in busy:
    if n == 0:
        continue
    print(f"== {name}: {n} samples")
    for k, v in c.most_common(a.top):
        print(f"  {100 * v / n:5.1f}%  {k}")
grand = sum(n for n, _ in threads.values()) or 1
print(f"== all threads ({grand} samples; sleeping threads count as sys)")
for k, v in total.most_common(a.top * 3):
    print(f"  {100 * v / grand:5.1f}%  {k}")
