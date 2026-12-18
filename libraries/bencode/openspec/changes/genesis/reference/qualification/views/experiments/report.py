# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Join independent CPU, instruction and allocation observations by task."""

import csv
import os
from collections import defaultdict
from pathlib import Path
from statistics import median

root = Path(os.environ["D"]) / "data"
builds = ["gcc-o2", "gcc-o3", "clang-o2", "clang-o3"]


def read(file):
    with file.open() as fp:
        yield from csv.DictReader(fp)


def key(r):
    return r["input"], r["phase"], r["op"]


def pct(a, b):
    return round(100 * (b / a - 1), 4)


pairs = [
    ("base", "automatic"),
    ("base", "hint"),
    ("natural", "automatic"),
    ("automatic", "hint"),
    ("lt_matched", "automatic"),
    ("lt_matched", "hint"),
    ("lt_soft", "automatic"),
    ("lt_strict", "automatic"),
]
with (root / "summary.csv").open("w") as f, (root / "paired.csv").open("w") as g:
    summary = csv.writer(f, lineterminator="\n")
    paired = csv.writer(g, lineterminator="\n")
    summary.writerow(
        "build input phase op bytes tokens containers median_us p95_us ir peak_bytes retained_bytes allocations handle_bytes ir_min ir_max".split()
    )
    paired.writerow(
        "build input phase from to time_medians_pct paired_median_pct q25_pct q75_pct wins blocks ir_change_pct peak_delta retained_delta".split()
    )
    for build in builds:
        folder = root / build
        mem = {key(r): r for r in read(folder / "memory.csv")}
        inst = {key(r): r for r in read(folder / "instructions.csv")}
        assert len(inst) == 210 and mem.keys() == inst.keys()
        batches = defaultdict(dict)
        for seed in [193, 311, 572, 919, 2301]:
            for row in read(folder / f"{seed}.csv"):
                k = key(row)
                index = seed, int(row["block"])
                assert index not in batches[k] and 0 <= index[1] < 31
                batches[k][index] = int(row["ns"]) / int(row["loops"]) / 1000
        assert mem.keys() == batches.keys()
        for k, r in mem.items():
            runs = sorted(batches[k].values())
            assert len(runs) == 155 and runs[0] > 0
            row = inst[k]
            summary.writerow(
                [
                    build,
                    *k,
                    r["bytes"],
                    r["tokens"],
                    r["containers"],
                    round(median(runs), 5),
                    round(runs[147], 5),
                    row["ir"],
                    r["peak_bytes"],
                    r["retained_bytes"],
                    r["allocations"],
                    r["handle_bytes"],
                    row["min_ir"],
                    row["max_ir"],
                ]
            )
        for name, phase in sorted({(k[0], k[1]) for k in mem}):
            for src, dst in pairs:
                a = name, phase, src
                b = name, phase, dst
                x, y = batches[a], batches[b]
                change = sorted(pct(x[i], y[i]) for i in x)
                paired.writerow(
                    [
                        build,
                        name,
                        phase,
                        src,
                        dst,
                        pct(median(x.values()), median(y.values())),
                        median(change),
                        change[38],
                        change[116],
                        sum(y[i] < x[i] for i in x),
                        len(x),
                        pct(float(inst[a]["ir"]), float(inst[b]["ir"])),
                        int(mem[b]["peak_bytes"]) - int(mem[a]["peak_bytes"]),
                        int(mem[b]["retained_bytes"]) - int(mem[a]["retained_bytes"]),
                    ]
                )
