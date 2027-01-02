# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run the unmodified authenticated benchmark as a 32-bit WebAssembly program.

A zero budget selects the built-in two-leaf correctness smoke only.
For a timed run the budget applies after compilation and smoke. A timeout
returns status 124 and retains the exact output prefix for separate inspection.
Use --check to check an existing CSV without compiling or running the client.
"""

import argparse
import csv
from hashlib import sha256
from importlib import import_module
import math
import os
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
oracle = import_module("compact_check")


REFERENCE = Path(__file__).resolve().parents[1]
SOURCE = REFERENCE / "source"
NATIVE = REFERENCE / "evidence" / "compact-gcc.csv"


def rows(path):
    with path.open(newline="") as data:
        return list(csv.DictReader(data))


def check_memory(row, count):
    """Recompute arena bytes for the reported 32-bit libc++ layout and this 256-bit corpus."""
    name = row["layout"]
    interval = int(row["interval"])
    nodes = int(row["nodes"])
    index = int(row["index_bytes"])
    optional = 48  # 32 digest bytes + eight-byte sum + engaged flag with eight-byte alignment
    checkpoint = optional + 2 * 4  # size_t depth and next link
    if name.startswith(("terminal", "patricia")):
        # Key, two child links, depth, alignment and checkpoint head.
        path = ((32 + 2 * index + 2 + 3) // 4) * 4 + 4
        stride = 2 * optional + path
        if "_soa" not in name:
            stride = ((stride + 7) // 8) * 8
        frame_fields = optional + 2 * index + 4  # previous, sibling and four status flags
        reserved_nodes = nodes  # the benchmark reserves the exact known count
        reserved_cache = count * (255 // interval) if interval else 0
    else:
        stride = optional + 2 * index
        frame_fields = optional + index + 2  # previous and two status flags
        reserved_nodes = sum(min(1 << level, count) for level in range(257))
        reserved_cache = 0
    expected = {
        "alignment": 8,
        "stride": stride,
        "live_bytes": nodes * stride + int(row["checkpoints"]) * checkpoint,
        "reserved_bytes": reserved_nodes * stride + reserved_cache * checkpoint,
        "workspace_bytes": 257 * ((frame_fields + 7) // 8) * 8,
    }
    for field, value in expected.items():
        if int(row[field]) != value:
            raise ValueError((name, field, row[field], value))


def check_measurements(path, fixture, partial, reverse):
    """Require exact observations in the selected order, with independent structural checks."""
    model = oracle.load(fixture)
    reference = rows(NATIVE)
    expected = oracle.validate(reference, model)
    if reverse:
        names = tuple(dict.fromkeys(row["layout"] for row in reference))
        reference = [row for name in reversed(names) for row in reference if row["layout"] == name]
    measured = rows(path)
    if not measured or len(measured) > expected:
        raise ValueError("empty or oversized report")
    if not partial:
        oracle.validate(measured, model)
    complete = []
    for row, other in zip(measured, reference):
        for key in ("layout", "operation", "nodes", "checkpoints", "interval", "samples",
                    "requests_per_sample", "parent_calls", "checksum"):
            if row[key] != other[key]:
                raise ValueError((key, row[key], other[key]))
        name = row["layout"]
        width = 4 if name == "aos_native" else int(other["index_bytes"])
        if int(row["index_bytes"]) != width:
            raise ValueError((name, "link width"))
        check_memory(row, len(model[2]))
        for field in ("median_ns", "p95_ns", "throughput_per_s"):
            value = float(row[field])
            if not math.isfinite(value) or value < 0:
                raise ValueError((name, field, value))
        if float(row["median_ns"]) <= 0:
            raise ValueError((name, "clock resolution"))
        if int(row["samples"]) >= 20 and float(row["p95_ns"]) < float(row["median_ns"]):
            raise ValueError((name, "p95"))
        if row["operation"] == "construct_per_key":
            complete.append(name)
    print("report", "partial" if partial else "complete")
    print("checked rows", len(measured), "of", expected)
    print("completed layouts", len(complete), "of", len(oracle.LAYOUTS), *complete)
    print("last observed row", measured[-1]["layout"], measured[-1]["operation"])
    print("exact parent calls, populations, arena bytes and checksums matched for every observed row")


def unsigned(data, offset):
    """Read an unsigned LEB128 section count from our 32-bit compiler output."""
    result = 0
    for shift in range(0, 35, 7):
        if offset >= len(data):
            raise ValueError("short section count")
        byte = data[offset]
        offset += 1
        result |= (byte & 127) << shift
        if byte < 128:
            return result, offset
    raise ValueError("oversized section count")


def sections(data):
    if data[:4] != b"\0asm":
        raise ValueError("unexpected binary header")
    offset = 8
    while offset < len(data):
        kind = data[offset]
        length, offset = unsigned(data, offset + 1)
        if offset + length > len(data):
            raise ValueError("short section")
        yield kind, data[offset:offset + length]
        offset += length


def sizes(path):
    """Summarize this experiment's single-memory core modules and WASI components."""
    binary = memoryview(path.read_bytes())
    if binary[4:8] == b"\1\0\0\0":
        modules = [binary]
    elif binary[4:8] == b"\r\0\1\0":
        modules = [data for kind, data in sections(binary) if kind == 1]
    else:
        raise ValueError("unexpected component version")
    debug = code = 0
    memory = None
    for module in modules:
        for kind, data in sections(module):
            if kind == 0:
                count, begin = unsigned(data, 0)
                if bytes(data[begin:begin + count]).startswith(b".debug_"):
                    debug += len(data)
            if kind == 10:
                code += len(data)
            if kind == 5:
                count, start = unsigned(data, 0)
                flags, start = unsigned(data, start)
                if count != 1 or memory is not None or flags not in (0, 1):
                    raise ValueError("unexpected memory layout")
                minimum, start = unsigned(data, start)
                maximum = unsigned(data, start)[0] if flags else "unspecified"
                memory = minimum, maximum
    if not memory or not code:
        raise ValueError("missing code or memory")
    print(path.name, "SHA-256", sha256(binary).hexdigest())
    print("wasm bytes", len(binary), "code payload", code, "debug payload", debug)
    print("declared memory pages", *memory)


