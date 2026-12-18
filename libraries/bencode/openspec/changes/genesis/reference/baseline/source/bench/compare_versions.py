# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Alternate two WebCPP builds and retain per-run medians and heap evidence."""

import argparse
import csv
import hashlib
from pathlib import Path
from statistics import median
import subprocess


def output(path):
    return csv.reader(subprocess.check_output([path], text=True).splitlines())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("before", "after", "destination"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--rounds", type=int, default=10, help="even number of paired passes")
    args = parser.parse_args()
    if args.rounds < 2 or args.rounds % 2:
        parser.error("--rounds must be positive and even to balance run order")
    args.destination.mkdir(parents=True, exist_ok=True)
    programs = [path.resolve() / "webcpp" for path in (args.before, args.after)]
    timings = {}
    memory = {}
    runs = args.rounds
    with (args.destination / "versions.txt").open("w") as f:
        for label, program in zip(("before", "after"), programs):
            for binary in (program, program.with_name("webcpp-heap")):
                print(label, binary.name, "SHA256", hashlib.sha256(binary.read_bytes()).hexdigest(),
                      file=f)
    for i in range(runs):
        seen = []
        for version in (i % 2, 1 - i % 2):
            program = programs[version]
            keys = set()
            for row, heap in zip(
                    output(program), output(program.with_name("webcpp-heap")), strict=True):
                key = tuple(row[:4])
                if len(row) != 8 or len(heap) != 4 or row[:2] != heap[:2] or key in keys:
                    raise ValueError("Unexpected benchmark data")
                keys.add(key)
                timings.setdefault(key, ([], []))[version].append(float(row[4]))
                if memory.setdefault((key, version), heap[2:]) != heap[2:]:
                    raise ValueError(f"Heap evidence changed for {key}")
            seen.append(keys)
        if not timings or any(keys != timings.keys() for keys in seen):
            raise ValueError("The two builds must use identical fixtures, batches and operations")
    with (args.destination / "optimization.csv").open("w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["case", "operation", "bytes", "batch", "before_ns", "after_ns",
                         "before_calls", "before_peak_B", "after_calls", "after_peak_B",
                         *(f"{v}_{i + 1}_ns" for v in ("before", "after") for i in range(runs))])
        for key, (before, after) in timings.items():
            writer.writerow([*key, *[round(median(series), 6) for series in (before, after)],
                             *memory[key, 0], *memory[key, 1], *before, *after])


if __name__ == "__main__":
    main()
