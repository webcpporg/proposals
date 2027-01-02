# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Validate DIC-002 split, fragmentation and reuse samples on the LP64 control host."""
from pathlib import Path
import csv
import math
import statistics
import sys

ORDERS = ("linear", "ordered", "hash", "direct")
REPEATS = 31
OPERATIONS = {"insert": 1, "split": 1, "erase": 33, "reuse": 33, "find": 65}


def check(path):
    found = set()
    with path.open() as data:
        for row in csv.DictReader(data):
            method, prefix, op = row["method"], int(row["prefix_bytes"]), row["operation"]
            key = method, prefix, op
            if key in found:
                raise ValueError(f"duplicate {key}")
            found.add(key)
            n = prefix + 66
            if int(row["split_nodes"]) != n or int(row["fragmented_nodes"]) != n - 33:
                raise ValueError(f"invalid structural count {key}")
            links = n * 256 if method == "direct" else n - 1
            stride = 128 if method in ("hash", "direct") else 64
            expected = 56 * n + 4 * links + 24 * (stride * n + 64)
            if int(row["arena_bytes"]) != expected:
                raise ValueError(f"invalid storage size {key}")
            samples = sorted(map(int, row["batch_ns"].split()))
            if len(samples) != REPEATS or min(samples) <= 0:
                raise ValueError(f"invalid samples {key}")
            count = OPERATIONS[op]
            mid = statistics.median(samples) / count
            p95 = samples[math.ceil(.95 * REPEATS) - 1] / count
            if (int(row["operations"]) != count or f"{mid:.3f}" != row["median_ns_each"]
                    or f"{p95:.3f}" != row["p95_ns_each"]):
                raise ValueError(f"invalid summary {key}")
    expected = {(order, p, op) for order in ORDERS for p in (0, 64) for op in OPERATIONS}
    if found != expected:
        raise ValueError(f"missing or extra rows {found ^ expected}")
    print(path.name, len(found), "verified split and reuse rows")


if __name__ == "__main__":
    paths = [Path(arg) for arg in sys.argv[1:]]
    if not paths:
        base = Path(__file__).resolve().parents[1] / "evidence"
        paths = [base / f"dictionary-split-{name}.csv" for name in ("gcc", "clang")]
    for path in paths:
        check(path)
