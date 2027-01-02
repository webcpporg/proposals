# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Validate and summarize local DIC-001/002 rows, including exact bucket memory charges."""
import argparse
import csv
import math
from pathlib import Path
import re
import statistics
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence"
ORDERS = ("burst", "ordered", "hat")
LIMITS = (8, 16, 32, 64, 128, 256, 512, 1024, 4096, 16384)
SWEEP = {f"{order}{limit}" for order in ORDERS for limit in LIMITS} | {"dense128"}
PREFIX = {"common_prefixes", "prefix_range", "longest", "iterate"}
EXTRA = {"binary", "sequential", "shared", "skew", "ipv4_24", "ipv6_64", "boost", "words"}
METHODS = {"map", "unordered", "flat_map", "vector", "radix_index", "pbds", "tessil", "marisa"}


def expected(group, count):
    if group == "locked":
        return expected("radix", count) | expected("trie", count)
    if group == "node":
        return {"radix_index", "radix_aos", "radix_soa", "burst128", "ordered128", "hat128", "dense128"}
    if group == "thresholds":
        return SWEEP
    if group == "trie":
        return {"burst128", "ordered128", "hat128", "dense128", "louds", "louds_tail"}
    methods = METHODS.copy()
    if group != "legacy":
        methods.update({"radix_aos", "radix_soa"})
    if count > 16_142:
        methods.remove("flat_map")
    if count > 100_000:
        methods.difference_update({"pbds", "marisa"})
    return methods


def operations(method, group):
    ops = {"build", "hit", "miss"}
    if method not in ("marisa", "vector", "louds", "louds_tail"):
        ops.add("erase_reinsert")
    if method in ("radix_index", "tessil", "marisa"):
        ops.add("longest")
    if ((method == "radix_index" and group != "legacy") or
            method in SWEEP | {"louds", "louds_tail", "radix_aos", "radix_soa"}):
        ops.update(PREFIX)
    return ops


def need(ok, message):
    if not ok:
        raise ValueError(message)


def read_rows(path, group):
    # All three wasm32 builds use the same method set and omit allocation hooks.
    if group in {"wasip2", "wasip3"}:
        group = "node"
    with path.open() as data:
        rows = list(csv.DictReader(data))
    need(rows, f"empty experiment {path.name}")
    corpora = set()
    measurements = set()
    for row in rows:
        n = int(row["count"])
        key = row["corpus"], n, row["sha256"]
        need(re.fullmatch("[0-9a-f]{64}", key[2]), "missing corpus checksum")
        corpora.add(key)
        method, operation = row["method"], row["operation"]
        case = (*key, method, operation)
        need(case not in measurements, f"duplicate {case}")
        measurements.add(case)
        batch = sorted(int(v) for v in row["batch_ns"].split())
        required_batches = {"large": 3, "locked": 11}.get(group, 5)
        need(len(batch) == required_batches and min(batch) > 0, f"samples {case}")
        count = int(row["operations"])
        expected_counts = {"build": n,
                           "common_prefixes": min(n, 8),
                           "prefix_range": min(n, 8),
                           "iterate": n * (1 + 1023 // n),
                           "erase_reinsert": min(n, 1024)}
        need(count == expected_counts.get(operation, n * (1 + 4095 // n)), f"counts {case}")
        median = statistics.median(batch) / count
        p95 = batch[math.ceil(.95 * len(batch)) - 1] / count
        need(row["median_ns_each"] == f"{median:.3f}" and row["p95_ns_each"] == f"{p95:.3f}",
             f"statistics {case}")
        need(row["operations_per_second"] == f"{1e9 / median:.1f}", f"throughput {case}")
        if group == "node":
            need(int(row["build_live_new"]) == 0, "unsupported target allocation hook")
            need(n == 10_000, "unexpected wasm test size")
            expected_nodes = 2 * n - 1 if method.startswith("radix_") else 257
            need(int(row["nodes_or_zero"]) == expected_nodes, f"target structure {case}")
            continue
        if method.startswith("radix_"):
            # Complete native keys occupy 32 or 136 bytes, plus two links and a pointer.
            reserved = 2 * n - 1
            nodes = int(row["nodes_or_zero"])
            need(n <= nodes <= reserved, f"Patricia bound {case}")
            if row["corpus"] not in {"boost", "words"}:
                need(nodes == reserved, f"fixed-width Patricia size {case}")
            key_size = 32 if int(row["max_bytes"]) < 17 else 136
            planned = reserved * (key_size + (24 if method == "radix_index" else 16))
            need(planned == int(row["build_live_new"]), f"Patricia reservation {case}")
        if method in SWEEP:
            # Native LP64 controls use 32-bit child IDs, 56-byte nodes and 24-byte descriptors.
            limit = int(re.search(r"(\d+)$", method)[1])
            stride = limit * (2 if method.startswith(("hat", "dense")) else 1)
            nodes = int(row["nodes_or_zero"])
            links = 256 * nodes if method.startswith("dense") else nodes - 1
            planned = 56 * nodes + 4 * links + 24 * (nodes * stride + limit)
            need(n <= limit * nodes, f"capacity {case}")
            need(planned == int(row["build_live_new"]), f"reservation {case}")
    required = {(*key, method, operation) for key in corpora
                for method in expected(group, key[1]) for operation in operations(method, group)}
    need(measurements == required, f"unexpected or missing measurements {measurements ^ required}")
    corpus_names = EXTRA if group in {"trie", "extra"} else {"binary"}
    need({key[0] for key in corpora} == corpus_names, f"corpora {path.name}")
    if group in {"locked", "node"}:
        need(corpora == {("binary", 10_000,
                          "66f028189328e80c6b7ec0746d7e36ab48b9783532b279881d62577b7902ab65")},
             "changed replay corpus")
    if group == "sizes":
        need({k[1] for k in corpora} == {1, 10, 100, 1000, 10000, 50000, 100000}, "sizes")
    if group == "large":
        need({k[1] for k in corpora} == {1000000}, "large count")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path,
                        help="Validate a subset of the named experiments.")
    paths = parser.parse_args().files
    if not paths:
        paths = [EVIDENCE / f"dictionary-{group}-{compiler}.csv"
                 for group in ("legacy", "radix", "sizes", "extra", "large", "thresholds", "trie")
                 for compiler in ("gcc", "clang")]
        paths.extend(EVIDENCE / f"dictionary-split-{compiler}.csv" for compiler in ("gcc", "clang"))
        paths.append(EVIDENCE / "dictionary-node-emscripten.csv")
    need(len(set(paths)) == len(paths), "duplicate evidence path")
    inventories = {}
    for path in paths:
        group = path.stem.split("-")[1]
        if group == "split":
            subprocess.run([sys.executable, "-B", ROOT / "controls/dictionary_split.py", path],
                           check=True)
            continue
        rows = read_rows(path, group)
        inventory = {(row["corpus"], row["count"], row["key_bytes"], row["max_bytes"],
                      row["sha256"]) for row in rows}
        key = "mixed" if group in {"extra", "trie"} else group
        if key in {"legacy", "radix", "thresholds", "node"}:
            key = "binary"
        need(inventories.setdefault(key, inventory) == inventory, f"corpus mismatch {path.name}")
        print(path.name, len(rows), "verified operation rows", flush=True)


if __name__ == "__main__":
    main()
