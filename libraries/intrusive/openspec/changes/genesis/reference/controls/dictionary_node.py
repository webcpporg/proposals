# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build or run the unchanged dictionary control on wasm32 under Node."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import time

from dictionary_bench import SOURCE, measure

FLAGS = ["-std=c++23", "-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Werror",
         "-fno-exceptions", "-sENVIRONMENT=node", "-sNODERAWFS=1",
         "-sINITIAL_MEMORY=33554432", "-sEXIT_RUNTIME=1"]


def version(command):
    return subprocess.check_output([command, "--version"], text=True).splitlines()[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--driver", type=Path, required=True)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--module", type=Path, required=True)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.output is None:
        print(version(args.driver))
        print(" ".join(FLAGS))
        start = time.monotonic()
        subprocess.run([args.driver, *FLAGS, "-I", SOURCE / "include",
                        "-I", args.webcpp / "libs/config/include", "-isystem", args.boost,
                        SOURCE / "bench/dictionary.cpp", args.webcpp / "tools/throw_exception.cpp",
                        "-o", args.module], check=True)
        print("Compile and link seconds", round(time.monotonic() - start, 3))
        print("Module bytes", args.module.with_suffix(".wasm").stat().st_size)
        print("JavaScript bytes", args.module.stat().st_size)
    print("Node", version(args.node))
    subprocess.run([args.node, args.module], check=True)
    print("No-argument dictionary smoke passed")
    if args.output is None:
        return
    args.methods = ["radix_index", "radix_aos", "radix_soa", "burst128",
                    "ordered128", "hat128", "dense128"]
    args.sizes = [10_000]
    args.extra = args.sweep = args.succinct = False
    args.external = None
    args.repeats = 5
    with tempfile.TemporaryDirectory() as tmp:
        with args.output.open("w", newline="") as output:
            measure(args, Path(tmp), args.module, output, [args.node])


if __name__ == "__main__":
    main()
