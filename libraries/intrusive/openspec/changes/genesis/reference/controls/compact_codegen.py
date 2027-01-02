# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Emit paired native assembly, object summaries and checked measurements.

Run in reference with the same include paths for each compiler. Compile the
probes separately to preserve out-of-line wrapper symbols. The runtime driver
has a different translation unit (same source with a trailing main).
"""

import argparse
import csv
import io
from pathlib import Path
import re
import statistics
import subprocess
import tempfile


NAMES = ["direct_lift", "trait_lift", "direct_replace", "generic_replace"]


def disassembly(obj):
    raw = subprocess.check_output(
        ["objdump", "-dr", "-Mintel", "--no-show-raw-insn", obj], text=True
    )
    functions = {}
    current = None
    for line in raw.splitlines():
        match = re.fullmatch(r"[0-9a-f]+ <(.+)>:", line)
        if match:
            current = match[1]
            functions[current] = []
        elif current is not None and (m := re.match(r"^\s*[a-f0-9]+:\s+(.+)", line)):
            ins = re.sub(r"\s+", " ", m[1].strip())
            if ins.startswith("R_"):
                functions[current][-1] += "  " + ins.split(" ", 1)[-1]
            else:
                functions[current].append(ins)
    return functions


def counts(body):
    calls = [ins for ins in body if ins.startswith("call ")]
    indirect = sum(not re.match(r"call [a-f0-9]+ ", ins) for ins in calls)
    branches = sum(ins.startswith("j") for ins in body)
    stores = sum(bool(re.search(r"^\w+ [^,]*\[", ins)) for ins in body)
    loads = sum(bool(re.search(r"^(?!lea )\w+ [^,]+,.*\[", ins)) for ins in body)
    return (len(body), len(calls), indirect, branches, loads, stores)


def symbol_name(symbol):
    if symbol in NAMES:
        return symbol
    markers = {
        "6manualE": "manual",
        "4liftI": "lift",
        "6digestI": "digest",
        "6branchcl": "branch",
        "4editE": "edit",
        "6reduceE": "reduce",
        "7publishE": "publish",
        "6retireE": "retire",
        "11reconstructE": "reconstruct",
    }
    for marker, name in markers.items():
        if marker in symbol:
            return name
    return None


def stack_frames(path):
    frames = {}
    for row in path.read_text().splitlines():
        fn, size, _ = row.split("\t")
        # GCC emits qualified names, Clang emits linker names.
        name = symbol_name(fn.split(":")[-1])
        if name is None:
            for key in NAMES + ["manual", "lift", "digest", "edit", "reduce", "publish", "retire"]:
                if "::" + key + "(" in fn:
                    name = key
                    break
        if name is not None:
            frames[name] = int(size)
    return frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("label", choices=["gcc", "clang"])
    parser.add_argument("output", type=Path)
    parser.add_argument("compiler", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    source = Path(__file__).with_suffix(".cpp")
    command = [*args.compiler, "-O3", "-DNDEBUG", "-fno-lto"]
    with tempfile.TemporaryDirectory() as path:
        obj = Path(path) / "compact.o"
        exe = Path(path) / "check"
        compile_only = [arg for arg in command if not arg.startswith("--ld-path=")]
        subprocess.run([*compile_only, "-fstack-usage", "-c", source, "-o", obj], check=True)
        subprocess.run([*command, "-DWEBCPP_TEST_COMPACT_DRIVER", source, "-o", exe], check=True)
        samples = subprocess.check_output([exe], text=True)
        data = list(csv.DictReader(io.StringIO(samples)))
        if len(data) != 84 or len({row["check"] for row in data}) != 1:
            raise ValueError("unequal checksums or missing rounds")
        asm = disassembly(obj)
        sizes = {}
        for line in subprocess.check_output(["nm", "-S", obj], text=True).splitlines():
            if len(parts := line.split()) == 4:
                sizes[parts[-1]] = int(parts[1], 16)
        stem = args.output / ("compact-codegen-" + args.label)
        frames = stack_frames(obj.with_suffix(".su"))
        with stem.with_suffix(".csv").open("w") as out:
            writer = csv.writer(out, lineterminator="\n")
            writer.writerow(("operation", "bytes", "instructions", "calls", "indirect_calls",
                             "jumps", "memory_rhs", "memory_lhs", "stack_bytes", "median_ns", "p95_ns",
                             "cpu_median_ns", "cpu_p95_ns"))
            for i, key in enumerate(NAMES):
                series = sorted(float(row["ns_per_call"]) for row in data if int(row["name"]) == i)
                cpu = sorted(float(row["cpu_ns_per_call"]) for row in data if int(row["name"]) == i)
                writer.writerow((key, sizes[key], *counts(asm[key]), frames[key],
                                 statistics.median(series), series[19],
                                 statistics.median(cpu), cpu[19]))
            for symbol, body in asm.items():
                key = symbol_name(symbol)
                if key and key not in NAMES and symbol in sizes:
                    writer.writerow((key, sizes[symbol], *counts(body), frames.get(key, ""),
                                     "", "", "", ""))
        with stem.with_suffix(".md").open("w") as out:
            out.write("# Paired x86-64 probes, " + args.label + "\n\n")
            out.write("Compare the left direct wrapper and right generic wrapper by column. "
                      "Rows reflect instruction order, with no attempt at alignment by control flow. "
                      "The first 24 instructions are shown. Generate the full relocatable "
                      "listing with the control's output directory outside the repository.\n")
            for left, right in (NAMES[:2], NAMES[2:]):
                out.write("\n```text\n" + f"{left:52} | {right}\n")
                for i in range(min(24, max(len(asm[left]), len(asm[right])))):
                    a, b = (asm[name][i] if i < len(asm[name]) else "" for name in (left, right))
                    out.write(f"{a[:52]:52} | {b[:52]}".rstrip() + "\n")
                out.write("```\n")
        stem.with_suffix(".asm").write_text(subprocess.check_output(
            ["objdump", "-dr", "-Mintel", obj], text=True))
        stem.with_suffix(".su").write_text(obj.with_suffix(".su").read_text())
        stem.with_suffix(".samples").write_text(samples)


if __name__ == "__main__":
    main()
