# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check physical budgets and exact parent counts independently of C++ storage."""

import argparse
from bisect import bisect_left, insort
from collections import Counter
import csv
from hashlib import sha256
import json
from pathlib import Path


DEPTH = 256
INTERVALS = (4, 8, 16, 32, 64)
LAYOUTS = {
    "aos_native", "aos32", "soa32", "terminal16", "terminal_soa32",
    "patricia16", "patricia_soa32", "terminal16_k16",
    *(f"patricia16_k{k}" for k in INTERVALS),
}
OPERATIONS = {
    "at_present", "at_tail", "at_vacant", "prove_present", "prove_tail",
    "prove_vacant", "verify_absence", "replace", "remove", "reuse", "construct_per_key",
}


def check(ok, what):
    if not ok:
        raise ValueError(what)


def order(key):
    # Reverse every byte in the key, then use integer ordering.
    number = int.from_bytes(bytes.fromhex(key), "little")
    return int(f"{number:0256b}"[::-1], 2)


def path(ordered, query):
    """Return (sibling height, physical endpoint height, singleton)."""
    if not ordered:
        return 0, 0, False
    pos = bisect_left(ordered, query)
    nearest = ordered[max(0, pos - 1):pos + 1]
    # The first unequal bit is the fork. All existing keys with that
    # common prefix must lie in the opposite subtree.
    height = min((key ^ query).bit_length() for key in nearest) - 1
    check(height >= 0, "duplicate query")
    high = query >> (height + 1)
    start = bisect_left(ordered, high << (height + 1))
    end = bisect_left(ordered, (high + 1) << (height + 1))
    endpoint = (ordered[start] ^ ordered[end - 1]).bit_length()
    return height, endpoint, end == start + 1


def structure(keys):
    previous = set()
    total = Counter()
    interior = Counter()
    for depth in range(DEPTH + 1):
        height = DEPTH - depth
        current = Counter(k >> height for k in keys)
        total["complete"] += len(current)
        if height:
            lower = {key >> (height - 1) for key in keys}
            terminal = {k for k, count in current.items() if count > 1}
            patricia = {k for k in current if 2*k in lower and 2*k + 1 in lower}
        else:
            terminal = patricia = set(current)
        retained = {"terminal": terminal, "patricia": patricia}
        for mode, endpoints in retained.items():
            total[mode] += len(endpoints)
            if depth and height and height % 4 == 0:
                # A checkpoint is unnecessary at an endpoint or at the
                # immediate incoming child of another retained endpoint.
                eligible = sum(key not in endpoints and (key >> 1) not in previous[mode]
                               for key in current)
                for k in INTERVALS:
                    if height % k == 0:
                        interior[mode, k] += eligible
        previous = retained
    check(total == {"complete": 2438138, "terminal": 24547, "patricia": 19999}, total)
    return total, interior


def load(fixture):
    raw = fixture.read_bytes()
    check(sha256(raw).hexdigest() ==
          "2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb", "fixture")
    case, = json.loads(raw)["valid_test_cases"]
    keys = [order(k) for k in case["inserted_leaves"]]
    ordered = []
    insertions = []
    for key in keys:
        insertions.append(path(ordered, key))
        insort(ordered, key)
    missing = [path(ordered, order(q["proof_key"])) for q in case["exclusion_proofs"]]
    ordered.remove(keys[0])
    reinsert = path(ordered, keys[0])
    total, interior = structure(keys)
    return total, interior, insertions, missing, reinsert


def validate(rows, model):
    total, interior, insertions, missing, reinsert = model
    seen = set()
    checksums = {}
    for row in rows:
        name, op = row["layout"], row["operation"]
        check((name, op) not in seen, "duplicate row")
        seen.add((name, op))
        mode = next((m for m in ("terminal", "patricia") if name.startswith(m)), "complete")
        k = int(row["interval"])
        check(k == (int(name.split("_k")[1]) if "_k" in name else 0), name)
        check(int(row["nodes"]) == total[mode], name)
        check(int(row["checkpoints"]) == interior[mode, k], (name, "checkpoints"))
        check(int(row["live_bytes"]) <= int(row["reserved_bytes"]), (name, "capacity"))
        check(float(row["median_ns"]) > 0, (name, op, "time"))
        samples = int(row["samples"])
        check(samples == (3 if op == "construct_per_key" else 21), name)
        check(samples < 20 or float(row["p95_ns"]) >= float(row["median_ns"]), row)
        check(row["checksum"] == checksums.setdefault(op, row["checksum"]), (name, op))

        def lift(step):
            height, endpoint, singleton = step
            if mode == "complete" or (mode == "terminal" and not singleton):
                return 0
            distance = height - endpoint
            return min(distance, height % k) if k else distance

        expected = 0
        if op == "construct_per_key":
            expected = DEPTH * len(insertions) + sum(map(lift, insertions))
        elif op in ("replace", "remove"):
            expected = DEPTH
        elif op in ("reuse", "batch_two"):
            expected = DEPTH * (1 if op == "reuse" else 2) + lift(reinsert)
        elif op == "verify_absence":
            expected = DEPTH * 7
        elif op in ("prove_tail", "prove_vacant"):
            expected = 8 * sum(lift(step) for step in missing if step[2] == (op == "prove_tail"))
        check(int(row["parent_calls"]) == samples * expected,
              (name, op, row["parent_calls"], samples * expected))
    all_pairs = {(label, op) for label in LAYOUTS for op in OPERATIONS}
    all_pairs.update((label, "batch_two") for label in LAYOUTS
                     if label.startswith(("terminal", "patricia")))
    check(seen == all_pairs, ("row set", all_pairs - seen))
    return len(seen)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture", type=Path)
    parser.add_argument("reports", type=Path, nargs="+")
    args = parser.parse_args()
    model = load(args.fixture)
    for report in args.reports:
        with report.open() as stream:
            count = validate(csv.DictReader(stream), model)
        print(report.name, count, "rows, exact node, checkpoint and parent counts passed")


if __name__ == "__main__":
    main()
