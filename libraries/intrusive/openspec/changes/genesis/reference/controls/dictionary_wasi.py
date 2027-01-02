# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)


"""Replay the Node dictionary experiment with either WASI component toolchain."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import time

from dictionary_bench import SOURCE, measure
from dictionary_check import read_rows
from dictionary_node import version


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--target", choices=("wasip2", "wasip3"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    driver = args.webcpp / ".local/wasi-sdk/bin/clang++"
    launcher = args.webcpp / "tools/boost" / ("asio-" + args.target) / "run.sh"
    flags = ["--target=wasm32-" + args.target, "-std=c++23", "-O3", "-DNDEBUG",
             "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-Wl,--strip-debug",
             "-Wl,-z,stack-size=1048576"]
    print(version(driver), version("wasmtime"), flush=True)
    print(*flags, flush=True)
    args.methods = ["radix_index", "radix_aos", "radix_soa", "burst128",
                    "ordered128", "hat128", "dense128"]
    args.sizes = [10_000]
    args.extra = args.sweep = args.succinct = False
    args.external = None
    args.repeats = 5
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        exe = work / "dictionary.wasm"
        start = time.monotonic()
        subprocess.run([driver, *flags, "-I", SOURCE / "include",
                        "-I", args.webcpp / "libs/config/include", "-isystem", args.boost,
                        SOURCE / "bench/dictionary.cpp", args.webcpp / "tools/throw_exception.cpp",
                        "-o", exe], check=True)
        print("Compile and link seconds", round(time.monotonic() - start, 3))
        print("Module bytes", exe.stat().st_size)
        subprocess.run([launcher, exe], check=True)
        print("No-argument dictionary smoke passed", flush=True)
        fixtures = work / "fixtures"
        fixtures.mkdir()
        result = work / "report.csv"
        with result.open("w", newline="") as stream:
            measure(args, fixtures, exe, stream, [launcher, "--dir", fixtures])
        print("Verified rows", len(read_rows(result, args.target)))
        args.output.write_bytes(result.read_bytes())


if __name__ == "__main__":
    main()
