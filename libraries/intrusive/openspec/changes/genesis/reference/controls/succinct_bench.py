# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compile and check the two native bit and suffix controls, then measure them."""

import argparse
import csv
import io
import os
from pathlib import Path
import platform
import shlex
import subprocess
import tempfile
import time

REFERENCE = Path(__file__).resolve().parents[1]
CLIENT = REFERENCE / "source/bench/succinct.cpp"
FLAGS = ("-std=c++23", "-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Werror")
BIT_LAYOUTS = {"scan", "rank", "sample"}
TRIE_LAYOUTS = {"plain_short", "tail_short", "plain_long", "tail_long"}


def output(args):
    return subprocess.check_output(args, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    all_rows = []
    machine = platform.machine()
    if Path("/proc/cpuinfo").exists():
        machine = next((line.split(":", 1)[1].strip()
                        for line in Path("/proc/cpuinfo").read_text().splitlines()
                        if line.startswith("model name")), machine)
    expected = {(layout, op) for layout in BIT_LAYOUTS for op in ("rank1", "select1")}
    expected.update({("rank", "index"), ("sample", "index")})
    expected.update({(layout, op) for layout in TRIE_LAYOUTS
                     for op in ("build", "hit", "miss", "reverse", "walk")})
    for variable, default in (("GXX", "g++"), ("CLANGXX", "clang++")):
        cc = shlex.split(os.getenv(variable, default))
        compiler = output([*cc, "--version"]).splitlines()[0]
        target = output([*cc, "-dumpmachine"])
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / "bench"
            start = time.monotonic()
            subprocess.run([*cc, *FLAGS, "-I", REFERENCE / "source/include", "-I",
                            args.webcpp / "libs/config/include", "-isystem", args.boost,
                            CLIENT, "-o", exe], check=True)
            elapsed = time.monotonic() - start
            subprocess.run([exe], check=True)
            reader = csv.DictReader(io.StringIO(output([exe, "--measure"])))
            pending = expected.copy()
            for row in reader:
                pending.remove((row["layout"], row["operation"]))
                if (int(row["samples"]) != 21 or
                        not 0 < float(row["median_ns"]) <= float(row["p95_ns"])):
                    raise ValueError(row)
                all_rows.append(dict(compiler=compiler, target=target, cpu=machine,
                                     flags=" ".join(FLAGS), binary_bytes=exe.stat().st_size,
                                     compile_seconds=f"{elapsed:.3f}", **row))
            if pending:
                raise ValueError(pending)
    with args.output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, list(all_rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(all_rows)


if __name__ == "__main__":
    main()
