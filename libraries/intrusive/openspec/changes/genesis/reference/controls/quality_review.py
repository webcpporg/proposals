# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Check QLT evidence without turning open diagnostic reports into successful runs."""

import argparse
from collections import Counter
from pathlib import Path
import re

import coverage_review
import iterator_comparison
import layout_assembly as asm
import member_review
import native_coverage as native
import quality_tidy
from verify import check_coverage, require, rows, sha

ROOT = native.ROOT
PREVIOUS = ROOT / "evidence/elements"
LOG = ROOT / "evidence/quality"


def cases():
    spec = (ROOT.parent / "specs/intrusive/spec.md").read_text()
    identifiers = re.findall(r"^#### Scenario: (QLT-\d+) ", spec, re.M)
    table = rows(LOG / "cases.csv")
    native.verify_names({r["scenario_id"] for r in table}, identifiers)
    for row in table:
        require(row["check"] in (ROOT / row["test_file"]).read_text(), row)
        require((LOG / row["evidence"]).stat().st_size > 0, row)


def same_analyzer(focused, matrix):
    """Require both recorded runs to use the same LLVM 24 executable."""
    binaries = set()
    for record in (focused, matrix):
        quality_tidy.check_version(record)
        hashes = re.findall(r"^SHA256 ([0-9a-f]{64})$", record, re.M)
        require(len(hashes) == 1, "Expected one analyzer digest")
        binaries.add(hashes[0])
    require(len(binaries) == 1, "Focused and full runs used different analyzers")


def diagnostics():
    same_analyzer((LOG / "analyzer.txt").read_text(),
                  (ROOT / "evidence/analyzer/analyzer.txt").read_text())
    old, ledger = rows(PREVIOUS / "tidy.csv"), rows(LOG / "diagnostics.csv")
    require(len(old) == len(ledger) and old, "Incomplete diagnostic register")
    for number, (original, entry) in enumerate(zip(old, ledger, strict=True), 1):
        require(entry.items() >= original.items() and entry["change"].strip(), entry)
        require(entry["id"] == f"QLT-D{number:03}" and entry["outcome"] == "absent on replay", entry)
    current, unresolved = rows(LOG / "tidy.csv"), rows(LOG / "open.csv")
    names = {f"{unit}.cpp" for unit in quality_tidy.UNITS + quality_tidy.EXTRA}
    native.verify_names(names, [row["unit"] for row in current])
    counts = Counter(r["unit"] for r in unresolved)
    require(counts.keys() <= names, "Diagnostics outside the scan")
    for item in current:
        unit = item["unit"]
        require(sha(ROOT / "source/test" / unit) == item["source_sha256"], unit)
        require(int(item["diagnostics"]) == counts[unit], unit)
        require(int(item["exit"]) == int(bool(counts[unit])), unit)
    for item in unresolved:
        require(not any(r["source"] == item["source"] and r["check"] == item["check"]
                        for r in old), "Recheck disposition of a recurring rule")
        text = (ROOT / item["source"]).read_text().splitlines()[int(item["line"]) - 1]
        require(text.strip() and item["message"], item)
        print(item["source"], item["line"], item["check"])
    for source in (ROOT / "source").rglob("*"):
        if source.suffix in {".hpp", ".cpp"}:
            require(not re.search(r"NOLINT|diagnostic\s+ignored|warning\s*\(\s*disable",
                                  source.read_text()), source)
    print(len(old), "prior diagnostics absent,", len(current), "clients,", len(unresolved), "open")
    return len(unresolved)


