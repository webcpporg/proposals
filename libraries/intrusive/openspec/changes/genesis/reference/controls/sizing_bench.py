# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare the native LOUDS sizing pass on two source trees with the same client."""

import argparse
import csv
import hashlib
import itertools
import math
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CLIENT = ROOT / "controls/sizing_bench.cpp"
FLAGS = ["-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions", "-fno-rtti",
         "-Wall", "-Wextra", "-Werror"]
COMPILERS = {
    "gcc": ["g++"],
    "clang": ["clang++", "--target=x86_64-linux-gnu", "--sysroot=/",
              "--gcc-toolchain=/usr", "--ld-path=/usr/bin/ld"],
}
FIELDS = ("corpus", "order", "mode", "records", "input_bytes", "scratch_words", "labels",
          "topology_words", "terminal_words", "tail_offsets", "tails", "batch")
CASES = set(itertools.product(("short", "unique_suffix", "shared_prefix"),
                              ("sorted", "permuted"), ("plain", "compact")))
ROUNDS = 6
SAMPLES = 7


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def output(command):
    return subprocess.check_output(command, text=True, timeout=120)


def samples(executable, specs):
    batches = {key: [] for key in CASES}
    for row in csv.reader(output([executable, "--measure"]).splitlines()):
        if len(row) != len(FIELDS) + 2:
            raise ValueError(row)
        key = tuple(row[:3])
        values = dict(zip(FIELDS, row[:-2], strict=True))
        if values != specs.setdefault(key, values):
            raise ValueError(f"Different plans or batch sizes for {key}")
        if int(row[-2]) != len(batches[key]) or int(row[-1]) <= 0:
            raise ValueError(row)
        batches[key].append(int(row[-1]))
    if any(len(batch) != SAMPLES for batch in batches.values()):
        raise ValueError("Incomplete sample block")
    return batches


def compare(tool, sources, temp, specs):
    compiler = COMPILERS[tool]
    web = Path(os.environ["WEBROOT"])
    version = output([*compiler, "--version"]).splitlines()[0]
    print(version, flush=True)
    programs = {}
    for stage, source in sources.items():
        binary = temp / stage
        output([*compiler, *FLAGS, "-isystem", os.environ["BOOST_INCLUDE"],
                "-I", source / "include", "-I", web / "libs/config/include",
                CLIENT, web / "tools/throw_exception.cpp", "-o", binary])
        output([binary])
        programs[stage] = binary
    totals = {stage: {key: [] for key in CASES} for stage in sources}
    for repeat in range(ROUNDS):
        for stage in (reversed(programs) if repeat % 2 else programs):
            for key, batch in samples(programs[stage], specs).items():
                totals[stage][key].extend(batch)
    for key in sorted(CASES):
        row = dict(tool=tool, compiler=version, flags=" ".join(compiler + FLAGS), **specs[key])
        for stage, series in totals.items():
            elapsed = series[key]
            values = sorted(elapsed)
            count = int(row["batch"])
            row[f"{stage}_median_ns"] = f"{statistics.median(values) / count:.2f}"
            row[f"{stage}_p95_ns"] = f"{values[math.ceil(0.95 * len(values)) - 1] / count:.2f}"
            row[f"{stage}_batches_ns"] = " ".join(map(str, elapsed))
        ratio = statistics.median(totals["after"][key]) / statistics.median(totals["before"][key])
        row["median_after_over_before"] = f"{ratio:.5f}"
        yield row


def inputs(sources):
    return dict(client_sha256=digest(CLIENT), runner_sha256=digest(Path(__file__)),
                **{f"{stage}_succinct_sha256": digest(root / "include/webcpp/intrusive/succinct.hpp")
                   for stage, root in sources.items()})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path, help="Frozen source directory containing include/")
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    parser.add_argument("--output", type=Path, default=ROOT / "evidence/review12/sizing.csv")
    args = parser.parse_args()
    sources = {"before": args.before.resolve(), "after": ROOT / "source"}
    hashes = inputs(sources)
    if hashes["before_succinct_sha256"] == hashes["after_succinct_sha256"]:
        raise ValueError("Expected distinct before and after headers")
    os.sched_setaffinity(0, {args.cpu})
    cpu = next(line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
               if line.startswith("model name"))
    specs = {}
    with tempfile.TemporaryDirectory() as tmp:
        rows = [dict(cpu=cpu, logical_cpu=args.cpu, samples=ROUNDS * SAMPLES, **row, **hashes)
                for tool in COMPILERS for row in compare(tool, sources, Path(tmp), specs)]
    if inputs(sources) != hashes or set(specs) != CASES:
        raise ValueError("Inputs changed or cases missing")
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with args.output.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    print(f"Checked {len(rows)} comparisons, {ROUNDS * SAMPLES} batches per side")


if __name__ == "__main__":
    main()
