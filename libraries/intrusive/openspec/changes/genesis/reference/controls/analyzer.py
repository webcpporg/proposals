# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Run and verify the ANA matrix using the WebCPP analyzer."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import itertools
import os
from pathlib import Path
import re
import subprocess

from quality_tidy import ROOT, analyzer_version, check_version, digest, write

SOURCE = ROOT / "source"
AGGREGATE = "aggregate.cpp"
FLAGS = ["--target=x86_64-linux-gnu", "--sysroot=/", "--gcc-toolchain=/usr",
         "-std=c++23", "-Wall", "-Wextra", "-Werror"]
MODES = {"on": "-fexceptions", "off": "-fno-exceptions"}


def cases(units):
    return list(itertools.product(MODES, sorted(units)))


def check_cases(units, records):
    expected = set(cases(units))
    found = set()
    for mode, unit, status, count in records:
        case = mode, unit
        if case in found or case not in expected or status or count:
            raise ValueError(f"Duplicate, unknown or failed analysis of {case}: {status}, {count}")
        found.add(case)
    if not expected or found != expected:
        raise ValueError(f"Empty or incomplete matrix, missing {sorted(expected - found)}")


def check_inputs(before, after):
    if before != after:
        raise ValueError("Analysis input or log changed")


def diagnostics(text):
    return len(re.findall(r"^(?:.*?: )?(?:warning|(?:fatal )?error):", text, flags=re.M))


def check_log(text, name):
    if not text.strip() or diagnostics(text):
        raise ValueError(f"Empty or failing diagnostic log for {name}")


def manifest(web):
    files = {p.relative_to(ROOT).as_posix(): p for p in SOURCE.rglob("*")
             if p.suffix in {".hpp", ".cpp"}}
    files["webcpp/.clang-tidy"] = web / ".clang-tidy"
    files["webcpp/libs/hash/include/webcpp/hash/error.hpp"] = (
        web / "libs/hash/include/webcpp/hash/error.hpp")
    files["controls/analyzer.py"] = Path(__file__)
    files["controls/quality_tidy.py"] = ROOT / "controls/quality_tidy.py"
    return "".join(f"{digest(path)}  {name}\n" for name, path in sorted(files.items()))


def inventory():
    units = {p.relative_to(SOURCE).as_posix() for p in SOURCE.rglob("*.cpp")}
    include = SOURCE / "include"
    headers = sorted(p.relative_to(include).as_posix() for p in include.rglob("*.hpp"))
    if not headers or not units or AGGREGATE in units:
        raise ValueError("Empty or ambiguous source inventory")
    notice = """// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

"""
    return units | {AGGREGATE}, notice + "".join(f"#include <{name}>\n" for name in headers)


def log_path(folder, mode, name):
    return folder / mode / (name + ".log")


def verify(folder, web, *, raw):
    units, aggregate = inventory()
    check_version((folder / "analyzer.txt").read_text())
    check_inputs(manifest(web), (folder / "inputs.sha256").read_text())
    check_inputs(aggregate, (folder / AGGREGATE).read_text())
    with (folder / "matrix.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    check_cases(units, [(r["exceptions"], r["unit"], int(r["exit"]), int(r["diagnostics"]))
                        for r in rows])
    for row in rows:
        if not re.fullmatch("[0-9a-f]{64}", row["log_sha256"]):
            raise ValueError(f"Missing log digest for {row['unit']}")
        if raw:
            log = log_path(folder, row["exceptions"], row["unit"])
            check_inputs(row["log_sha256"], digest(log))
            check_log(log.read_text(), row["unit"])
    print(f"{len(units)-1} sources, {aggregate.count('#include')} public headers, "
          f"{len(rows)} invocations, both exception modes, no visible diagnostics")


def run(folder, web, analyzer, jobs):
    units, aggregate = inventory()
    version = analyzer_version(analyzer)
    folder.mkdir(parents=True)
    (folder / AGGREGATE).write_text(aggregate)
    (folder / "inputs.sha256").write_text(manifest(web))
    config = web / ".clang-tidy"
    # Extend the project's own filter to the uninstalled Genesis source directory.
    config_text = config.read_text()
    match = re.search(r"^HeaderFilterRegex: '(.+)'$", config_text, re.M)
    if not match or not re.search(r"^WarningsAsErrors: '[*]'$", config_text, re.M):
        raise ValueError("Review the project header filter and warning policy")
    pattern = match[1] + "|(^|/)source/(test|example|bench)/"
    common = [str(analyzer), "--config-file=" + str(config), "--header-filter=" + pattern]
    includes = [SOURCE / "include", SOURCE / "example",
                *(web / "libs" / lib / "include" for lib in ("config", "hash", "secure"))]
    options = [*FLAGS, *("-I" + str(p) for p in includes), "-isystem", os.environ["BOOST_INCLUDE"]]
    (folder / "analyzer.txt").write_text(
        f"{version}\nSHA256 {digest(analyzer)}\nHeaderFilterRegex {pattern}\n"
        + " ".join(FLAGS) + "\n" + " ".join(MODES.values()) + " (separate runs)\n")

    def scan(case):
        mode, name = case
        path = (folder if name == AGGREGATE else SOURCE) / name
        log = log_path(folder, mode, name)
        log.parent.mkdir(exist_ok=True, parents=True)
        with log.open("wb") as output:
            result = subprocess.run([*common, path, "--", *options, MODES[mode]],
                                    stdout=output, stderr=subprocess.STDOUT, cwd=ROOT)
        count = diagnostics(log.read_text())
        print(mode, name, result.returncode, count, flush=True)
        return mode, name, result.returncode, count, digest(log)

    with ThreadPoolExecutor(jobs) as pool:
        rows = list(pool.map(scan, cases(units)))
    write(folder, "matrix.csv", "exceptions unit exit diagnostics log_sha256", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("-j", type=int, default=2)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--analyzer", type=Path)
    action.add_argument("--verify", action="store_true", help="verify a replay including raw logs")
    action.add_argument("--receipts", action="store_true",
                        help="check committed matrix and inputs only")
    args = parser.parse_args()
    project = Path(os.environ["WEBROOT"]).resolve()
    output = args.folder.resolve()
    if args.analyzer:
        run(output, project, args.analyzer.resolve(), args.j)
    verify(output, project, raw=not args.receipts)
