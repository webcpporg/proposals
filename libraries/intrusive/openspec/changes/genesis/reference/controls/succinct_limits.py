# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Exercise the frozen LOUDS implementation using real wasm32 spans."""

import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import time


REFERENCE = Path(__file__).resolve().parents[1]
CLIENT = Path(__file__).with_suffix(".cpp")
INCLUDE = REFERENCE / "source/include"
TARGETS = ("wasip2", "wasip3", "emscripten")
FLAGS = ("-std=c++23", "-O3", "-fno-exceptions", "-DNDEBUG", "-Wall", "-Wextra", "-Werror")


def run(command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True,
                          timeout=610).stdout.strip()


def compile_target(args, target, directory):
    local = args.webcpp / ".local"
    module = directory / (target + ".wasm")
    if target == "emscripten":
        compiler = local / "emsdk/upstream/emscripten/em++"
        launcher = local / "emscripten/node"
        runtime = run([launcher, "--version"])
        options = ["-sENVIRONMENT=node", "-sEXIT_RUNTIME=1"]
        if args.labels:
            options.extend(["-sALLOW_MEMORY_GROWTH=1", "-sMAXIMUM_MEMORY=3GB",
                            "-sABORTING_MALLOC=0"])
        entry = module.with_suffix(".js")
    else:
        compiler = local / "wasi-sdk/bin/clang++"
        launcher = args.webcpp / f"tools/boost/asio-{target}/run.sh"
        runtime = run(["wasmtime", "--version"])
        options = ["--target=wasm32-" + target, "-Wl,--strip-debug"]
        entry = module
    print(target, run([compiler, "--version"]).splitlines()[0], runtime, flush=True)
    print("flags", *FLAGS, *options, flush=True)
    run([compiler, *FLAGS, *options, "-I", INCLUDE, "-I", args.webcpp / "libs/config/include",
         "-isystem", args.boost, CLIENT, args.webcpp / "tools/throw_exception.cpp", "-o", entry])
    print(target, "module_bytes", module.stat().st_size, flush=True)
    return [launcher, entry]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--targets", nargs="+", choices=TARGETS, default=TARGETS)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--plain", action="store_true",
                       help="Also size over two billion logical edges per target.")
    modes.add_argument("--labels", action="store_true",
                       help="Only run the separate large-allocation binding check.")
    args = parser.parse_args()
    if len(set(args.targets)) != len(args.targets):
        parser.error("Select each target once.")
    args.webcpp = args.webcpp.resolve()
    os.environ.setdefault("EM_CACHE", str(args.webcpp / ".local/emscripten-cache"))
    for source in (CLIENT, INCLUDE / "webcpp/intrusive/succinct.hpp",
                   INCLUDE / "webcpp/intrusive/bit_vector.hpp"):
        print("sha256", hashlib.sha256(source.read_bytes()).hexdigest(),
              source.relative_to(REFERENCE), flush=True)

    cases = {(): ["SUC-005-L1", "SUC-005-L2", "SUC-005-L5"]}
    if args.plain:
        cases["--plain",] = ["SUC-005-L3"]
    if args.labels:
        cases = {("--labels",): ["SUC-005-L4"]}
    with tempfile.TemporaryDirectory() as temporary:
        jobs = {target: compile_target(args, target, Path(temporary)) for target in args.targets}
        for options, expected in cases.items():
            for target, launch in jobs.items():
                print(target, *(options or ("compact",)), flush=True)
                started = time.monotonic()
                lines = run([*launch, *options]).splitlines()
                if [line.split()[0] for line in lines] != expected:
                    raise ValueError(f"{target}: unexpected markers {lines!r}")
                print(*lines, sep="\n")
                print(f"{target} pass elapsed_seconds={time.monotonic()-started:.3f}", flush=True)


if __name__ == "__main__":
    main()
