# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run DIC-001/002 on local sources. No downloads, vendoring or network calls."""

import argparse
import collections
import csv
import hashlib
import math
import os
from pathlib import Path
import platform
import random
import re
import shlex
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "source"
SEED = 0x412
SIZES = [1, 10, 100, 1_000, 10_000, 50_000, 100_000, 1_000_000]
METHODS = ["map", "unordered", "flat_map", "vector", "radix_index", "radix_aos", "radix_soa", "pbds", "tessil", "marisa"]


def build(args, work):
    flags = [*shlex.split(args.cxx), "-std=c++23", "-O3", "-DNDEBUG", "-Wall", "-Wextra",
             "-Werror", "-isystem", str(args.boost), "-I", str(SOURCE / "include"),
             "-I", str(args.webcpp / "libs/config/include")]
    external = args.external
    if external:
        flags.extend(["-DWEBCPP_TEST_DICTIONARY_EXTERNAL",
                      "-isystem", str(external / "hat-trie/include"),
                      "-isystem", str(external / "marisa-trie/include")])
    if args.sweep:
        flags.append("-DWEBCPP_TEST_DICTIONARY_SWEEP")
    if args.succinct:
        flags.append("-DWEBCPP_TEST_DICTIONARY_SUCCINCT")
    sources = [SOURCE / "bench/dictionary.cpp"]
    if not args.time_only:
        flags.append("-DWEBCPP_TEST_DICTIONARY_ALLOCATIONS")
        sources.append(ROOT / "controls/dictionary_memory.cpp")
    if external:
        sources.append(external / "libmarisa.a")
    exe = work / "dictionary"
    started = time.monotonic()
    subprocess.run([*flags, *sources, "-o", exe], check=True)
    duration = time.monotonic() - started
    subprocess.run([exe], check=True)
    compiler = subprocess.check_output([*shlex.split(args.cxx), "--version"], text=True).splitlines()[0]
    print(compiler, platform.platform(), exe.stat().st_size, "bytes", "%.2f s" % duration)
    print(" ".join(flags))
    return exe


def corpora(args):
    rng = random.Random(SEED)
    for size in args.sizes:
        if size < 1 or size > SIZES[-1]:
            raise ValueError("unsupported corpus size")
        yield "binary", [rng.randbytes(12) + i.to_bytes(4, "big") for i in range(size)]
    if args.extra:
        size = 10_000
        yield "sequential", [i.to_bytes(16, "big") for i in range(size)]
        yield "shared", [b"x" * 64 + rng.randbytes(4) + i.to_bytes(4, "big") for i in range(size)]
        yield "skew", [bytes([min(255, int(rng.expovariate(1)))]) + rng.randbytes(11)
                        + i.to_bytes(4, "big") for i in range(size)]
        # Exact addresses of network prefixes. No routing semantics assumed here.
        yield "ipv4_24", [(i << 8).to_bytes(4, "big") for i in rng.sample(range(1 << 24), size)]
        yield "ipv6_64", [rng.randbytes(4) + i.to_bytes(4, "big") + bytes(8) for i in range(size)]
        headers = sorted(path.relative_to(args.boost).as_posix().encode("utf-8")
                         for path in args.boost.rglob("*.hpp"))
        yield "boost", headers
        if args.external:
            words = sorted(set((args.external / "libart/tests/words.txt").read_bytes().splitlines()))
            yield "words", rng.sample(words, size)


def nodes(keys, limit):
    """Size with independent byte partitions outside the measured batch."""
    total = 0
    pending = [(keys, 0)]
    while pending:
        group, depth = pending.pop()
        total += 1
        if len(group) <= limit:
            continue
        children = collections.defaultdict(list)
        for key in group:
            if len(key) > depth:
                children[key[depth]].append(key)
        pending.extend((child, depth+1) for child in children.values())
    return total


def measure(args, work, exe, output, launcher=()):
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["corpus", "count", "key_bytes", "max_bytes", "sha256", "method", "operation",
                     "operations", "nodes_or_zero", "build_live_new", "build_peak_new", "build_alloc",
                     "build_free", "median_ns_each", "p95_ns_each", "operations_per_second", "batch_ns"])
    for name, keys in corpora(args):
        unique = set(keys)
        if len(unique) != len(keys) or any(k + b"\0" in unique for k in keys):
            raise ValueError("corpus failed uniqueness or negative disjointness")
        data = b"".join(bytes([len(key)]) + key for key in keys)
        digest = hashlib.sha256(data).hexdigest()
        file = work / "labels"
        file.write_bytes(data)
        info = (name, len(keys), sum(map(len, keys)), max(map(len, keys)), digest)
        print(*info, flush=True)
        samples = collections.defaultdict(list)
        methods = list(args.methods)
        if args.sweep:
            methods = [kind + str(limit) for limit in (8,16,32,64,128,256,512,1024,4096,16384)
                       for kind in ("burst","ordered","hat")] + ["dense128"]
        if args.succinct:
            methods.extend(["louds", "louds_tail"])
        plans = {}
        for method in methods:
            suffix = re.fullmatch(r"(?:burst|ordered|hat|dense)([0-9]+)", method)
            if suffix:
                limit = int(suffix.group(1))
                if limit not in plans:
                    plans[limit] = nodes(keys, limit)
        if len(keys) > 16_142:
            methods = [m for m in methods if m != "flat_map"]
        if len(keys) > 100_000:
            methods = [m for m in methods if m not in ("pbds", "marisa")]
        if not args.external:
            methods = [m for m in methods if m not in ("pbds", "marisa", "tessil")]
        if not methods:
            raise ValueError("no eligible methods")
        for iteration in range(args.repeats):
            for method in methods:
                command = [*launcher, exe, file, method]
                threshold = re.search(r"([0-9]+)$", method)
                if threshold:
                    command.append(str(plans[int(threshold.group(1))]))
                result = subprocess.check_output(command, text=True)
                rows = list(csv.reader(result.splitlines()))
                if len(rows) < 3 or [r[1] for r in rows[:3]] != ["build", "hit", "miss"]:
                    raise ValueError("incomplete dictionary output")
                for actual, op, count, ns, *counters in rows:
                    if actual != method or int(count) <= 0 or int(ns) <= 0:
                        raise ValueError("invalid measurement")
                    samples[actual, op, int(count), *counters].append(int(ns))
            methods.append(methods.pop(0))
        for group, values in sorted(samples.items()):
            if len(values) != args.repeats:
                raise ValueError(f"unstable measurements {group}")
            count = group[2]
            median = statistics.median(values) / count
            p95 = sorted(values)[math.ceil(.95 * len(values))-1] / count
            writer.writerow([*info, *group, f"{median:.3f}", f"{p95:.3f}", f"{1e9 / median:.1f}",
                             " ".join(map(str, values))])
        output.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--external", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--time-only", action="store_true")
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--sizes", type=int, nargs="+", default=[10_000])
    parser.add_argument("--methods", nargs="+", default=METHODS)
    parser.add_argument("--extra", action="store_true")
    parser.add_argument("--sweep", action="store_true")
    parser.add_argument("--succinct", action="store_true")
    args = parser.parse_args()
    if args.repeats <= 0:
        parser.error("expected at least one timed run")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        exe = build(args, work)
        with args.output.open("w", newline="") as output:
            measure(args, work, exe, output)


if __name__ == "__main__":
    main()
