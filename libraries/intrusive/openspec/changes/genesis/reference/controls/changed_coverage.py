# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Attribute gcov lines to the operational trait change and a separate client."""

import argparse
import csv
from difflib import SequenceMatcher
import gzip
import json
from pathlib import Path
import sys

from layout_assembly import BASELINE, INCLUDE, ROOT, digest, inventory, require


def changes(old):
    require(digest(inventory(old).encode()) == BASELINE, "Unexpected baseline")
    for path in sorted(INCLUDE.rglob("*.hpp")):
        previous = old / path.relative_to(INCLUDE)
        before = previous.read_text().splitlines() if previous.exists() else []
        after = path.read_text().splitlines()
        if before != after:
            for tag, _, _, begin, end in SequenceMatcher(None, before, after,
                                                         autojunk=False).get_opcodes():
                if tag in ("insert", "replace"):
                    for index in range(begin, end):
                        yield path, index + 1


def counts(notes):
    result = {}
    for path in notes:
        with gzip.open(path) as stream:
            data = json.load(stream)
        base = Path(data["current_working_directory"])
        for entry in data["files"]:
            header = (base / entry["file"]).resolve()
            if not header.is_relative_to(INCLUDE):
                continue
            for line in entry["lines"]:
                key = header, line["line_number"]
                result[key] = result.get(key, 0) + line["count"]
    require(result, "Missing gcov inputs for the library")
    return result


def report(old, directory, consumer):
    units = counts(p for p in sorted(directory.glob("*.gcov.json.gz"))
                   if not p.name.startswith("client-"))
    extra = counts([consumer])
    with (ROOT / "evidence/gcov.csv").open() as stream:
        for row in csv.DictReader(stream):
            if row["header"] == "total":
                continue
            header = INCLUDE / "webcpp" / row["header"]
            hits = [count > 0 for (path, _), count in units.items() if path == header]
            require((len(hits), sum(hits)) == (int(row["lines"]), int(row["hit"])),
                    f"Different unit totals for {header}")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["header", "line", "unit_count", "consumer_count"])
    for key in changes(old):
        if key in units or key in extra:
            writer.writerow([key[0].relative_to(INCLUDE), key[1], units.get(key, ""),
                             extra.get(key, "")])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("previous_include", type=Path)
    parser.add_argument("gcov_directory", type=Path)
    parser.add_argument("matrix_json", type=Path)
    args = parser.parse_args()
    report(args.previous_include, args.gcov_directory, args.matrix_json)
