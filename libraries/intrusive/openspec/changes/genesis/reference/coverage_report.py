# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Summarize gcov 14 --json-format --branch-counts --branch-probabilities."""
import csv
import gzip
import json
from collections import defaultdict
from pathlib import Path
import sys

base = Path(__file__).resolve().parent / "source"
if sys.argv[2:] == ["--examples"]:
    headers = {p.resolve(): p.relative_to(base / "example").as_posix()
               for p in (base / "example").glob("intrusive/examples/*/*.hpp")}
elif not sys.argv[2:]:
    headers = {p.resolve(): p.relative_to(base / "include/webcpp").as_posix()
               for p in (base / "include/webcpp").rglob("*.hpp")}
else:
    sys.exit("usage: coverage_report.py NOTES [--examples]")
counts = defaultdict(lambda: [set(), set(), set(), set(), set(), set()])
notes = sorted(Path(sys.argv[1]).glob("*.gcov.json.gz"))
if not notes:
    sys.exit("No coverage input")
for note in notes:
    with gzip.open(note) as data:
        for record in json.load(data)["files"]:
            filename = Path(record["file"]).resolve()
            if filename not in headers:
                continue
            lines, hits, functions, calls, branches, taken = counts[headers[filename]]
            for function in record["functions"]:
                name = function["name"]
                functions.add(name)
                if function["execution_count"]:
                    calls.add(name)
            for line in record["lines"]:
                point = line["line_number"]
                lines.add(point)
                if line["count"]:
                    hits.add(point)
                for idx, branch in enumerate(line["branches"]):
                    key = (point, line.get("function_name"), idx,
                           branch["source_block_id"], branch["destination_block_id"])
                    branches.add(key)
                    if branch["count"]:
                        taken.add(key)
out = csv.writer(sys.stdout, lineterminator="\n")
out.writerow(["header", "lines", "hit", "functions", "called", "arcs", "taken"])
total = [0] * 6
for header in sorted(headers.values()):
    row = list(map(len, counts[header]))
    total = [a+b for a, b in zip(total, row)]
    out.writerow([header, *row])
if not all(total):
    sys.exit("Missing observations")
out.writerow(["total", *total])
