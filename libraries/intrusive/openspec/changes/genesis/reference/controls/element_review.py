# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Check the ELM evidence independently of older release and browser runs."""

import argparse
from collections import Counter
from pathlib import Path
import re

import coverage_review
import iterator_comparison
import layout_assembly as asm
import native_coverage as native
from verify import check_coverage, require, rows, sha

LOG = native.ROOT / "evidence/elements"


def scenarios():
    spec = (native.ROOT.parent / "specs/intrusive/spec.md").read_text()
    ids = re.findall(r"^#### Scenario: (ELM-\d+) ", spec, re.M)
    records = rows(LOG / "cases.csv")
    native.verify_names({r["scenario_id"] for r in records}, ids)
    require(len({tuple(r.values()) for r in records}) == len(records), "Repeated scenario mapping")
    for item in records:
        source = (native.ROOT / item["test_file"]).read_text()
        require(re.search(r"\b" + re.escape(item["check"]) + r"\b", source), item)
        require(item["expectation"] and (LOG / item["evidence"]).stat().st_size > 0, item)
    print(len(ids), "ELM scenarios and", len(records), "checks")


def profiles():
    programs = native.inputs() | native.examples()
    require(native.manifest(programs) == (LOG / "inputs.sha256").read_text(), "Stale profiles")
    for tool, prefix in (("gcc", "g++"), ("clang", "clang++")):
        lines = (LOG / (tool + ".log")).read_text().splitlines()
        native.verify_names(set(programs), [s.split()[1] for s in lines
                                            if s.startswith(prefix + " ") and s.endswith(" pass")])
    gcc = rows(LOG / "gcc.csv")
    check_coverage(gcc, native.HEADERS)
    missed = (LOG / "gcc-missing.txt").read_text().splitlines()
    counts = Counter()
    for item in missed:
        path, line, code = item.split(maxsplit=2)
        require((native.HEADERS / path).read_text().splitlines()[int(line) - 1].strip() == code, item)
        counts[path] += 1
    require(len(set(missed)) == len(missed), "Duplicate GCC gap")
    for row in gcc[:-1]:
        require(int(row["lines"]) - int(row["hit"]) == counts[row["header"]], row)
    print(len(programs), "programs per compiler, GCC", gcc[-1]["hit"], "/", gcc[-1]["lines"])

    # A changed coordinate must be reviewed against the exact old and new expressions.
    old = {(r["header"], r["line"] + ":" + r["column"], r["missing"]): r
           for r in rows(coverage_review.RESULTS / "decisions.csv")}
    transitions = {r["id"]: r for r in rows(coverage_review.RESULTS / "transition.csv") if r["after"]}
    audit = []
    for gap in rows(LOG / "gaps.csv"):
        header = gap["header"]
        line, column = gap["current"].split(":")
        decision = old.pop((header, gap["rev012"], gap["missing"]))
        transition = transitions.pop(gap["id"])
        require(transition["after"] == gap["rev012"] and transition["header"] == header
                and transition["missing"] == gap["missing"] and gap["explanation"].strip(), gap)
        current = (native.HEADERS / header).read_text().splitlines()[int(line) - 1].strip()
        require(current == gap["source"] == decision["source"], gap)
        audit.append(dict(decision, line=line, column=column))
    require(not old and not transitions, "Unreviewed prior outcomes")
    measured = rows(LOG / "clang.csv")
    coverage_review.check_audit(measured, audit)
    print("Clang", 2 * len(measured) - len(audit), "/", 2 * len(measured), "source outcomes")


def members():
    # member_review.py independently reconstructs this table from the AST and raw profiles.
    declared = rows(LOG / "members.csv")
    keys = {(r["header"], r["line"]): r for r in declared}
    require(len(keys) == len(declared) > 0, "Repeated or empty inventory")
    tests = set(native.inputs())
    for row in declared:
        assigned = set(row["test_targets"].split())
        require(assigned and assigned <= tests, row)
        require(row["evidence"] in {"negative", "constant", "construction", "executed"}, row)
        require((row["definition"] == "deleted") == (row["evidence"] == "negative"), row)
    gaps = rows(LOG / "prior-gaps.csv")
    for row in gaps:
        current = keys[row["header"], row["line"]]
        require(current["evidence"] == "executed" and current.items() >= row.items(), row)
    require(len(gaps) == len({tuple(r.values()) for r in gaps}) > 0, "Bad prior gap inventory")
    print(len(declared), "declarations", dict(Counter(r["evidence"] for r in declared)),
          "including", len(gaps), "newly exercised bodies")


def assembly(listings):
    previous = (coverage_review.RESULTS / "inputs.sha256").read_text().splitlines()
    before = "".join(s.replace("  source/include/", "  ") + "\n"
                     for s in previous if "  source/include/" in s)
    require((LOG / "before.sha256").read_text() == before, "Incorrect assembly baseline")
    require((LOG / "after.sha256").read_text() == asm.inventory(asm.INCLUDE), "Changed headers")
    data = rows(LOG / "metrics.csv")
    trees = asm.CASES + asm.COLUMNS
    expected = {(v, op) for v in asm.VERSIONS for op in (*trees, "vertex_sum", "target_sum")}
    expected.update((v, "sum_positions") for v in iterator_comparison.CURSORS)
    by_key = {(r["compiler"], r["variant"], r["symbol"]): r for r in data}
    native.verify_names({(c, v, op) for c in asm.COMPILERS for v, op in expected},
                        [(r["compiler"], r["variant"], r["symbol"]) for r in data])
    for key, row in by_key.items():
        require(int(row["local_bytes"]) >= int(row["bytes"]) > 0, row)
        if listings:
            require(sha(listings / ("-".join(key) + ".asm")) == row["all_listings_sha256"], key)
    for compiler in asm.COMPILERS:
        def same(name):
            pair = [by_key[compiler, phase, name] for phase in asm.VERSIONS]
            return pair[0]["all_listings_sha256"] == pair[1]["all_listings_sha256"]

        print(compiler, sum(map(same, trees)), "/", len(trees), "unchanged tree listings,",
              "changed graph listings", [op for op in ("vertex_sum", "target_sum") if not same(op)])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listings", type=Path, help="Original iterator_comparison.py output")
    args = parser.parse_args()
    scenarios()
    profiles()
    members()
    assembly(args.listings)
