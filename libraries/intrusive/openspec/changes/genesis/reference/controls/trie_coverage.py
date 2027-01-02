# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare the GCC 14 unit coverage with the pre-experiment header inventory."""
import argparse
import csv
import difflib
import gzip
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "source/include"
BASELINE = "1f402d7d9cf6bc1fc2c8f8278144e177a32e51c2bd353f242ad980395ad5f4d2"


def fingerprint(folder):
    digest = hashlib.sha256()
    for path in sorted(folder.rglob("*.hpp")):
        digest.update(path.relative_to(folder).as_posix().encode() + b"\0")
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def additions(before, after):
    matches = difflib.SequenceMatcher(None, before, after, autojunk=False)
    return {i + 1 for tag, _, _, start, end in matches.get_opcodes()
            if tag in ("insert", "replace") for i in range(start, end)}


class Counters:
    def __init__(self, changed):
        self.changed = changed
        self.lines = set()
        self.branches = set()
        self.functions = set()
        self.covered = set()
        self.taken = set()
        self.called = set()

    def observe(self, entry):
        for function in entry["functions"]:
            if function["start_line"] in self.changed:
                self.functions.add(function["name"])
                if function["execution_count"]:
                    self.called.add(function["name"])
        for line in entry["lines"]:
            number = line["line_number"]
            if number not in self.changed:
                continue
            self.lines.add(number)
            if line["count"]:
                self.covered.add(number)
            for offset, branch in enumerate(line["branches"]):
                identity = (number, line.get("function_name"), offset,
                            branch["source_block_id"], branch["destination_block_id"])
                self.branches.add(identity)
                if branch["count"]:
                    self.taken.add(identity)

    def result(self):
        return tuple(map(len, (self.lines, self.covered, self.functions, self.called,
                               self.branches, self.taken)))


def run(baseline, notes):
    if fingerprint(baseline) != BASELINE:
        raise ValueError("Different header baseline")
    counts = {}
    for path in sorted(INCLUDE.rglob("*.hpp")):
        old = baseline / path.relative_to(INCLUDE)
        before = old.read_text().splitlines() if old.exists() else []
        after = path.read_text().splitlines()
        if before != after:
            counts[path.resolve()] = Counters(additions(before, after))
    files = [p for p in notes.glob("*.gcov.json.gz") if not p.name.startswith("client-")]
    for note in files:
        with gzip.open(note) as stream:
            data = json.load(stream)
        working = Path(data["current_working_directory"])
        for entry in data["files"]:
            path = (working / entry["file"]).resolve()
            if path in counts:
                counts[path].observe(entry)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["header", "lines", "hit", "functions", "called", "arcs", "taken", "missed_lines"])
    totals = [0] * 6
    for path, counters in counts.items():
        row = counters.result()
        missed = " ".join(map(str, sorted(counters.lines - counters.covered)))
        writer.writerow([path.relative_to(INCLUDE), *row, missed])
        totals = [a + b for a, b in zip(row, totals, strict=True)]
    if not all(totals):
        raise ValueError("No trie observations")
    writer.writerow(["total", *totals, ""])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("notes", type=Path)
    run(**vars(parser.parse_args()))
