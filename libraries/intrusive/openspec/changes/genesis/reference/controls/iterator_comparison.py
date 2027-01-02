# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)


"""ELM. Compare dense cursor policies and replay the graph and tree clients."""

import argparse
import csv
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import layout_assembly as asm

CURSORS = ("original", "plain", "tagged", "projected")


def build(compiler, work, args, linker, web, unit, choice):
    source = asm.ROOT / "controls" / (unit + ".cpp")
    obj = work / "probe.o"
    exe = work / "probe"
    cursor = "original" if choice in asm.VERSIONS else choice
    extra = ["-DWEBCPP_TEST_CURSOR=" + cursor] if unit == "iterator_comparison" else []
    driver = ["-DWEBCPP_TEST_DRIVER", source] if unit == "layout_assembly" else []
    subprocess.run([*args, *extra, "-c", source, "-o", obj], check=True)
    shim = [web / "tools/throw_exception.cpp"] if "-fno-exceptions" in args else []
    subprocess.run([*args, *linker, *driver, obj, *shim,
                    "-o", exe], check=True)
    result = asm.run([exe])
    listing = asm.run([os.getenv("OBJDUMP", "objdump"), "-drw", "-Mintel", obj])
    return f"{compiler} {unit} {choice} {result}", asm.bodies(listing)


def record(out, compiler, choice, sections, name):
    local = asm.reachable(sections, name)
    listing = "\n".join(sections[k] for k in local)
    (out / f"{compiler}-{choice}-{name}.asm").write_text(listing)
    total = sum(asm.analyze(sections[k], k)[0] for k in local)
    return [compiler, choice, name, *asm.analyze(sections[name], name),
            len(local), total, asm.digest(listing.encode())]


def compare(out, before, exceptions=False):
    web = Path(os.environ["WEBROOT"]).resolve()
    paths = {"after": asm.INCLUDE}
    if before:
        paths = {"before": before.resolve(), **paths}
        asm.require((before / "webcpp/intrusive.hpp").is_file(), "Expected an include directory")
        asm.require(asm.inventory(before) != asm.inventory(asm.INCLUDE), "Identical baselines")
    out.mkdir(parents=True)
    for choice, inc in paths.items():
        (out / f"{choice}.sha256").write_text(asm.inventory(inc))
    groups = [
        ("iterator_comparison", ("sum_positions",), (*paths, *CURSORS[1:])),
        ("graph_iterators", ("vertex_sum", "target_sum"), paths),
        ("layout_assembly", asm.CASES + asm.COLUMNS, paths),
    ]
    flags = [*asm.FLAGS, "-fno-lto"]
    if exceptions:
        flags.remove("-fno-exceptions")
        flags.append("-fexceptions")
    with (out / "metrics.csv").open("w") as stream, (out / "runs.log").open("w") as log, \
            TemporaryDirectory() as tmp:
        print(" ".join(flags), file=log)
        print(asm.run([os.getenv("OBJDUMP", "objdump"), "--version"]).splitlines()[0], file=log)
        rows = csv.writer(stream, lineterminator="\n")
        rows.writerow(("compiler", "variant", "symbol", "bytes", "instructions", "calls",
                       "jumps", "branches", "relocations", "sha256", "listing_sha256",
                       "local_bodies", "local_bytes", "all_listings_sha256"))
        for compiler in asm.COMPILERS:
            cc = ["g++"] if compiler == "gcc" else [
                "clang++", "--target=x86_64-linux-gnu", "--sysroot=/", "--gcc-toolchain=/usr"]
            link = [] if compiler == "gcc" else ["--ld-path=/usr/bin/ld"]
            print(asm.run([*cc, "--version"]).splitlines()[0], file=log)
            for unit, names, choices in groups:
                for choice in choices:
                    inc = paths.get(choice, asm.INCLUDE)
                    args = [*cc, *flags, "-I", inc, "-I", web / "libs/config/include",
                            "-isystem", os.environ["BOOST_INCLUDE"]]
                    report, sections = build(compiler, Path(tmp), args, link, web, unit, choice)
                    print(report, file=log, flush=True)
                    for name in names:
                        rows.writerow(record(out, compiler, choice, sections, name))
    for choice, inc in paths.items():
        asm.require((out / f"{choice}.sha256").read_text() == asm.inventory(inc),
                    "Headers changed during comparison")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--before", type=Path, help="Saved source/include from the earlier build")
    parser.add_argument("--exceptions", action="store_true", help="Enable native exceptions")
    options = parser.parse_args()
    compare(options.output, options.before, options.exceptions)
