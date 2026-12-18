# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build an offline, filterable comparison from the measured summaries."""
import csv
import json
import math
from pathlib import Path
import argparse


here = Path(__file__).resolve().parent
root = here.parent
cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument("page", type=Path, help="Path to the offline benchmark HTML page")
page_path = cli.parse_args().page
columns = ("bytes", "tokens", "median_us", "p95_us", "ir", "peak_bytes",
           "retained_bytes", "allocations")
operations = ("base", "automatic", "hint", "natural", "lt_matched", "lt_strict", "lt_soft")
builds = ("gcc-o2", "gcc-o3", "clang-o2", "clang-o3")
phases = ("build", "walk", "total")
data = {}
with (root / "views" / "summary.csv").open(newline="") as stream:
    reader = csv.DictReader(stream)
    for row in reader:
        build, sample, phase, op = (row[k] for k in ("build", "input", "phase", "op"))
        if op not in operations:
            continue
        values = data.setdefault(build, {}).setdefault(sample, {}).setdefault(phase, {})
        if op in values:
            raise ValueError(f"Duplicate row for {build}, {sample}, {phase}, {op}")
        for key in columns:
            value = float(row[key])
            if not math.isfinite(value) or value < 0:
                raise ValueError(f"Unexpected {key} in {row}")
        values[op] = row

if set(data) != set(builds):
    raise ValueError("Expected both optimization levels on GCC and Clang")
samples = list(data["gcc-o3"])
if "records" in samples:
    samples.insert(0, samples.pop(samples.index("records")))
for build in builds:
    if set(data[build]) != set(samples):
        raise ValueError(f"Input set differs for {build}")
    for sample in samples:
        for phase in phases:
            rows = data[build][sample][phase]
            if set(rows) != set(operations):
                raise ValueError(f"Incomplete operation set for {build}, {sample}, {phase}")
            if len({(r["bytes"], r["tokens"]) for r in rows.values()}) != 1:
                raise ValueError(f"Inconsistent fixture for {build}, {sample}, {phase}")


# Browser tasks reflect the actual outputs of the benchmark harness.
browsers = ("chrome", "firefox")
choices = {
    "decode": ("records", "small", "binary"),
    "encode": ("records", "small", "binary"),
    "roundtrip": ("records", "small", "binary"),
    "extract": ("ping", "large", "v2_hybrid", "v2_multiple_files"),
}
implementations = ("js", "wasm", "wasm_copy")
web = {}
sizes = {}
versions = {}
blocks = {}
with (root / "web" / "web-summary.csv").open(newline="") as stream:
    for row in csv.DictReader(stream):
        engine, version, sample, task, impl = (row[k] for k in
            ("browser", "version", "input", "operation", "implementation"))
        if (engine not in browsers or impl not in implementations
                or sample not in choices.get(task, ())):
            raise ValueError(f"Unexpected browser task: {row}")
        if not version.strip() or versions.setdefault(engine, version) != version:
            raise ValueError(f"Conflicting versions for {engine}")
        size, count = int(row["bytes"]), int(row["blocks"])
        median, p95 = float(row["median_us"]), float(row["p95_us"])
        if size <= 0 or count <= 0 or not (0 < median <= p95 < math.inf):
            raise ValueError(f"Invalid browser metrics: {row}")
        if sizes.setdefault(sample, size) != size:
            raise ValueError(f"Conflicting wire sizes for {sample}")
        if blocks.setdefault((engine, task, sample), count) != count:
            raise ValueError(f"Conflicting block counts for {engine}, {task}, {sample}")
        values = web.setdefault(engine, {}).setdefault(task, {}).setdefault(sample, {})
        if impl in values:
            raise ValueError(f"Duplicate measurement for {engine}, {task}, {sample}, {impl}")
        values[impl] = row

for engine in browsers:
    for task, inputs in choices.items():
        for sample in inputs:
            values = web.get(engine, {}).get(task, {}).get(sample, {})
            if set(values) != set(implementations):
                raise ValueError(f"Incomplete browser measurements for {engine}, {task}, {sample}")

payload = json.dumps({"samples": samples, "data": data, "web": web}, separators=(",", ":"))
html = (here / "layout.html").read_text(encoding="utf-8")
for key, filename in (("BROWSER", "browser.html"), ("STYLE", "browser.css"), ("SCRIPT", "browser.js")):
    html = html.replace("@@" + key + "@@", (here / filename).read_text(encoding="utf-8"))
html = html.replace("@@DATA@@", payload.replace("<", r"\u003c"))
page_path.write_text(html, encoding="utf-8")
