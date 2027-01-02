# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)


"""Measure static dictionaries without overriding compiler resource limits."""
import argparse
import csv
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import time


def measure(label, command, options, folder, count, duplicate):
    fields = [f"COMMAND_{i:04x}" for i in range(count)]
    if duplicate:
        fields[-1] = fields[0]
    (folder / "commands.inc").write_text("".join(f'"{s}",\n' for s in fields))
    unit = folder / "probe.o"
    exe = folder / "probe"
    source = Path(__file__).with_suffix(".cpp")
    compile_only = [item for item in command if not item.startswith("--ld-path=")]
    start = time.monotonic()
    run = subprocess.run([*compile_only, *options, "-I", folder, "-c", source, "-o", unit],
                         capture_output=True, text=True)
    elapsed = round(time.monotonic() - start, 3)
    prefix = [label, count, elapsed]
    if run.returncode:
        if duplicate and "Static dictionary requires unique keys" in run.stderr:
            return prefix + ["duplicate_rejected", "", "", "", ""]
        if not duplicate and count > 4 and re.search(
                r"evaluation hit maximum step limit|operation count exceeds limit|"
                r"constexpr.*loop iteration count exceeds", run.stderr):
            return prefix + ["evaluation_limit", "", "", "", ""]
        raise RuntimeError(run.stderr[:2400])
    if duplicate:
        raise ValueError("Duplicate command accepted")
    sections = subprocess.check_output(["size", "-A", unit], text=True)
    if re.search(r"^\.(?:init_array|ctors|init)\b", sections, re.M):
        raise ValueError("Dynamic initialization")
    rodata = sum(int(sz) for sz in re.findall(r"^\.rodata\S*\s+(\d+)", sections, re.M))
    if not rodata:
        raise ValueError("No read-only table")
    subprocess.run([*command, unit, "-o", exe], check=True)
    subprocess.run([exe, *fields, "missing"], check=True)
    return prefix + ["run", unit.stat().st_size, rodata, exe.stat().st_size, 0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    flags = ["-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions", "-Wall", "-Wextra", "-Werror",
             "-I", Path(__file__).resolve().parents[1] / "source/include",
             "-I", args.webcpp / "libs/config/include", "-isystem", args.boost]
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        for label, env, default in (("gcc", "GXX", "g++"), ("clang", "CLANGXX", "clang++")):
            command = shlex.split(os.environ.get(env, default))
            rows.append(measure(label, command, flags, Path(tmp), 4, True))
            for count in (4, 16, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384):
                row = measure(label, command, flags, Path(tmp), count, False)
                rows.append(row)
                print(*row, flush=True)
                if row[3] == "evaluation_limit":
                    break
    with args.output.open("w") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["compiler", "keys", "compile_seconds", "outcome", "object_bytes",
                         "rodata_bytes", "executable_bytes", "initializer_sections"])
        writer.writerows(rows)


if __name__ == "__main__":
    main()
