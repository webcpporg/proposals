# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check the experimental trie annex against the recorded, nonempty builds."""

from collections import Counter
from pathlib import Path
import math
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
LOG = ROOT / "evidence"
sys.path.insert(0, str(ROOT))
import verify
import results
import dictionary_check

require = verify.require
GROUPS = {"PFX": 8, "CMP": 10, "BKT": 5, "DIC": 2, "BIT": 4, "SUC": 8}


def cases():
    return verify.rows(ROOT / "tries.csv")


def snapshot(manifest):
    files = [f for folder in ("include", "test", "example")
             for f in (verify.SRC / folder).rglob("*")
             if f.is_file() and (f.suffix in {".hpp", ".cpp", ".expected"} or f.name == "Jamfile")]
    files.append(verify.SRC / "build.jam")
    expected = [verify.sha(f) + "  " + f.relative_to(verify.SRC).as_posix() for f in files]
    require(sorted(expected) == sorted(manifest.splitlines()), "Changed trie build input")
    return len(files)


def check_cases(table):
    expected = {f"{group}-{case:03}" for group, count in GROUPS.items()
                for case in range(1, count + 1)}
    names = [row["scenario_id"] for row in table]
    require(len(names) == len(expected) and set(names) == expected, "Scenario mismatch")
    spec = (ROOT.parent / "specs/intrusive/spec.md").read_text()
    declared = re.findall(r"^#### Scenario: ((?:" + "|".join(GROUPS) + r")-\d+) ", spec, re.M)
    require(Counter(declared) == Counter(names), "OpenSpec scenario mismatch")
    tests, sources = verify.unit_targets()
    programs = {target: (verify.SRC / "test" / file).read_text()
                for file, target in sources.items() if file.endswith(".cpp")}
    for row in table:
        name = row["target"]
        require(name in programs and name + "_no_exceptions" in tests, name)
        require(row["oracle"] and re.search(r"\b" + re.escape(row["check"]) + r"\s*\(",
                                            programs[name]), row["scenario_id"])
        verify.required_text(verify.SRC / "include/webcpp/intrusive" / row["header"])
        for item in row["extra_evidence"].split():
            verify.required_text(LOG / item)
    concepts = verify.required_text(verify.SRC / "include/webcpp/intrusive/trees/concepts/key.hpp")
    public = re.findall(r"^concept (\w+) =", concepts.split("}  // namespace detail")[-1], re.M)
    require(len(public) == 7, public)
    for concept in public:
        source = programs["prefix"]
        require(re.search(r"(?<!!)wt::" + concept + "<", source) and
                ("!wt::" + concept + "<") in source, concept)


def debug(table):
    expected, _ = verify.targets()
    lanes = {"emscripten", "native", "wasip2", "wasip3"}
    require({r["target"] for r in table} == lanes, "Incomplete debug builds")
    for lane in lanes:
        records = [r for r in table if r["target"] == lane]
        require(len(records) == len(expected), lane)
        verify.complete({r["name"]: r["kind"] for r in records if r["result"] == "pass"}, expected)


def replay(reference, observations):
    """Compare semantic counts independent of order, ABI and clock."""
    def inventory(rows):
        data = {}
        require(len(rows) == 153 and len({r["layout"] for r in rows}) == 13,
                "Incomplete authenticated matrix")
        for row in rows:
            key = row["layout"], row["operation"]
            require(key not in data, ("Duplicated measurement", key))
            median, p95 = float(row["median_ns"]), float(row["p95_ns"])
            require(0 < median and math.isfinite(median), ("Invalid time", key))
            if row["operation"] == "construct_per_key":
                require(int(row["samples"]) == 3 and p95 == 0, ("Construction P95", key))
            else:
                require(int(row["samples"]) == 21 and median <= p95 and math.isfinite(p95),
                        ("Invalid P95", key))
            data[key] = tuple(row[k] for k in ("nodes", "checkpoints", "interval", "samples",
                                              "requests_per_sample", "parent_calls", "checksum"))
        return data

    require(inventory(reference) == inventory(observations), "Divergent logical measurements")


def check_succinct(original, replayed):
    """Compare identical target and compiler pairs across the two builds."""
    def shape(rows):
        sizes = {}
        for row in rows:
            key = tuple(row[k] for k in ("target", "compiler", "layout", "operation"))
            require(key not in sizes, ("Repeated bit table result", key))
            sizes[key] = tuple(row[k] for k in ("extent", "units", "column_bytes", "scratch_bytes"))
            require(int(row["samples"]) == 21, key)
            median, p95 = float(row["median_ns"]), float(row["p95_ns"])
            rate = float(row["throughput_per_s"])
            require(0 < median <= p95 and math.isfinite(p95), key)
            require(0 < rate and math.isfinite(rate), key)
        return sizes

    require(len(original) in (56, 84) and shape(original) == shape(replayed),
            "Changed bit table inventory")


