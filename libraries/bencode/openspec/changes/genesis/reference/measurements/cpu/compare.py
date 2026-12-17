# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Compare source shares from two independent Linux sampling runs."""
import csv
import sys
from collections import Counter, defaultdict
from pathlib import Path

if len(sys.argv) != 4:
    raise SystemExit("usage: python3 compare.py BEFORE_DIR AFTER_DIR OUTPUT_DIR")
before, after, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
groups = ("reader", "builder", "libc", "other")
fixtures = ("metadata", "keys256")
modes = ("view", "fixed_view", "stream64")
pairs = [(fixture, mode) for fixture in fixtures for mode in modes]


def classify(mode, name):
    if name == "detail/reader.hpp":
        return "reader"
    if mode == "stream64":
        if name == "detail/build_value.hpp":
            return "builder"
    elif name.startswith("views/"):
        return "builder"
    if name == "libc.so.6":
        return "libc"
    return "other"


def load(path):
    data = defaultdict(Counter)
    with (path / "summary.csv").open() as stream:
        for row in csv.DictReader(stream):
            pair = row["fixture"], row["mode"]
            name = row["attribution"]
            if pair not in pairs or name in data[pair] or int(row["total"]) != 3000:
                raise ValueError("Unexpected profile row")
            data[pair][name] = int(row["samples"])
    for pair in pairs:
        if sum(data[pair].values()) != 3000:
            raise ValueError(f"Incomplete sample set for {pair}")
    return data


def output_row(key, x, y):
    return [*key, x, y, f"{x / 30:.2f}", f"{y / 30:.2f}", f"{(y - x) / 30:+.2f}"]


a, b = load(before), load(after)
with (out / "summary.csv").open("w") as g, (out / "files.csv").open("w") as f:
    summary = csv.writer(g, lineterminator="\n")
    detail = csv.writer(f, lineterminator="\n")
    columns = ["before_count", "after_count", "before_pct", "after_pct", "change_pp"]
    summary.writerow(["fixture", "mode", "group", *columns])
    detail.writerow(["fixture", "mode", "group", "attribution", *columns])
    for pair in pairs:
        left, right = Counter(), Counter()
        for name in sorted(a[pair].keys() | b[pair].keys()):
            group = classify(pair[1], name)
            first, last = a[pair][name], b[pair][name]
            left[group] += first
            right[group] += last
            detail.writerow(output_row([*pair, group, name], first, last))
        values = []
        for group in groups:
            summary.writerow(output_row([*pair, group], left[group], right[group]))
            values.append(f"{left[group] / 30:.1f}% → {right[group] / 30:.1f}%")
        print("|", " | ".join([*pair, *values]), "|")
