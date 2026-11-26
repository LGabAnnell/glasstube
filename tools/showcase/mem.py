# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""The memory an app really uses, helpers included: the PSS of a process and everything it started.

    mem.py PID SECONDS [EVERY]   ->  one line: median and peak in MB, and how many processes

PSS shares each page between the processes that map it, so libraries shared with the rest of the system
are not counted in full, and a browser's many processes are not counted twice.
"""
import os, statistics, sys, time

root, secs = int(sys.argv[1]), float(sys.argv[2])
every = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0


def tree(pid):
    kids = {}
    for p in os.listdir('/proc'):
        if not p.isdigit():
            continue
        try:
            with open(f'/proc/{p}/stat') as f:
                ppid = int(f.read().rsplit(')', 1)[1].split()[1])
        except OSError:
            continue
        kids.setdefault(ppid, []).append(int(p))
    out, todo = [], [pid]
    while todo:
        q = todo.pop()
        out.append(q)
        todo.extend(kids.get(q, []))
    return out


def pss_kb(pid):
    try:
        with open(f'/proc/{pid}/smaps_rollup') as f:
            for line in f:
                if line.startswith('Pss:'):
                    return int(line.split()[1])
    except OSError:
        pass
    return 0


samples, counts, end = [], [], time.monotonic() + secs
while time.monotonic() < end:
    ps = tree(root)
    samples.append(sum(pss_kb(p) for p in ps) / 1024)
    counts.append(len(ps))
    time.sleep(every)
print(f"median {statistics.median(samples):.0f} MB  peak {max(samples):.0f} MB  processes {max(counts)}  samples {len(samples)}")
