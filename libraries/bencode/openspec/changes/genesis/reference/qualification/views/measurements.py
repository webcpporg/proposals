#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Archive raw samples by block and build the view benchmark chapter."""

import argparse
import csv
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
CHAPTER = HERE.parents[1] / "source/doc/view-results.adoc"
BUILDS = ("gcc-o2", "gcc-o3", "clang-o2", "clang-o3")
INPUTS = ("records", "small", "binary", "integers", "strings", "empty_lists",
          "boundary", "v2_hybrid", "v2_multiple_files", "large")
PHASES = ("build", "walk", "total")
LABELS = {
    "base": "WebCPP before",
    "automatic": "WebCPP automatic",
    "hint": "WebCPP reserve 8,192",
    "lt_matched": "libtorrent integrated",
    "lt_strict": "libtorrent external",
}
ARMS = (*LABELS, "natural", "lt_soft")
SEEDS = (193, 311, 572, 919, 2301)
KEY = ("build", "input", "phase", "op")
HEAD = ("bytes", "tokens", "containers")
HEAP = ("peak_bytes", "retained_bytes", "allocations", "handle_bytes")


def read(path):
    with path.open(newline="") as stream:
        yield from csv.DictReader(stream)


def key(row):
    return tuple(row[k] for k in KEY)


def require(condition, where):
    if not condition:
        raise ValueError(f"Inconsistent or incomplete benchmark data at {where}")


def save(path, fields, rows):
    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(rows)


def collect(root):
    """Pack 31 elapsed times into each row. Preserve random block pairing."""
    out = root / "compact"
    out.mkdir(exist_ok=True)
    for source, name, fields in [
        ("memory", "memory", (*HEAD, *HEAP)),
        ("instruction-batches", "instructions", ("round", "loops", "raw_ir", "empty_ir")),
    ]:
        save(out / f"{name}.csv", (*KEY, *fields),
             ((build, *(r[k] for k in (*KEY[1:], *fields)))
              for build in BUILDS for r in read(root / "data" / build / f"{source}.csv")))
    rows = []
    for build, seed in product(BUILDS, SEEDS):
        batches = defaultdict(dict)
        for row in read(root / "data" / build / f"{seed}.csv"):
            k = (build, *(row[n] for n in KEY[1:]), seed, row["loops"])
            block = int(row["block"])
            require(block not in batches[k] and 0 <= block < 31, k)
            batches[k][block] = row["ns"]
        for k, values in sorted(batches.items()):
            rows.append((*k, *(values[b] for b in range(31))))
    save(out / "samples.csv", (*KEY, "seed", "loops", *(f"ns{i}" for i in range(31))), rows)
    summarize(out, out / "summary.csv")
    require((out / "summary.csv").read_bytes() == (root / "data/summary.csv").read_bytes(), root)


def summarize(folder, output):
    """Recompute every median, nearest-rank p95 and calibrated instruction count."""
    expected = set(product(BUILDS, INPUTS, PHASES, ARMS))
    memory = {}
    for row in read(folder / "memory.csv"):
        k = key(row)
        require(k not in memory, k)
        memory[k] = row
    require(memory.keys() == expected, "memory")
    times = defaultdict(dict)
    for row in read(folder / "samples.csv"):
        k, seed, loops = key(row), int(row["seed"]), int(row["loops"])
        require(k in expected and seed in SEEDS and seed not in times[k] and loops > 0, k)
        times[k][seed] = [int(row[f"ns{i}"]) / loops / 1000 for i in range(31)]
    counts = {}
    for row in read(folder / "instructions.csv"):
        k = key(row)
        index = int(row["round"])
        pair = (k, index)
        require(pair not in counts and index in range(3) and int(row["loops"]) == 4 + index, k)
        counts[pair] = int(row["raw_ir"]), int(row["empty_ir"])
    require(len(counts) == 3 * (len(expected) + len(BUILDS) * len(INPUTS) * len(PHASES)), "Ir")
    rows = []
    for k, obs in memory.items():
        elapsed = sorted(t for group in times[k].values() for t in group)
        require(len(elapsed) == 155 and elapsed[0] > 0, k)
        ir = []
        for index in range(3):
            raw, empty = counts[k, index]
            require(counts[(*k[:3], "empty_call"), index] == (empty, empty) and raw > empty, k)
            ir.append((raw - empty) / (4 + index))
        rows.append((*k, *(obs[n] for n in HEAD), round(median(elapsed), 5),
                     round(elapsed[147], 5), median(ir), *(obs[n] for n in HEAP), min(ir), max(ir)))
    save(output, (*KEY, *HEAD, "median_us", "p95_us", "ir", *HEAP, "ir_min", "ir_max"), rows)