def profiles():
    programs = native.inputs() | native.examples()
    require(native.manifest(programs) == (LOG / "inputs.sha256").read_text(), "Stale profiles")
    for tool, name in [("gcc", "g++"), ("clang", "clang++")]:
        lines = (LOG / (tool + ".log")).read_text().splitlines()
        native.verify_names(set(programs), [line.split()[1] for line in lines
                                            if line.startswith(name + " ") and line.endswith(" pass")])
    gcc = rows(LOG / "gcc.csv")
    check_coverage(gcc, native.HEADERS)
    missed = (LOG / "gcc-missing.txt").read_text().splitlines()
    counts = Counter()
    for item in missed:
        path, line, code = item.split(maxsplit=2)
        require((native.HEADERS / path).read_text().splitlines()[int(line) - 1].strip() == code, item)
        counts[path] += 1
    require(len(set(missed)) == len(missed) == int(gcc[-1]["lines"]) - int(gcc[-1]["hit"]),
            "GCC gap inventory")
    for row in gcc[:-1]:
        require(int(row["lines"]) - int(row["hit"]) == counts[row["header"]], row)
    clang = rows(LOG / "clang.csv")
    gaps = rows(LOG / "gaps.csv")
    coverage_review.check_audit(clang, gaps)
    for row in gaps:
        source = native.HEADERS / row["header"]
        require(source.read_text().splitlines()[int(row["line"]) - 1].strip() == row["source"], row)
    prior = rows(PREVIOUS / "gaps.csv")
    bridge = rows(LOG / "transition.csv")
    native.verify_names({r["id"] for r in prior}, [r["id"] for r in bridge])
    for old, edge in zip(prior, bridge, strict=True):
        require(edge["id"] == old["id"] and edge["before"] == old["current"]
                and edge["header"] == old["header"] and edge["explanation"], edge)
        match = [g for g in gaps if g["id"] == edge["id"]]
        if match:
            require(len(match) == 1 and edge["after"] == match[0]["line"] + ":" + match[0]["column"]
                    and old["missing"] == match[0]["missing"], edge)
        else:
            require(edge["after"] in {"replaced", "covered"}, edge)
    print(len(programs), "programs per compiler, GCC", gcc[-1]["hit"], "/", gcc[-1]["lines"],
          "Clang", 2 * len(clang) - len(gaps), "/", 2 * len(clang))


def members():
    table = rows(LOG / "members.csv")
    require({r["owner"] for r in table} >= member_review.CURSOR_BASES.keys(), "Missing Boost cursors")
    require(len(table) == len({(r["header"], r["line"]) for r in table}) > 0, "Member inventory")
    names = set(native.inputs())
    for entry in table:
        tests = set(entry["test_targets"].split())
        require(tests and tests <= names, entry)
        require(entry["evidence"] in {"negative", "constant", "construction", "executed"}, entry)
        require((entry["definition"] == "deleted") == (entry["evidence"] == "negative"), entry)
    print(len(table), "written declarations", dict(Counter(r["evidence"] for r in table)))


def assembly(directory, mode):
    report = LOG / mode
    require((report / "before.sha256").read_bytes() == (PREVIOUS / "after.sha256").read_bytes(),
            "Wrong baseline")
    require((report / "after.sha256").read_text() == asm.inventory(asm.INCLUDE), "Changed headers")
    run = (report / "runs.log").read_text()
    require(("-fexceptions" if mode == "asm-on" else "-fno-exceptions") in run.splitlines()[0], mode)
    choices = (*asm.VERSIONS, *iterator_comparison.CURSORS[1:])
    require(run.count("128 extents passed") == len(choices) * len(asm.COMPILERS), "Unexecuted cursor")
    expected = {(c, v, s) for c in asm.COMPILERS for v in asm.VERSIONS
                for s in (*asm.CASES, *asm.COLUMNS, "vertex_sum", "target_sum")}
    expected.update((c, v, "sum_positions") for c in asm.COMPILERS for v in choices)
    table = rows(report / "metrics.csv")
    native.verify_names(expected, [(r["compiler"], r["variant"], r["symbol"]) for r in table])
    for entry in table:
        require(int(entry["local_bytes"]) >= int(entry["bytes"]) > 0, entry)
        if directory:
            name = "-".join(entry[k] for k in ("compiler", "variant", "symbol"))
            require(sha(directory / mode / (name + ".asm")) == entry["all_listings_sha256"], name)
    print(len(table), "assembly records in", mode)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listings", type=Path, help="Directory containing asm/ and asm-on/")
    options = parser.parse_args()
    cases()
    profiles()
    members()
    for mode in ("asm", "asm-on"):
        assembly(options.listings, mode)
    count = diagnostics()
    if count:
        raise SystemExit("Evidence checked. Static analysis still has open findings.")