def run(args):
    web = args.webcpp.resolve()
    sdk = web / ".local"
    out = args.output.resolve()
    if out == REFERENCE or REFERENCE in out.parents:
        raise ValueError("choose an output directory outside the reference tree")
    out.mkdir(exist_ok=True, parents=True)
    os.environ.setdefault("EM_CACHE", str(sdk / "emscripten-cache"))
    os.environ["BINARYEN_CORES"] = "1"
    stem = out / ("compact-" + args.target)
    wasm = stem.with_suffix(".wasm")
    flags = ["-std=c++23", "-Wall", "-Wextra", "-Werror",
             "-I", SOURCE / "include", "-I", SOURCE / "example",
             "-I", web / "libs/config/include", "-I", web / "libs/hash/include",
             "-I", web / "libs/secure/include", "-isystem", args.boost,
             "-O3", "-DNDEBUG", "-fno-exceptions"]
    if args.target == "node":
        compiler = [sdk / "emsdk/upstream/emscripten/em++"]
        flags += ["-sALLOW_MEMORY_GROWTH=1", "-sSTACK_SIZE=1048576",
                  "-sENVIRONMENT=node", "-sEXIT_RUNTIME=1"]
        binary = stem.with_suffix(".js")
        launch = [sdk / "emscripten/node", binary]
        version = ["node", "--version"]
    else:
        compiler = [sdk / "wasi-sdk/bin/clang++", "--target=wasm32-" + args.target]
        flags += ["-Wl,-z,stack-size=1048576"]
        binary = wasm
        launch = [web / "tools/boost" / ("asio-" + args.target) / "run.sh", binary]
        version = ["wasmtime", "--version"]
    print(subprocess.check_output([*compiler, "--version"], text=True).splitlines()[0])
    print(subprocess.check_output(version, text=True).splitlines()[0])
    source = SOURCE / "bench/compact.cpp"
    print("source SHA-256", sha256(source.read_bytes()).hexdigest())
    start = time.monotonic()
    subprocess.run([*compiler, *flags, source, web / "tools/throw_exception.cpp",
                    "-o", binary], check=True)
    print("compile and link seconds", round(time.monotonic() - start, 3))
    sizes(wasm)
    if binary != wasm:
        print("JS bytes", binary.stat().st_size)
    subprocess.run(launch, check=True, stdin=subprocess.DEVNULL, timeout=60)
    print("two-leaf known root checked by all 13 configurations", flush=True)
    if not args.budget:
        return 0
    corpus = stem.with_suffix(".txt")
    with corpus.open("wb") as data:
        subprocess.run([sys.executable, REFERENCE / "controls/compact_fixture.py",
                        args.fixture], stdout=data, check=True)
    report = stem.with_name(stem.name + ("-reverse" if args.reverse else "") + ".csv")
    measure = [*launch, "--measure"]
    if args.reverse:
        measure.append("--reverse")
    timed_out = False
    with corpus.open("rb") as data, report.open("wb") as output:
        start = time.monotonic()
        try:
            subprocess.run(measure, stdin=data, stdout=output, check=True,
                           timeout=args.budget)
        except subprocess.TimeoutExpired:
            timed_out = True
            print("budget exhausted, full measurement incomplete", flush=True)
        print("run seconds", round(time.monotonic() - start, 3))
    if timed_out and not rows(report):
        return 124
    check_measurements(report, args.fixture, timed_out, args.reverse)
    return 124 if timed_out else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("node", "wasip2", "wasip3"))
    parser.add_argument("--webcpp", type=Path)
    parser.add_argument("--boost", type=Path)
    parser.add_argument("--fixture", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--budget", type=int, default=0)
    parser.add_argument("--check", type=Path)
    parser.add_argument("--sizes", type=Path, nargs="+")
    parser.add_argument("--partial", action="store_true")
    parser.add_argument("--reverse", action="store_true", help="run or check reversed layout order")
    args = parser.parse_args()
    if args.sizes:
        for module in args.sizes:
            sizes(module)
        return 0
    if (args.check or args.budget) and not args.fixture:
        parser.error("--fixture is required for measurement and inspection")
    if args.check:
        check_measurements(args.check, args.fixture, args.partial, args.reverse)
        return 0
    if not all((args.webcpp, args.boost, args.output, args.target)) or args.budget < 0:
        parser.error("supply --webcpp, --boost, --target, --output and a nonnegative budget")
    if args.partial:
        parser.error("--partial is only valid with --check")
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
