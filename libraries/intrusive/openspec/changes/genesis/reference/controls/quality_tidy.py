# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Replay the original twenty QLT clients and two clients with former exemptions."""

import argparse
import concurrent.futures
import csv
import hashlib
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
DIAGNOSTIC = re.compile(r"^(.+?):(\d+):(\d+): (?:warning|error): (.*) \[([^,\]]+)[^\]]*\]$")
UNITS = """bit_vector bucket_tree cache_test compressed_sparse cursor_test dense_test
forest_test frontier frontier_container geometry_test graph_test individual_traits linked_test
mmr_test radix_test radix_tree snapshot_test sparse_test succinct tree_test""".split()
EXTRA = ["algorithm_forest", "multiproof"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def analyzer_path(web):
    return Path(os.environ.get("CLANG_TIDY") or web / ".local/clang-tidy/bin/clang-tidy")


def check_version(banner):
    if not re.search(r"\bLLVM version 24\.", banner):
        raise ValueError(f"Expected clang-tidy from LLVM 24, got {banner!r}")


def analyzer_version(analyzer):
    banner = subprocess.check_output([analyzer, "--version"], text=True).strip()
    check_version(banner)
    return banner


def scan(folder, unit, web, analyzer):
    command = [analyzer, "--config-file=" + str(web / ".clang-tidy"),
               "--header-filter=.*(webcpp/intrusive/|test/support/).*",
               "source/test/" + unit + ".cpp", "--", "--target=x86_64-linux-gnu",
               "--sysroot=/", "--gcc-toolchain=/usr", "-std=c++23", "-fno-exceptions"]
    for path in [ROOT / "source/include", ROOT / "source/example",
                 *(web / "libs" / lib / "include" for lib in ("config", "hash", "secure"))]:
        command.append("-I" + str(path))
    with (folder / (unit + ".cpp.log")).open("wb") as stream:
        step = subprocess.run([*command, "-isystem", os.environ["BOOST_INCLUDE"]], cwd=ROOT,
                              stdout=stream, stderr=subprocess.STDOUT)
    return unit + ".cpp", step.returncode


def write(folder, name, header, rows):
    with (folder / name).open("w") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(header.split())
        writer.writerows(rows)


def collect(folder):
    exits = {}
    for line in (folder / "summary").read_text().splitlines():
        unit, status = line.split()
        if unit in exits:
            raise ValueError(f"Duplicate invocation of {unit}")
        exits[unit] = int(status)
    if set(exits) != {n + ".cpp" for n in UNITS + EXTRA}:
        raise ValueError("Unexpected or absent clients")
    failures = []
    results = []
    for unit, status in sorted(exits.items()):
        log = folder / (unit + ".log")
        detail = log.read_text()
        found = 0
        for line in detail.splitlines():
            if not re.search(r": (warning|error): ", line):
                continue
            match = DIAGNOSTIC.fullmatch(line)
            if not match:
                raise ValueError(line)
            path, number, column, message, rule = match.groups()
            name = Path(path).resolve().relative_to(ROOT)
            failures.append([unit, str(name), number, column, rule, message])
            found += 1
        if status != int(found > 0) or not detail.strip():
            raise ValueError(f"Unexpected status or incomplete diagnostics for {unit}")
        results.append([unit, status, found, digest(ROOT / "source/test" / unit), digest(log)])
    write(folder, "tidy.csv", "unit exit diagnostics source_sha256 log_sha256", results)
    write(folder, "open.csv", "unit source line column check message", failures)
    print(len(results), "invocations,", len(failures), "visible diagnostics")
    return bool(failures)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("-j", type=int, default=2)
    args = parser.parse_args()
    web = Path(os.environ["WEBROOT"]).resolve()
    analyzer = analyzer_path(web).resolve()
    version = analyzer_version(analyzer)
    args.output.mkdir(parents=True)
    (args.output / "analyzer.txt").write_text(f"{version}\nSHA256 {digest(analyzer)}\n")
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        results = list(pool.map(lambda u: scan(args.output, u, web, analyzer),
                                UNITS + EXTRA))
    (args.output / "summary").write_text("".join(f"{u} {s}\n" for u, s in results))
    raise SystemExit(int(collect(args.output)))
