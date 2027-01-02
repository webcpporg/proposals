# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run the unchanged succinct benchmark on WebCPP's Wasmtime and Node launchers."""

import argparse
import csv
import io
import math
import os
from pathlib import Path
import platform
import subprocess
import tempfile
import time

REFERENCE = Path(__file__).resolve().parents[1]
CLIENT = REFERENCE / "source/bench/succinct.cpp"
TARGETS = ("wasip2", "wasip3", "emscripten")
FLAGS = ("-std=c++23", "-O3", "-fno-exceptions", "-DNDEBUG", "-Wall", "-Wextra", "-Werror")


def run(command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True,
                          timeout=610).stdout.strip()


def expected_sizes():
    """Check the wasm32 column counts independently of the client's reporting code."""
    sizes = {}
    for name, columns in (("scan", 8192), ("rank", 12288), ("sample", 12800)):
        for operation in ("rank1", "select1", "index"):
            if name != "scan" or operation != "index":
                sizes[name, operation] = (65535, 1024, columns, 0)
    for name in ("plain_short", "tail_short", "plain_long", "tail_long"):
        # The four-digit numbers share 1, 10, 100 and 1000 distinct prefixes.
        nodes = 1112 + (26000 if name == "plain_long" else 0)
        words = (2 * nodes - 1 + 63) // 64 + (nodes + 63) // 64
        columns = 12 * words + (nodes - 1) + 4000
        if name.startswith("tail"):
            columns += 4004 + (26000 if name == "tail_long" else 0)
        for operation in ("build", "hit", "miss", "walk", "reverse"):
            scratch = {"build": 16000, "reverse": 64}.get(operation, 0)
            sizes[name, operation] = (1000, nodes, columns, scratch)
    return sizes


def validate(timings):
    pending = expected_sizes()
    for row in csv.DictReader(io.StringIO(timings)):
        pair = row["layout"], row["operation"]
        observed = tuple(int(row[col]) for col in ("extent", "units", "column_bytes",
                                                   "scratch_bytes"))
        median = float(row["median_ns"])
        p95 = float(row["p95_ns"])
        rate = float(row["throughput_per_s"])
        if (pending.pop(pair, None) != observed or int(row["samples"]) != 21 or
                not 0 < median <= p95 or not math.isfinite(p95) or
                not math.isclose(rate * median, 1e9, rel_tol=0.005)):
            raise ValueError(f"Invalid or duplicate timing: {row}")
        yield row
    if pending:
        raise ValueError(f"Missing measurements: {sorted(pending)}")


def measure(args, lane, cpu, directory):
    local = args.webcpp / ".local"
    module = directory / (lane + ".wasm")
    script = directory / (lane + ".js")
    if lane == "emscripten":
        compiler = local / "emsdk/upstream/emscripten/em++"
        launcher = local / "emscripten/node"
        version = run([launcher, "--version"])
        target = "wasm32-emscripten"
        options = ("-sENVIRONMENT=node", "-sEXIT_RUNTIME=1")
        entry = script
    else:
        compiler = local / "wasi-sdk/bin/clang++"
        launcher = args.webcpp / f"tools/boost/asio-{lane}/run.sh"
        version = run(["wasmtime", "--version"])
        target = "wasm32-" + lane
        options = ("--target=" + target, "-Wl,--strip-debug")
        entry = module
    flags = (*FLAGS, *options)
    identity = run([compiler, "--version"]).splitlines()[0]
    print(f"Building {target}", flush=True)
    start = time.monotonic()
    run([compiler, *flags, "-I", REFERENCE / "source/include", "-I",
         args.webcpp / "libs/config/include", "-isystem", args.boost,
         CLIENT, args.webcpp / "tools/throw_exception.cpp", "-o", entry])
    built = time.monotonic()
    run([launcher, entry])
    checked = time.monotonic()
    timings = run([launcher, entry, "--measure"])
    finished = time.monotonic()
    rows = list(validate(timings))
    print(f"{target}: smoke passed, {len(rows)} timing rows", flush=True)
    for row in rows:
        yield dict(target=target, compiler=identity, runtime=version, cpu=cpu,
                   flags=" ".join(flags), wasm_bytes=module.stat().st_size,
                   js_bytes=script.stat().st_size if script.exists() else 0,
                   compile_seconds=f"{built-start:.3f}", smoke_seconds=f"{checked-built:.3f}",
                   measure_seconds=f"{finished-checked:.3f}", **row)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", required=True, type=Path)
    parser.add_argument("--boost", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--targets", choices=TARGETS, nargs="+", default=TARGETS)
    args = parser.parse_args()
    if len(set(args.targets)) != len(args.targets):
        parser.error("Select each target once.")
    args.webcpp = args.webcpp.resolve()
    os.environ.setdefault("EM_CACHE", str(args.webcpp / ".local/emscripten-cache"))
    cpu = platform.machine()
    if Path("/proc/cpuinfo").exists():
        cpu = next((line.partition(":")[2].strip()
                    for line in Path("/proc/cpuinfo").read_text().splitlines()
                    if line.startswith("model name")), cpu)
    rows = []
    with tempfile.TemporaryDirectory() as temporary:
        for lane in args.targets:
            rows.extend(measure(args, lane, cpu, Path(temporary)))
    with args.output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
