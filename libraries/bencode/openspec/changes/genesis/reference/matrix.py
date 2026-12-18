# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Summarize the WebCPP b2 report by target and exception setting (B18)."""

import argparse
import csv
from itertools import product
from pathlib import Path
import re
import sys

SOURCE = Path(__file__).resolve().parent / "source"
PAIRS = tuple(product(("native", "wasip2", "wasip3", "emscripten"), ("on", "off")))


def expected(target, exceptions):
    # Follow the declared program names, examples and standalone include checks.
    test = (SOURCE / "test/Jamfile").read_text()
    example = (SOURCE / "example/Jamfile").read_text()
    headers = SOURCE / "include/webcpp"
    names = set(re.findall(r"^webcpp\.(?:compile-fail|compile|run) (\w+) :", test, re.M))
    if exceptions == "on":
        # B2 emits this forced-off variant only once, even with both modes selected.
        names.discard("config_no_exceptions")
    if target != "native":
        names.difference_update(re.findall(r"^webcpp\.run (\w+) : .* : : native ;", test, re.M))
    examples = re.findall(r"^webcpp\.example (\w+)\.cpp", example, re.M)
    names.update("example/" + name for name in examples)
    names.update("alone-" + "-".join(p.relative_to(headers).with_suffix("").parts)
                 for p in headers.rglob("*.hpp"))
    return {"bencode/" + name for name in names}


def summarize(results):
    if results.keys() - set(PAIRS):
        raise ValueError("Unknown target or exception mode")
    rows = {}
    for pair in PAIRS:
        actual = results.get(pair, {})
        wanted = expected(*pair)
        if extra := actual.keys() - wanted:
            raise ValueError(f"Unexpected tests for {pair}: {sorted(extra)}")
        passed = sum(value == "pass" for value in actual.values())
        outcome = "pass" if passed == len(wanted) and wanted else "unverified"
        if passed != len(actual):
            outcome = "fail"
        rows[pair] = (outcome, passed, len(wanted))
    return rows


def collect(lanes, paths):
    results = {}
    for target, path in paths:
        lane = lanes.read_lane(target, Path(path))
        if not lane.toolset or lanes.target_of(lane.toolset) != target or lane.outside:
            raise ValueError(f"Check target and failures outside tests in {path}")
        for row in lane.rows.values():
            if row.library != "bencode":
                continue
            for build in row.builds:
                disabled = "exception-handling-off" in build.directory.split("/")
                pair = (target, "off" if disabled else "on")
                seen = results.setdefault(pair, {})
                if row.id in seen:
                    raise ValueError(f"Duplicate evidence for {pair} {row.id}")
                seen[row.id] = build.kind
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("superproject", type=Path)
    parser.add_argument("--lane", nargs=2, action="append", metavar=("TARGET", "XML"),
                        required=True)
    parser.add_argument("--require-all", action="store_true")
    args = parser.parse_args()
    sys.path.insert(0, str(args.superproject.resolve() / "tools/report"))
    import lanes

    rows = summarize(collect(lanes, args.lane))
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["target", "exceptions", "verdict", "passed", "applicable"])
    for pair, result in rows.items():
        writer.writerow([*pair, *result])
    return int(any(status == "fail" or (args.require_all and status != "pass")
                   for status, _, _ in rows.values()))


if __name__ == "__main__":
    sys.exit(main())
