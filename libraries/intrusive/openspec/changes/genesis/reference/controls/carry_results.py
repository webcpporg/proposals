# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Rotate process order, check call counts and summarize matched native clients."""
import argparse
import csv
from pathlib import Path
from statistics import median
import subprocess
import sys

LAYOUTS = ("before", "separated", "selected", "reversed")
COMPILERS = ("gcc", "clang")


def measure(folder):
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["compiler", "layout", "round", "order", "sample", "elapsed_ns",
                     "cpu_ns", "hash_calls", "new_calls", "state_bytes"])
    # The four blocks put each layout once in each of the four order positions.
    for block in range(len(LAYOUTS)):
        for compiler in COMPILERS if block % 2 == 0 else reversed(COMPILERS):
            for order, model in enumerate(LAYOUTS[block:] + LAYOUTS[:block]):
                path = folder / f"{compiler}-{model}"
                done = subprocess.run([path], check=True, stdout=subprocess.PIPE, text=True)
                samples = list(csv.reader(done.stdout.splitlines()))
                if len(samples) != 22:
                    raise ValueError(path)
                for data in samples[1:]:
                    writer.writerow([compiler, model, block, order, *data])


def summarize(path):
    with path.open() as stream:
        samples = list(csv.DictReader(stream))
    if len(samples) != len(COMPILERS) * len(LAYOUTS) ** 2 * 21:
        raise ValueError("Unexpected sample count")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["compiler", "layout", "count", "median_ns", "p95_ns", "median_cpu_ns",
                     "hash_calls", "new_calls", "state_bytes"])
    for compiler in COMPILERS:
        for index, model in enumerate(LAYOUTS):
            rows = [r for r in samples if r["compiler"] == compiler and r["layout"] == model]
            if [(int(r["round"]), int(r["order"]), int(r["sample"])) for r in rows] != [
                    (i, (index-i) % 4, j) for i in range(4) for j in range(21)]:
                raise ValueError((compiler, model))
            for row in rows:
                if (row["new_calls"] != "0" or row["hash_calls"] != "65552"
                        or int(row["state_bytes"]) <= 0 or int(row["cpu_ns"]) <= 0
                        or int(row["elapsed_ns"]) <= 0):
                    raise ValueError(row)
            sizes = {r["state_bytes"] for r in rows}
            if len(sizes) != 1:
                raise ValueError(sizes)
            times = sorted(int(r["elapsed_ns"]) for r in rows)
            cpu = [int(r["cpu_ns"]) for r in rows]
            writer.writerow([compiler, model, len(rows), median(times),
                             times[(95 * len(rows) - 1) // 100], median(cpu),
                             rows[0]["hash_calls"], rows[0]["new_calls"], sizes.pop()])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--measure", action="store_true")
    args = parser.parse_args()
    (measure if args.measure else summarize)(args.input.resolve())
