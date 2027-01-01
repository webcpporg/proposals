# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check inventory identities and links offline. This does not run C++ tests."""

import argparse
import csv
import hashlib
import re
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent


def check(valid, message):
    if not valid:
        raise SystemExit(f"inventory error: {message}")


def read(path):
    with path.open(encoding="utf-8", newline="") as inputs:
        return list(csv.DictReader(inputs))


def ids(prefix, count, width=2):
    return [f"{prefix}-{number:0{width}}" for number in range(1, count + 1)]


def inventory(filename, expected, field, choices):
    records = read(HERE / filename)
    check([r["id"] for r in records] == expected, f"{filename} missing, repeated or reordered ID")
    for row in records:
        code = row["id"]
        check(row[field] in choices.split(), f"{code} unclassified")
        for key, value in row.items():
            if key != "target_digest":
                check(key and value and value.strip(), f"{code} missing {key}")
            if key in ("candidate_file", "candidate_example", "related_test") and value != "-":
                check(value.startswith("source/") and (HERE / value).is_file(), f"{code} {value}")
        exempt = row[field] in ("outside", "deferred")
        check(exempt or row["related_test"] != "-", f"{code} missing test link")
    print(filename, len(records), dict(Counter(r[field] for r in records)))
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--symbols", type=Path, help="historical symbols.csv")
    parser.add_argument("--fixtures", type=Path, help="independent example inputs")
    args = parser.parse_args()
    symbols = inventory("migration.csv", ids("HST", 315, 3), "disposition",
                        "mapped compose partial adapter deferred")
    demos = inventory("legacy-examples.csv", ids("EX", 21), "disposition",
                      "related test-only deferred")
    inventory("specialization.csv", ids("STR", 21) + ids("NET", 10), "form",
              "type view adapter evaluated outside")
    check(len({r["topic"] for r in demos}) == len(demos), "duplicate example")
    old = []
    for row in symbols:
        code = row["id"]
        old.append([row[k] for k in ("legacy_header", "kind", "legacy_symbol", "line",
                                    "target_digest")])
        if row["disposition"] == "deferred":
            check(row["candidate_symbol"] == row["candidate_file"] == "-", code)
        else:
            text = (HERE / row["candidate_file"]).read_text(encoding="utf-8")
            for part in row["candidate_symbol"].split("::"):
                check(part != "-" and part in text, f"{code} missing token {part}")
    check(len({tuple(r[:4]) for r in old}) == len(old), "duplicate declaration")
    if args.symbols:
        supplied = []
        for entry in read(args.symbols):
            header, kind, name, line, targets = entry.values()
            supplied.append([Path(header).name, kind, name, line,
                             hashlib.sha256(targets.encode()).hexdigest()])
        check(old == supplied, "symbol inventory drift")
    if args.fixtures:
        by_digest = {hashlib.sha256(p.read_bytes()).hexdigest(): p
                     for p in args.fixtures.glob("*.cpp")}
        for row in demos:
            path = by_digest.get(row["source_sha256"])
            check(path is not None, row["id"])
            output = path.with_suffix(".expected").read_bytes()
            check(hashlib.sha256(output).hexdigest() == row["expected_sha256"],
                  f"fixture drift for {row['id']}")


if __name__ == "__main__":
    main()
