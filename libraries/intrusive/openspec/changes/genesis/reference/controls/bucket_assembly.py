# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Show direct and selected suffix lookup side by side after checking both."""
import argparse
import itertools
from pathlib import Path
import re
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def body(exe, symbol):
    data = subprocess.check_output(
        ["/usr/bin/objdump", "-d", "-Mintel", "--no-show-raw-insn", "--disassemble=" + symbol, exe],
        text=True)
    code = []
    for line in data.splitlines():
        match = re.match(r"\s*([0-9a-f]+):\s+(.*)", line)
        if match:
            code.append(match[2].strip())
    if not code:
        raise ValueError(f"empty body for {symbol}")
    # Clang can outline the selected specialization and leave only a tail jump.
    if len(code) == 1:
        target = re.fullmatch(r"jmp\s+[0-9a-f]+ <([^>]+)>", code[0])
        if target and target[1] != symbol and "locate" in target[1]:
            code.extend(body(exe, target[1]))
    return code


def summarize(code):
    """Count static instructions. MOV excludes implicit stack traffic and memory compares."""
    ops = [row.split()[0] for row in code]
    calls = [row for row in code if row.startswith("call ")]
    loads = sum(bool(re.match(r"mov\w*\s+[^,]+,.*PTR", row)) for row in code)
    stores = sum(bool(re.match(r"mov\w*\s+[^,]+PTR.*?,", row)) for row in code)
    indirect = sum(not re.match(r"call\s+[0-9a-f]+ ", row) for row in calls)
    return ("instructions", len(code), "branches", sum(op.startswith("j") for op in ops),
            "calls", len(calls), "pushes", ops.count("push"), "indirect_calls", indirect,
            "mov_loads", loads, "mov_stores", stores)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("webcpp", type=Path)
    parser.add_argument("boost", type=Path)
    parser.add_argument("--clang", type=Path)
    args = parser.parse_args()
    compilers = [["g++"]]
    if args.clang:
        compilers.append([args.clang, "--target=x86_64-linux-gnu", "--sysroot=/",
                          "--gcc-toolchain=/usr", "--ld-path=/usr/bin/ld"])
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "bucket_search"
        for compiler in compilers:
            print(subprocess.check_output([compiler[0], "--version"], text=True).splitlines()[0])
            flags = ["-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions"]
            then = time.monotonic()
            subprocess.run([*compiler, *flags, "-isystem", args.boost, "-I", ROOT / "source/include",
                            "-I", args.webcpp / "libs/config/include", ROOT / "controls/bucket_search.cpp",
                            "-o", exe], check=True)
            print(" ".join(flags), "executable bytes", exe.stat().st_size,
                  "compile and link seconds", round(time.monotonic()-then, 3))
            subprocess.run([exe], check=True)
            for suffix in ("linear", "hash"):
                left, right = ["direct_" + suffix, "wrapped_" + suffix]
                pair = body(exe, left), body(exe, right)
                width = max(map(len, pair[0])) + 2
                print(f"{left:<{width}} | {right}")
                for a, b in itertools.zip_longest(*pair, fillvalue=""):
                    print(f"{a:<{width}} | {b}".rstrip())
                for symbol, code in zip((left, right), pair):
                    print(symbol, *summarize(code))


if __name__ == "__main__":
    main()
