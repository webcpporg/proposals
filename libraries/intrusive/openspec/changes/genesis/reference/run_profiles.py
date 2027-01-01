# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build native clients and check pinned public inputs without network access."""
import argparse
import csv
import hashlib
from pathlib import Path
import runpy
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SRC = HERE / "source"
TEST = SRC / "test" / "interop"


def compiler_flags(webcpp, boost_include, cxx, no_exceptions):
    flags = [cxx, "-std=c++23", "-O2", "-Wall", "-Wextra", "-Werror",
             "-isystem", boost_include, "-I", SRC / "include", "-I", SRC / "example"]
    for name in ("hash", "secure", "config"):
        flags.extend(["-I", webcpp / "libs" / name / "include"])
    flags.append("-fno-exceptions" if no_exceptions else "-fexceptions")
    return flags


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("webcpp", type=Path)
    parser.add_argument("boost_include", type=Path)
    parser.add_argument("fixtures", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--no-exceptions", action="store_true")
    args = parser.parse_args()
    root = args.fixtures.resolve()
    dest = args.output.resolve()
    dest.mkdir(exist_ok=True, parents=True)
    invocations = {
        "sequence": ("run", root),
        "mls": ("main", root / "mls"),
        "forest": ("run", root / "utr/rustreexo/test_values", root / "utr/pytreexo/tests"),
        "sparse": ("run", root / "msm"),
    }
    common = compiler_flags(args.webcpp, args.boost_include, args.cxx, args.no_exceptions)
    if args.no_exceptions:
        common.append(args.webcpp / "tools/throw_exception.cpp")
    records = []
    for name, (entry, *directories) in invocations.items():
        source = TEST / f"{name}.cpp"
        print(name, hashlib.sha256(source.read_bytes()).hexdigest(), flush=True)
        executable = dest / name
        subprocess.run([*common, source, "-o", executable], check=True)
        adapter = runpy.run_path(str(TEST / f"{name}.py"))[entry]
        # Each adapter returns exactly the records checked by the executable,
        # only after all its independent comparisons have succeeded.
        for ordinal, record in enumerate(adapter(executable, *directories), 1):
            digest = hashlib.sha256((record + "\n").encode()).hexdigest()
            action = record.partition(" ")[0] if name != "sparse" else "tree"
            records.append((name, ordinal, action, digest))
        sys.stdout.flush()
    with (dest / "records.csv").open("w", newline="") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(("driver", "ordinal", "action", "record_sha256"))
        writer.writerows(records)


if __name__ == "__main__":
    main()