def check_probes(times, symbols):
    """Check the raw sample multiset before using the assembly summary."""
    entries = ("direct_lift", "trait_lift", "direct_replace", "generic_replace")
    expected = {(i, k) for i in range(len(entries)) for k in range(1, 22)}
    got = [(int(row["name"]), int(row["round"])) for row in times]
    require(len(got) == len(expected) and set(got) == expected, "Incomplete probe run")
    require(len({row["check"] for row in times}) == 1 and
            all(int(row["repetitions"]) == 16 for row in times), "Incorrect probe sample")
    for i, name in enumerate(entries):
        records = [row for row in symbols if row["operation"] == name]
        require(len(records) == 1 and int(records[0]["bytes"]) > 0, name)
        for clock in ("", "cpu_"):
            values = sorted(float(row[clock + "ns_per_call"]) for row in times
                            if int(row["name"]) == i)
            require(all(v > 0 and math.isfinite(v) for v in values), name)
            require(float(records[0][clock + "median_ns"]) == values[10] and
                    float(records[0][clock + "p95_ns"]) == values[19], name)


def check_budget(rows):
    sizes = [4, 16, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384]
    require({r["compiler"] for r in rows} == {"gcc", "clang"}, "Missing compiler")
    for compiler in ("gcc", "clang"):
        subset = [r for r in rows if r["compiler"] == compiler]
        first, *trials = subset
        require(first["outcome"] == "duplicate_rejected" and first["keys"] == "4", compiler)
        require(trials and [int(r["keys"]) for r in trials] == sizes[:len(trials)], compiler)
        if trials[-1]["outcome"] == "evaluation_limit":
            trials.pop()
        else:
            require(len(trials) == len(sizes), "Incomplete compiler budget")
        require(len(trials) >= 6, "Missing baseline sizes")
        for row in trials:
            require(row["outcome"] == "run" and row["initializer_sections"] == "0", compiler)
            require(all(int(row[k]) > 0 for k in ("object_bytes", "rodata_bytes",
                                                "executable_bytes")), compiler)


def affinity():
    final = LOG / "tries-final"
    reference = verify.rows(LOG / "compact-gcc.csv")
    for compiler in ("gcc", "clang"):
        replay(reference, verify.rows(final / "affinity" / f"compact-{compiler}.csv"))
        name = f"dictionary-locked-{compiler}.csv"
        first = dictionary_check.read_rows(final / name, "locked")
        second = dictionary_check.read_rows(final / "affinity" / name, "locked")
        fields = ("method", "operation", "operations", "nodes_or_zero", "build_live_new",
                  "build_peak_new", "build_alloc", "build_free")
        require(Counter(tuple(row[k] for k in fields) for row in first) ==
                Counter(tuple(row[k] for k in fields) for row in second),
                "Inconsistent physical dictionary counts")


def measurements():
    reference = verify.rows(LOG / "compact-gcc.csv")
    for target in ("clang", "wasm-node", "wasm-wasip2", "wasm-wasip3"):
        replay(reference, verify.rows(LOG / f"compact-{target}.csv"))
    for compiler in ("gcc", "clang"):
        dictionary_check.read_rows(LOG / f"dictionary-locked-{compiler}.csv", "locked")
    final = LOG / "tries-final"
    for target in ("gcc", "clang", "wasm-node", "wasm-wasip2", "wasm-wasip3"):
        replay(reference, verify.rows(final / f"compact-{target}.csv"))
    for compiler in ("gcc", "clang"):
        dictionary_check.read_rows(final / f"dictionary-locked-{compiler}.csv", "locked")
        check_probes(verify.rows(final / f"compact-samples-{compiler}.csv"),
                     verify.rows(final / f"compact-codegen-{compiler}.csv"))
    dictionary_check.read_rows(final / "dictionary-node-emscripten.csv", "node")
    for target in ("wasip2", "wasip3"):
        dictionary_check.read_rows(final / f"dictionary-{target}.csv", target)
    for name in ("succinct-bench.csv", "succinct-wasm.csv"):
        check_succinct(verify.rows(LOG / name), verify.rows(final / name))
    require(verify.required_text(LOG / "compact-interop.log").count(
        "MS-SMT checked 8 cases including 1001 inclusion and 10 exclusion proofs") == 4,
        "MS-SMT profile inventory")
    for compiler in ("gcc", "clang"):
        verify.required_text(LOG / "prefix" / (compiler + ".txt"))
        code = [r for r in verify.rows(LOG / "prefix/summary.csv") if r["compiler"] == compiler]
        for operation in ("child_link", "read_index", "compare_prefix", "lookup_radix"):
            pair = [r for r in code if r["operation"] == operation]
            require(len(pair) == 2 and {r["variant"] for r in pair} == {"direct", "configured"},
                    (compiler, operation))
        for name in ("compact", "dictionary-thresholds", "dictionary-legacy", "dictionary-trie"):
            data = verify.rows(LOG / f"{name}-{compiler}.csv")
            metric = "median_ns" if name == "compact" else "median_ns_each"
            require(data and all(float(r[metric]) > 0 for r in data), (compiler, name))
    require(len({r["compiler"] for r in verify.rows(LOG / "succinct-bench.csv")}) == 2,
            "Missing succinct measurements")


if __name__ == "__main__":
    source_count = snapshot(verify.required_text(LOG / "tries-build.sha256"))
    check_cases(cases())
    debug(verify.rows(LOG / "lanes.csv"))
    results.checks()
    measurements()
    affinity()
    check_budget(verify.rows(LOG / "tries-final/static-budget.csv"))
    print("Verified", source_count, "build inputs and", len(cases()), "experimental scenarios")
    print(" ".join(f"{name}={count}" for name, count in GROUPS.items()))
