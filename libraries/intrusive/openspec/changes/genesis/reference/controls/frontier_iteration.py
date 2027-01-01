# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Repeat the forward traversal comparison under work/iteration after the release build."""

import argparse
import csv
from pathlib import Path
from shutil import copyfile
from statistics import median

import frontier_build as build
import frontier_measure as measure

MODELS = ("mask_only", "adjacent")
WORKLOADS = [("walk", n, 100003) for n in (13, 65535, 65537, 4095, 4097, 1, 31)]


def compare(args):
    release = args.work
    work = release / "iteration"
    relative = Path("include/webcpp/intrusive/frontier_iterator.hpp")
    original = (build.ROOT / "source" / relative).read_text()
    # Omit the adjacent-level fast path only in a private include overlay.
    begin = original.index("        // Consecutive occupied levels")
    end = original.index("        auto const lower_mask", begin)
    overlay = work / relative
    overlay.parent.mkdir(parents=True, exist_ok=True)
    overlay.write_text(original[:begin] + original[end:])
    args.work, args.mode, args.only = work, "all", ["alias"]
    build.FLAGS.extend(["-I", work / "include"])
    for compiler, command in build.commands(args):
        build.release(args, compiler, command)
        (work / (compiler + "-alias.so")).replace(work / (compiler + "-mask_only.so"))
        copyfile(release / (compiler + "-alias.so"), work / (compiler + "-adjacent.so"))
    run = argparse.Namespace(work=work, smoke=False, large=7)
    measure.execute(run, MODELS, WORKLOADS)
    return work / "samples.csv"


def report(path):
    with path.open() as source:
        rows = list(csv.DictReader(source))
    if len(rows) != 21 * len(measure.COMPILERS) * len(MODELS) * len(WORKLOADS):
        raise ValueError("Incomplete scan matrix")
    print("compiler leaves", *MODELS, "in median CPU ns per scan")
    for compiler in measure.COMPILERS:
        for op, n, repeats in WORKLOADS:
            values = []
            for model in MODELS:
                series = [row for row in rows if row["compiler"] == compiler
                          and row["model"] == model and row["n"] == str(n)]
                if len(series) != 21:
                    raise ValueError((model, compiler, n))
                for i, row in enumerate(series):
                    order = measure.rotate(MODELS, i).index(model)
                    if (row["operation"], int(row["repeat"]), int(row["round"]),
                        int(row["order"])) != (op, repeats, i, order):
                        raise ValueError(row)
                values.append(round(median(int(r["cpu_ns"]) / repeats for r in series), 2))
            print(compiler, n, *values)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, help="Read existing samples without building")
    for flag in ["work", "webcpp", "boost", "clang", "bearssl"]:
        parser.add_argument(flag, type=Path, nargs="?")
    inputs = parser.parse_args()
    if inputs.report:
        report(inputs.report)
    else:
        for key in ["work", "webcpp", "boost", "clang", "bearssl"]:
            value = getattr(inputs, key)
            if value is None:
                parser.error("Missing " + key)
            setattr(inputs, key, value.absolute())
        report(compare(inputs))
