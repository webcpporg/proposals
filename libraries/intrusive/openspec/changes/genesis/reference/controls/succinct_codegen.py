# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare x86-64 unindexed one-word readers with direct C++23 controls."""

import argparse
from itertools import zip_longest
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import time

REFERENCE = Path(__file__).resolve().parents[1]
FLAGS = ("-std=c++23", "-O3", "-DNDEBUG", "-mpopcnt", "-mbmi2", "-fno-exceptions",
         "-fno-rtti", "-ffunction-sections", "-Wall", "-Wextra", "-Werror")
CASES = ("rank", "select", "parent")
DUMP = os.getenv("OBJDUMP", "objdump")
SIZE = os.getenv("SIZE", "size")


def read(*args):
    return subprocess.check_output(args, text=True).strip()


def inspect(obj, name):
    body = read(DUMP, "-d", "--no-show-raw-insn", "-Mintel",
                "--disassemble=" + name, obj)
    if f"<{name}>:" not in body:
        raise ValueError(f"Missing probe {name}")
    code = [line.split(":", 1)[1].strip() for line in body.splitlines()
            if re.match(r"^ *[0-9a-f]+:", line)]
    return [re.sub(r" +<[^>]+>", "", line) for line in code]


def counts(name, code):
    direct = indirect = jumps = loads = stores = stack = saved = 0
    for instruction in code:
        parts = instruction.split(None, 1)
        op = parts[0]
        operands = parts[1] if len(parts) == 2 else ""
        if op == "call":
            if re.match(r"^[0-9a-f]+$", operands):
                direct += 1
            else:
                indirect += 1
        if op.startswith("j"):
            jumps += 1
        if op.startswith("mov") and "[" in operands:
            if "[" in operands.split(",", 1)[0]:
                stores += 1
            else:
                loads += 1
        if op == "sub" and operands.startswith("rsp,0x"):
            stack += int(operands.split(",")[1], 16)
        if op == "push":
            saved += 1
    return (f"| `{name}` | {len(code)} | {direct} | {indirect} | {jumps} | "
            f"{loads} | {stores} | {stack} | {saved} |")


def detail(report, obj):
    report.extend(["Static counts include padding instructions. Branches include jumps.",
                   "Loads and stores count mov-family instructions with a memory operand.",
                   "Stack counts immediate subtractions from RSP. Pushes are separate.",
                   "These local counts exclude callees and cannot measure runtime traffic.",
                   "", "| Entry | Instructions | Calls | Indirect | Jumps | Loads | Stores "
                   "| Stack B | Pushes |", "|---|---:|---:|---:|---:|---:|---:|---:|---:|"])
    calls = []
    for name in [p + c for c in CASES for p in ("direct_", "view_")] + ["static_lookup"]:
        report.append(counts(name, inspect(obj, name)))
        lines = read(DUMP, "-drw", "--no-show-raw-insn", "-Mintel",
                     "--disassemble=" + name, obj)
        for line in lines.splitlines():
            if re.search(r"\bcall\s", line):
                calls.append(name + "  " + line.strip())
    if calls:
        report.extend(["", "Local calls with relocation targets", "", "```text", *calls, "```"])
    report.append("")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    report = ["# Native bit navigation controls", "", "Flags `" + " ".join(FLAGS) + "`",
              "", "The client checks both paths before inspection. The rank and select probes",
              "use a complete 64-bit word. Parent navigation requires a nonroot node",
              "of a valid unary degree sequence stored in 63 bits. Counts are static",
              "instructions in each entry point, including cold branches. Compare any",
              "calls and jumps in context. Counts describe code size and flow.", ""]
    for variable, default in (("GXX", "g++"), ("CLANGXX", "clang++")):
        cc = shlex.split(os.getenv(variable, default))
        flags = [*cc, *FLAGS, "-I", REFERENCE / "source/include", "-I",
                 args.webcpp / "libs/config/include", "-isystem", args.boost]
        with tempfile.TemporaryDirectory() as directory:
            obj = Path(directory) / "reader.o"
            exe = Path(directory) / "reader"
            client = REFERENCE / "controls/succinct_codegen.cpp"
            start = time.monotonic()
            subprocess.run([*flags, "-c", client, "-o", obj], check=True)
            elapsed = time.monotonic() - start
            subprocess.run([*flags, "-DWEBCPP_TEST_DRIVER", client, obj,
                            args.webcpp / "tools/throw_exception.cpp", "-o", exe], check=True)
            subprocess.run([exe], check=True)
            if "elf64-x86-64" not in read(DUMP, "-f", obj):
                raise ValueError("This control requires x86-64 ELF")
            report.extend(["## " + read(*cc, "--version").splitlines()[0], "",
                           f"Control translation unit compiled in {elapsed:.3f} s once.",
                           f"Linked check executable {exe.stat().st_size} bytes.", ""])
            sections = [line for line in read(SIZE, "-A", obj).splitlines()
                        if "rodata" in line or "init_array" in line or ".text." in line]
            report.extend(["Selected object sections in bytes, including any startup entries.",
                           "", "```text", *sections, "```", ""])
            detail(report, obj)
            for case in CASES:
                direct = inspect(obj, "direct_" + case)
                wrapped = inspect(obj, "view_" + case)
                if not direct or not wrapped:
                    raise ValueError("Empty assembly listing")
                report.extend([f"### {case}", "",
                               f"Direct {len(direct)} instructions. "
                               f"View {len(wrapped)} instructions.",
                               "", "```text", f"{'Direct':<48} View"])
                report.extend((f"{left:<48} {right}").rstrip()
                              for left, right in zip_longest(direct, wrapped, fillvalue=""))
                report.extend(["```", ""])
    args.output.write_text("\n".join(report))


if __name__ == "__main__":
    main()