def chapter(path):
    values = {key(r): r for r in read(path)}
    lines = [
        "// Copyright (c) 2026 WebCpp.org",
        "//",
        "// Distributed under the Boost Software License, Version 1.0. (See",
        "// accompanying file LICENSE_1_0.txt or copy at",
        "// https://www.boost.org/LICENSE_1_0.txt)",
        "",
        "// Generated from raw samples by qualification/views/measurements.py.",
        "",
        "[#bencode-build-time]",
        "=== Building a borrowed index",
        "",
        "Median microseconds per document, including index release. Lower is faster.",
        "",
        '[cols="2,1,1,1,1",options="header"]',
        "|===",
        "|Reader |GCC -O2 |GCC -O3 |Clang -O2 |Clang -O3",
    ]

    def record(build, arm, phase="build"):
        return values[build, "records", phase, arm]

    for arm, name in LABELS.items():
        lines.append("|" + name + "".join(f" |{float(record(b, arm)['median_us']):.3f}" for b in BUILDS))
    lines += [
        "|===", "",
        "The next table counts dynamic instructions during construction.",
        "The heap columns agree across all four builds. Peak includes temporary",
        "allocations. Retained counts the live index and spare capacity before release.",
        "",
        '[cols="2,1,1,1,1,1",options="header"]',
        "|===",
        "|Reader |GCC -O3 Ir |Clang -O3 Ir |Peak KiB |Retained KiB |Calls",
    ]
    for arm, name in LABELS.items():
        r = record("gcc-o3", arm)
        require(all(record(b, arm)[n] == r[n] for b in BUILDS for n in HEAP), name)
        lines.append(f"|{name} |{float(r['ir']):,.0f} |{float(record('clang-o3', arm)['ir']):,.0f}"
                     f" |{int(r['peak_bytes']) / 1024:g} |{int(r['retained_bytes']) / 1024:g}"
                     f" |{r['allocations']}")
    lines += [
        "|===", "",
        "[#bencode-navigation-time]",
        "=== Navigating an index", "",
        "Walk starts with a ready index. Total independently times construction,",
        "one complete visit and release. Each visit consumes the kind, original",
        "interval, payload interval and child count of every node, including keys.",
        "Times are median microseconds per document.",
        "",
        '[cols="2,1,1,1,1",options="header"]',
        "|===",
        "|Reader |GCC -O3 walk |GCC -O3 total |Clang -O3 walk |Clang -O3 total",
    ]
    for arm, name in LABELS.items():
        lines.append("|" + name + "".join(
            f" |{float(record(b, arm, phase)['median_us']):.3f}"
            for b, phase in product(("gcc-o3", "clang-o3"), ("walk", "total"))))
    lines += ["|===", "", "Across ten inputs and four builds, WebCPP with automatic growth",
              "had the following counts of lower medians. Small differences can reflect timer noise.",
              "", '[cols="2,1,1",options="header"]', "|===",
              "|Compared with |Build |Total"]
    for arm in ("base", "lt_matched"):
        counts = []
        for phase in ("build", "total"):
            wins = sum(float(values[b, i, phase, "automatic"]["median_us"]) <
                       float(values[b, i, phase, arm]["median_us"]) for b, i in product(BUILDS, INPUTS))
            counts.append(f"{wins} of {len(INPUTS) * len(BUILDS)}")
        lines.append(f"|{LABELS[arm]} |{counts[0]} |{counts[1]}")
    return "\n".join([*lines, "|===", ""])


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("operation", choices=("collect", "generate", "check"))
    cli.add_argument("run", nargs="?", type=Path)
    args = cli.parse_args()
    if args.operation == "collect":
        if not args.run:
            cli.error("collect requires a run directory")
        collect(args.run)
        return
    with TemporaryDirectory() as tmp:
        summary = Path(tmp) / "summary.csv"
        summarize(HERE, summary)
        text = chapter(summary)
        stored = HERE / "summary.csv"
        if args.operation == "generate":
            stored.write_bytes(summary.read_bytes())
            CHAPTER.write_text(text)
        else:
            require(summary.read_bytes() == stored.read_bytes(), stored)
            require(text == CHAPTER.read_text(), CHAPTER)
            print("Verified 840 measurements and the generated benchmark tables.")


if __name__ == "__main__":
    main()
