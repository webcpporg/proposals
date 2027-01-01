# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Cross-check supplementary native and browser evidence against the clean build."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import re
import sys

LOG = Path(__file__).resolve().parents[1] / "evidence"
sys.path.insert(0, str(LOG.parent))
import verify


def require(valid, detail):
    if not valid:
        raise ValueError(detail)


def read(file):
    with (LOG / file).open() as stream:
        return list(csv.DictReader(stream))


def checks():
    targets, _ = verify.targets()
    expected = set(targets.items())
    native = [r for r in read("lanes.csv") if r["target"] == "native"]
    require(len(native) == len(expected) and expected ==
            {(r["name"], r["kind"]) for r in native if r["result"] == "pass"},
            "Incomplete native reference")
    release = read("release.csv")
    require(len(release) == 2 * len(expected), "Release count")
    for target in ["gcc-14", "clang-linux-24"]:
        actual = {(r["name"], r["kind"]) for r in release
                  if r["result"] == "pass" and r["target"] == r["toolset"] == target}
        require(actual == expected, target)
    browser = read("browser.csv")
    available = {(row["program"], row["kind"]) for row in browser
                 if row["exit"] == "0" and re.fullmatch(r"[a-f0-9]{64}", row["wasm_sha256"])}
    require(len(browser) == len(verify.executables()) and available == {
        (Path(name).name, kind) for name, kind in expected if kind != "compile"}, "Browser")
    print(f"Release {len(expected)} checks per compiler, Chromium {len(browser)} programs")
    for method in ("graph", "sparse", "sequence"):
        first, closing = [read(f"{stage}-{method}.csv") for stage in ("measure", "closing")]
        require(len(first) == len(closing) > 0, method)
        for a, b in zip(first, closing):
            for key in a:
                if not key.endswith("_ns") and not key.endswith("_per_second"):
                    require(a[key] == b[key], (method, key))
            require(0 < int(b["min_ns"]) <= int(b["median_ns"]) <= int(b["max_ns"]), b)
        print(method, len(closing), "matching configurations and output fields")


def benchmarks():
    with (LOG / "stream-oracle.log").open() as stream:
        anchors = dict(line.split() for line in stream)
    for compiler in ("gcc", "clang"):
        series = defaultdict(list)
        samples = read("matched-" + compiler + ".csv")
        require(len(samples) == 90, "Missing timed operation")
        for row in samples:
            count, who = row["count"], row["consumer"]
            require(anchors[count] == row["root"] and int(row["elapsed_ns"]) > 0, row)
            series[count, who].append(row)
        for count, trials in [("65537", 21), ("1000000", 9)]:
            for index, consumer in enumerate(("free", "members", "compute_root")):
                rows = series[count, consumer]
                require([int(r["trial"]) for r in rows] == list(range(trials)), rows)
                require(all((int(r["trial"]) + int(r["order"])) % 3 == index for r in rows), rows)
                values = sorted(int(r["elapsed_ns"]) for r in rows)
                p95 = values[(95 * trials - 1) // 100] if trials >= 20 else "n/a"
                print(compiler, count, consumer, trials, values[0], median(values), p95, values[-1])


if __name__ == "__main__":
    checks()
    print("compiler leaves consumer samples min_ns median_ns p95_ns max_ns")
    benchmarks()
