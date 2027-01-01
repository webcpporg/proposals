# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Verify order and sample completeness, report native medians and nearest-rank p95."""

import argparse
import csv
from pathlib import Path
from shutil import copyfile
from statistics import median

from frontier_build import ALL
from frontier_measure import COMPILERS, ROUNDS, expected, oracle, rotate


def summarize(work, evidence, large):
    with (work / "samples.csv").open() as handle:
        samples = list(csv.DictReader(handle))
    groups = {}
    for row in samples:
        key = (row["compiler"], row["model"], row["operation"], int(row["n"]))
        groups.setdefault(key, []).append(row)
    with (evidence / "frontier-summary.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "operation", "n", "repeat", "samples",
                         "median_ns", "p95_ns", "median_cpu_ns", "ns_per_leaf",
                         "leaves_per_s", "input_mib_per_s", "expected_sha256"])
        for op, n, repeat in ROUNDS:
            pairs = expected(op, n, repeat)[3]
            count = large if n == 1000000 else 21
            for compiler in COMPILERS:
                for model in ALL:
                    rows = groups.pop((compiler, model, op, n))
                    if len(rows) != count:
                        raise ValueError((compiler, model, op, n))
                    for step, row in enumerate(rows):
                        position = rotate(ALL, step).index(model)
                        if (int(row["repeat"]), int(row["round"]), int(row["order"])) != (
                                repeat, step, position):
                            raise ValueError(row)
                    wall = sorted(int(r["wall_ns"]) / repeat for r in rows)
                    cpu = sorted(int(r["cpu_ns"]) / repeat for r in rows)
                    if min(wall) <= 0 or min(cpu) <= 0:
                        raise ValueError((compiler, model, op, n))
                    ns = median(wall)
                    rate = n * 1e9 / ns
                    p95 = wall[(95*count-1)//100]
                    stats = ["", "", ""]
                    if op in ("leaf", "pair", "fill", "reduce"):
                        stats = [round(ns/n, 4), round(rate, 1), round(rate*32/2**20, 3)]
                    writer.writerow([compiler, model, op, n, repeat, count, round(ns, 4),
                                     round(p95, 4), round(median(cpu), 4), *stats, 2*pairs])
    if groups:
        raise ValueError(list(groups))
    for name in ("layout.csv", "samples.csv"):
        copyfile(work / name, evidence / ("frontier-" + name))
    print(len(samples), "verified timed samples")


def collect(work, evidence):
    with (evidence / "frontier-clients.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "compile_cpu_ns", "object_bytes", "exe_bytes",
                         "stripped_bytes", "exe_text_bytes", "exe_text_sha256", "dso_text_bytes",
                         "dso_text_sha256"])
        for compiler in COMPILERS:
            bodies = set()
            for model in ALL:
                path = work / f"{compiler}-{model}.size"
                data = next(csv.reader([path.read_text().strip()]))
                writer.writerow(data)
                if model in ("alias", "options", "canonical"):
                    bodies.add(tuple(data[6:]))
            if len(bodies) != 1:
                raise ValueError(compiler + " aliases emitted different code")
    with (evidence / "frontier-headers.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "header", "repeat", "compile_link_cpu_ns",
                         "exe_bytes", "exe_text_bytes", "exe_text_sha256"])
        for compiler in COMPILERS:
            with (work / (compiler + "-includes.csv")).open() as src:
                rows = list(csv.reader(src))
                sizes = {r[1] for r in rows}
                if not sizes or len(rows) != 3*len(sizes):
                    raise ValueError(compiler)
                writer.writerows(rows)


def audit(work, evidence):
    with (evidence / "frontier-audit.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "leaves", "pairs", "observed_hashes",
                         "observed_updates", "wipes", "failed_wipes", "allocations", "root"])
        for compiler in COMPILERS:
            for model in ALL:
                path = work / f"{compiler}-{model}.checks"
                with path.open() as stream:
                    rows = list(csv.reader(stream))
                if [int(row[0]) for row in rows] != [1, 2, 5, 65537, 1000000]:
                    raise ValueError(path)
                for row in rows:
                    root, _, _, pairs = oracle(int(row[0]))
                    wipes = pairs * (4 if model in ("bear", "bear_direct") else 6)
                    if (root.hex() != row[-1] or int(row[1]) != pairs
                            or [int(v) for v in row[4:7]] != [wipes, 0, 0]):
                        raise ValueError(row)
                    if model in ("bear", "bear_direct", "observed"):
                        if [int(v) for v in row[2:4]] != [2*pairs, 3*pairs]:
                            raise ValueError(row)
                    else:
                        row[2:4] = ["", ""]
                    writer.writerow([compiler, model, *row])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--large", type=int, default=7)
    args = parser.parse_args()
    summarize(args.work, args.evidence, args.large)
    collect(args.work, args.evidence)
    audit(args.work, args.evidence)
