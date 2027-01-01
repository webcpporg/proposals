# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check original identities, current executions and scoped Intrusive verdicts."""
import argparse
import csv
import hashlib
import io
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import verify  # Reuse the B2 manifest reader. No targets are inferred from logs.

SOURCE = "898d8c14ac7744991e2c4bbb124a0e8c0e5b1272ca09ab5ee3da06902a0b441f"
HISTORIC = "a545250f227b8e02e2d1a9e62a5c9053281565ff6298c454aec1627fc805fc33"
REVIEW = "c574a55fa4b99d0b075fa7dcebf10810830129cd4ccbaab5e69e9075d3c6bd45"
TREE = {key for key in verify.EXPECTED if key[:3] in ("GEN", "BTC", "BT2", "MLS", "MSM", "UTR")}
TOPOLOGY = {key for key in verify.EXPECTED if key.startswith("TOP-")}
OWNER = {key for key in verify.EXPECTED if key.startswith("OWN-")} | {"BST-010", "CUT-005"}
RETIREMENT = {"CUT-001", "CUT-002", "CUT-006", "CUT-007"}
COMPLETE = {"CUT-008", "CUT-009", "CUT-010", "SHR-010"}
INHERITED_SPLITS = {"GEN-020", "GEN-021", "TOP-MIG-004", "TOP-MIG-006", "TOP-MIG-007"}
SHARED = (INHERITED_SPLITS | {"BST-001", "INT-001", "INT-006", "INT-007"} |
          {f"SHR-{i:03}" for i in range(1, 10)} | {f"DOC-{i:03}" for i in range(1, 6)})
SHARED_PASS = [f"PASS SHR-{i:03}" for i in range(1, 10)]
TOP = "TOP-STL-001 TOP-STL-004 TOP-BGL-010 TOP-TRE-010 TOP-APP-005 TOP-CUR-008".split()
JOINT_FIELDS = ("scenario_id requirement_group test program assertion_or_gap storage "
                "oracle status evidence").split()


def require(check, label):
    if not check:
        raise ValueError(label)


def text(name):
    path = (ROOT / name).resolve()
    require(path.is_relative_to(ROOT) and path.is_file() and path.stat().st_size, name)
    return path.read_text(encoding="utf-8")


def read(name):
    return list(csv.DictReader(io.StringIO(text(name))))


def render(rows):
    stream = io.StringIO()
    writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return stream.getvalue()


def indexed(rows, expected):
    table = {r["scenario_id"]: r for r in rows}
    require(len(rows) == len(table) and table.keys() == expected, "Duplicate or missing scenario")
    return table


def review_sources(rows, annex=None, historic=None):
    cases = indexed(rows, TREE | TOPOLOGY)
    require(len(TREE) == 150 and len(TOPOLOGY) == 120, "Annex cardinality")
    require(hashlib.sha256(render(rows).encode()).hexdigest() == REVIEW, "Changed review input")
    lines = prior = None
    if annex:
        require(verify.sha(annex) == SOURCE, "Wrong source revision")
        lines = annex.read_text(encoding="utf-8").splitlines()
    if historic:
        require(verify.sha(historic) == HISTORIC, "Wrong historical report")
        extra = {f"ACC-0{i}" for i in range(1, 6)} | {"DEMO-01", "DEMO-02"}
        prior = indexed(verify.rows(historic), TREE | extra)
    for key, row in cases.items():
        number = int(row["source_line"])
        require(row["annex"] == ("B" if key in TREE else "C"), key)
        require(row["criterion"] and row["change"] and
                re.fullmatch("[a-f0-9]{64}", row["criterion_sha256"]), key)
        if lines is not None:
            original = lines[number - 1]
            require(original.startswith(f"| {key} | ") and
                    hashlib.sha256(original.encode()).hexdigest() == row["criterion_sha256"], key)
        old = [value for name, value in row.items() if name.startswith("old_")]
        if key in TREE:
            require(all(old), key)
            if prior is not None:
                earlier = prior[key]
                require(old == [hashlib.sha256(earlier["header"].encode()).hexdigest(), earlier["public_symbol"],
                                hashlib.sha256((earlier["test_file"] + "::" + earlier["test_name"]).encode()).hexdigest(),
                                earlier["expected_result"], earlier["status"]], key)
        else:
            require(not any(old), key)
    return cases


def scopes(rows, originals):
    mapping = indexed(rows, OWNER | RETIREMENT | COMPLETE | SHARED)
    combined = indexed(originals, verify.EXPECTED)
    blocked = {key for key, row in combined.items() if row["expected_status"] == "blocked"}
    require(blocked == OWNER | RETIREMENT | SHARED, "Unexplained change to joint gates")
    for key, row in mapping.items():
        expected = ("owner" if key in OWNER else "retirement" if key in RETIREMENT else
                    "complete" if key in COMPLETE else "shared")
        require(row["scope"] == expected, key)
        require(bool(row["outstanding"]) == (key not in COMPLETE), key)
        for name in ("test", "assertion", "evidence"):
            require(bool(row[name]) == (key in COMPLETE | SHARED), (key, name))
        if key in COMPLETE:
            require((row["test"], row["assertion"]) ==
                    (combined[key]["test"], combined[key]["assertion_or_gap"]), key)
        else:
            require(row["outstanding"] == combined[key]["assertion_or_gap"], key)
    return mapping


def lane_matrix(rows):
    expected, _ = verify.targets()
    actual = {platform: {} for platform in verify.TARGETS}
    drivers = {"native": r"(?:gcc|clang-linux)-[0-9.]+", "wasip2": "clang-linux-wasip2",
               "wasip3": "clang-linux-wasip3", "emscripten": r"emscripten-[0-9.]+"}
    tools = {}
    for row in rows:
        lane, name = row["target"], row["name"]
        require(lane in actual and name not in actual[lane] and row["result"] == "pass", row)
        require(re.fullmatch(drivers[lane], row["toolset"]) and
                tools.setdefault(lane, row["toolset"]) == row["toolset"], "Wrong lane compiler")
        actual[lane][name] = row["kind"]
    for entries in actual.values():
        verify.complete(entries, expected)
    return actual


def check_symbol(item):
    name, _, symbol = item.partition("::")
    if name == "workspace-check":
        return
    contents = text("source/" + name if name.startswith(("test/", "example/")) else name)
    if symbol:
        require(re.search(r"\b" + re.escape(symbol) + r"\b", contents), item)


def borrowed(log):
    require(log.startswith("PASS pinned public digest dependencies") and
            log.endswith("PASS all borrowed configurations\n"), "Incomplete borrowed check")
    sources = {"controls/borrowed.cpp", "controls/borrowed_other.cpp", "controls/borrowed.sh",
               "source/example/intrusive/examples/bitcoin/fixture.hpp", "source/example/intrusive/examples/support/sequence_fixture.hpp"}
    sources.update(p.relative_to(ROOT).as_posix() for folder in ("support", "bitcoin")
                   for p in (ROOT / "source/example/intrusive/examples" / folder).rglob("*.hpp"))
    body, delimiter, sanitizers = log.partition("CHECK gcc sanitizers\n")
    require(delimiter, "Missing allocation sanitizer check")
    tags = ["g++ ", "clang version 24.", "clang version 23.", "clang version 23.", "emcc "]
    lines = body.splitlines()[1:]
    require(set(lines[:len(sources)]) == {verify.sha(ROOT / name) + "  " + name
                                          for name in sources}, "Stale borrowed inputs")
    lines = lines[len(sources):]
    for target, compiler in zip(("gcc", "clang", "wasip2", "wasip3", "emscripten"), tags):
        require(lines and lines.pop(0).startswith(compiler), target)
        wasm = target not in ("gcc", "clang")
        for mode in ("on", "off"):
            require(lines[:2] == [f"RUN {target} exceptions={mode}", "No errors detected."],
                    (target, mode))
            lines = lines[2:]
            require(lines and lines.pop(0) == measurement(wasm), (target, mode, "layout"))
            if wasm:
                expected = ["No errors detected.", *SHARED_PASS]
                require(lines[:len(expected)] == expected, (target, mode, "shared"))
                lines = lines[len(expected):]
    require(not lines and sanitizers.splitlines() == [
        "No errors detected.", measurement(False), "PASS all borrowed configurations"],
        "Incomplete or unexpected diagnostic")


def measurement(wasm):
    # Reference measurements for the named Linux and wasm32 configurations.
    dimensions = "geometry=4 frontier=12 dense=32" if wasm else "geometry=8 frontier=24 dense=48"
    return f"PASS GEN-020 GEN-021 TOP-MIG-004 INT-007 SHR-010 {dimensions} slot=12"


def suites(log, modes, markers):
    lines = log.splitlines()
    start = next((i for i, line in enumerate(lines) if line.startswith("MODE ")), None)
    require(start is not None, "No modes")
    if modes == ["exceptions", "no-exceptions"]:
        require(start == 3 and lines[0].startswith("clang version 24.") and
                lines[1:3] == ["Target: x86_64-unknown-linux-gnu", "Thread model: posix"],
                "Missing Clang control")
    elif len(modes) == 5:
        require(start == 1 and lines[0].startswith("g++ "), "Missing GCC control")
    lines = lines[start:]
    for index, mode in enumerate(modes):
        if index == 3:
            require(lines and lines.pop(0).startswith("clang version 24."), "Missing Clang control")
        expected = ["MODE " + mode, "No errors detected.", *markers]
        require(lines[:len(expected)] == expected, (mode, "Missing or unexpected contract result"))
        lines = lines[len(expected):]
    require(not lines, "Unexpected diagnostic")


def shared(log):
    lines = log.splitlines()
    require(lines[:6] == [f"PASS frontier.{member} -> intrusive::{algorithm}"
                         for member, algorithm in (("append", "append"), ("append_range", "append_range"),
                                                   ("assign_range", "assign_range"), ("root", "root"),
                                                   ("carry", "append"), ("finish", "root"))],
            "Missing delegation")
    require(len(lines) >= 9 and lines[6].startswith("g++ ") and
            lines[7] == "PASS independent of hash, secure, crypto and container" and
            lines[-1] == "PASS wrong publication detected by guard and peak assertions",
            "Missing trace or mutation control")
    suites("\n".join(lines[8:-1]), ["exceptions", "no-exceptions", "sanitizers"], SHARED_PASS)


def shared_inputs(log):
    expected = {p.relative_to(ROOT).as_posix(): p for p in (ROOT / "controls").glob("shared*")
                if p.suffix in {".sh", ".cpp", ".hpp"}}
    expected.update({p.relative_to(ROOT).as_posix(): p
                     for p in (ROOT / "source/include").rglob("*.hpp")})
    expected.update({f"shared-{key}.log": ROOT / f"evidence/shared-{key}.log"
                     for key in ("host", "clang", "gen", "top")})
    for line in log.splitlines():
        digest, _, name = line.partition("  ")
        require(name in expected and verify.sha(expected.pop(name)) == digest,
                f"Duplicate or stale contract input {name}")
    require(not expected, f"Missing contract inputs {sorted(expected)}")


def reconcile(cases, current):
    records = []
    for key, source in cases.items():
        # Earlier test and header identifiers are retained only as digests.
        # No branch here reads old_status to supply a result.
        require(key in current, key)
        now = current[key]
        require(now["intrusive_status"] == "pass" and now["test"] and now["evidence"], key)
        require((now["joint_status"] == "blocked") == (key in INHERITED_SPLITS), key)
        records.append({**source, **now})
    require(len(records) == 270, "Inherited count")
    return records


def profile_clients(log, source):
    helpers = {p.relative_to(ROOT / "source/example").as_posix()
               for p in (ROOT / "source/example").glob("intrusive/examples/*/*.hpp")
               if not p.name.endswith("fixture.hpp")}
    includes = re.findall(r"^#include <(intrusive/examples/[^>]+)>", source, re.M)
    require(len(helpers) == 13 and all(includes.count(path) == 1 for path in helpers),
            "Missing or repeated example helper include")
    runs = [f"{compiler} exceptions={mode}" for compiler in ("gcc", "clang")
            for mode in ("on", "off")] + ["gcc ASan UBSan leak detection"]
    require([line for line in log.splitlines() if line.startswith("ISOLATED ")] ==
            [f"ISOLATED {mode} 13/13 example headers compiled separately" for mode in runs[:-1]],
            "Missing or duplicated single-header compilation")
    require(log.count("No errors detected.") == len(runs) and
            [line for line in log.splitlines() if line.startswith("PASS ")] ==
            [f"PASS {run} 30/30 digest comparisons and client assertions" for run in runs],
            "Incomplete example client matrix")
    require(len(re.findall(r"^Python hashlib oracle SHA-256 [0-9a-f]{64}$", log, re.M)) == 1,
            "Missing independent reference fingerprint")


def check_controls():
    from controls import results
    results.checks()
    subprocess.run([sys.executable, "-B", ROOT / "controls/tree_matrix.py"], check=True)
    subprocess.run([sys.executable, "-B", ROOT / "controls/layout_assembly.py"], check=True)
    subprocess.run([sys.executable, "-B", ROOT / "controls/tree_comparison/check.py"], check=True)
    profile_clients(text("evidence/profile-clients.log"), text("controls/profile_clients.cpp"))
    fixtures = sorted(p.relative_to(ROOT / "source/example").as_posix()
                      for p in (ROOT / "source/example").rglob("*fixture.hpp"))
    require(len(fixtures) == 4 and text("evidence/example-fixtures.log").splitlines() ==
            [f"PASS {cc} {mode} double include {path}" for cc in ("gcc", "clang")
             for mode in ("-fexceptions", "-fno-exceptions") for path in fixtures],
            "Missing fixture include probe")
    shared_inputs(text("evidence/shared-inputs.sha256"))
    borrowed(text("evidence/borrowed.log"))
    shared(text("evidence/shared-host.log"))
    modes = ["exceptions", "no-exceptions"]
    suites(text("evidence/shared-clang.log"), modes, SHARED_PASS)
    all_modes = modes + ["sanitizers"] + modes
    suites(text("evidence/shared-top.log"), all_modes, ["PASS " + key for key in TOP])
    generic = (4, 9, 13, 14, 16, 17, 23, 24, 30)
    suites(text("evidence/shared-gen.log"), all_modes, [f"PASS GEN-{i:03}" for i in generic])
    algorithm_names = {p.name for p in (ROOT / "source/include/webcpp/intrusive/algorithm").glob("*.hpp")}
    closure = text("evidence/acceptance-boundaries.log").splitlines()
    require(closure[0] == f"PASS algorithm.hpp includes all {len(algorithm_names)} algorithm headers" and
            {line.split()[1] for line in closure[1:]} == {"algorithm/" + f for f in algorithm_names},
            "Missing algorithm dependency control")
    isolation = text("evidence/isolation.log")
    for name in ("umbrella_test", "fold_test", "geometry_test", "frontier_container",
                 "merkle_structures", "hash"):
        require(isolation.count(f"PASS {name} without ") == 1, name)
    log = text("evidence/profile-edges.log")
    anchors = re.findall(r"^Expected transcript SHA-256 ([0-9a-f]{64})$", log, re.M)
    require(len(anchors) == 1 and log.count("No errors detected.") == 2 and
            log.splitlines().count("Observed transcript SHA-256 " + anchors[0]) == 2 and
            "Checked eight MLS diagnostics" in log and "Oracle records 178" in log,
            "Transcript mismatches")
    for path in ("controls/profile_edges.cpp", "controls/profile_edges.sh"):
        require(verify.sha(ROOT / path) + "  " + path in log.splitlines(), path)
    for mode in ("-fexceptions", "-fno-exceptions"):
        require(log.splitlines().count("PASS profile_edges " + mode) == 1, mode)
        for program in ("comparison", "extra"):
            require(text("evidence/replay.log").splitlines().count(f"PASS {program} {mode}") == 1,
                    (program, mode))
    for script, args in [("profile_check.py", []), ("install_check.py", ["--verify"]),
                         ("install_check.py", ["--verify", "--reports", ROOT / "evidence/install-local"])]:
        subprocess.run([sys.executable, "-B", ROOT / "controls" / script, *args], check=True)

    def binaries(report):
        return {(row["compiler"], row["exceptions"], row["program"]): row["binary_sha256"]
                for row in read(report)}

    pinned = binaries("evidence/install-results.csv")
    local = binaries("evidence/install-local/install-results.csv")
    matches = sum(local.get(key) == value for key, value in pinned.items())
    print(f"Supplemental binary comparison {matches}/{len(pinned)} identical")
    for name in ("boost-design", "linked-boost-design", "sequence-boost", "multiproof-boost"):
        records = read(name + ".csv")
        require(records and all(all(row.values()) for row in records), name)


def build_joint(table, paths):
    combined = [dict(zip(JOINT_FIELDS, verify.resolve(row, paths), strict=True)) for row in table]
    for row in combined:
        if row["scenario_id"] == "CUT-009":
            row["evidence"] += "|evidence/reconciled.csv"
    return combined


def project(combined, mapping, paths):
    result = {}
    for row in combined:
        key = row["scenario_id"]
        case = mapping.get(key)
        scope = case["scope"] if case else "intrusive"
        active = scope not in ("owner", "retirement")
        require(row["status"] == ("blocked" if key in OWNER | RETIREMENT | SHARED else "pass"), key)
        local = {
            "scenario_id": key,
            "scope": scope,
            "intrusive_status": "pass" if active else "not_applicable",
            "joint_status": row["status"],
            "assertion": case["assertion"] if case else row["assertion_or_gap"],
            "test": case["test"] if case else row["test"],
            "evidence": case["evidence"] if case else row["evidence"],
            "outstanding": case["outstanding"] if case else "",
        }
        if active:
            require(all(local[name] for name in ("test", "evidence", "assertion")), key)
            for item in local["test"].split("|"):
                check_symbol(item)
                name = item.split("::")[0]
                if name.startswith("test/interop/"):
                    require("evidence/profiles-no.log" in local["evidence"] and
                            "evidence/profiles.log" in local["evidence"], key)
                elif name.startswith("test/"):
                    require(name.split("/")[-1] in paths and "evidence/lanes.csv" in local["evidence"], key)
                elif name.startswith("example/"):
                    require("evidence/lanes.csv" in local["evidence"] and
                            (ROOT / "source" / name).with_suffix(".expected").is_file(), key)
        result[key] = local
    require(result.keys() == verify.EXPECTED, "Missing projected requirement")
    return result


def publish(table, paths, *, write=False, annex=None, historic=None):
    """Build records in memory and check all sources before publishing any verdicts."""
    mapping = scopes(read("scope.csv"), table)
    cases = review_sources(read("inherited.csv"), annex, historic)
    lane_matrix(read("evidence/lanes.csv"))
    check_controls()
    combined = build_joint(table, paths)
    current = project(combined, mapping, paths)
    reviewed = reconcile(cases, current)

    # Verify the snapshot of every consumed file, including test-only model headers.
    # The reconciliation row for CUT-009 points to the report generated below.
    dependencies = {"acceptance.csv", "scope.csv", "inherited.csv", "evidence/xml.csv",
                    "evidence/shared-red.log", "controls/shared_models.hpp",
                    "evidence/shared-inputs.sha256", "controls/shared_replay.sh",
                    "controls/shared.sh", "controls/shared_top.sh", "controls/shared_gen.sh",
                    "controls/isolation.sh", "controls/boundaries.py",
                    "evidence/isolation.log", "evidence/acceptance-boundaries.log",
                    "controls/borrowed.sh", "controls/profile_edges.sh",
                    "controls/profile_clients.cpp", "controls/profile_clients.sh",
                    "evidence/profile-clients.log", "source/meta/include-boundaries.json",
                    "source/example/README.md", "source/README.md", "evidence/profile-boundary.log",
                    "source/doc/intrusive.adoc", "source/doc/frontier.adoc", "controls/install_check.py",
                    "migration.csv", "legacy-examples.csv", "review-coverage.csv", "evidence/migration.log",
                    "coverage_report.py", "controls/acceptance_review.py", "review_examples.py",
                    "evidence/example-fixtures.log", "evidence/gcov.csv", "evidence/gcov-examples.csv"}
    for row in current.values():
        dependencies.update(filter(None, row["evidence"].split("|")))
        for entry in filter(None, row["test"].split("|")):
            name = entry.split("::")[0]
            if name != "workspace-check":
                dependencies.add("source/" + name if name.startswith(("test/", "example/")) else name)
    dependencies.update(p.relative_to(ROOT).as_posix() for p in (ROOT / "source").rglob("*")
                        if p.is_file() and p.suffix in (".cpp", ".hpp", ".expected", ".py"))
    dependencies.update(p.relative_to(ROOT).as_posix() for p in (ROOT / "evidence/install-local").iterdir()
                        if p.is_file())
    dependencies.update(("verify.py", "source/build.jam", "evidence/baseline.txt", "source/test/Jamfile",
                         "source/example/Jamfile", "evidence/acceptance-tests.log",
                         "controls/acceptance_test.py", "controls/install_test.py",
                         "controls/profile_test.py", "evidence/install-tests.log", "evidence/profile-tests.log"))
    dependencies.update(p.relative_to(ROOT).as_posix() for p in (ROOT / "source/doc").glob("*.adoc"))
    dependencies.update(("controls/guide_review.py", "evidence/guide-review.log"))
    dependencies.update(("controls/results.py", "controls/browser.py", "controls/web_link.py",
                         "evidence/release.csv", "evidence/release.log", "evidence/browser.csv",
                         "controls/algorithm_inventory.py", "evidence/algorithm-inventory.csv",
                         "evidence/supplemental.log", "evidence/stream-oracle.log",
                         "evidence/matched-clang.csv", "evidence/matched-gcc.csv",
                         "tree-comparison.md", "controls/tree_matrix.py", "controls/tree_matrix.cpp",
                         "evidence/tree-matrix.log", "controls/layout_assembly.cpp",
                         "controls/changed_coverage.py", "evidence/changed-coverage.csv",
                         "controls/layout_assembly_test.py", "evidence/layout-assembly-tests.log",
                         "layout-assembly.md", "evidence/tree-tidy.log", "tree-contracts.md"))
    dependencies.update(f"evidence/{stage}-{method}.csv"
                        for stage in ("measure", "closing")
                        for method in ("graph", "sparse", "sequence"))
    dependencies.update(p.relative_to(ROOT).as_posix()
                        for folder in ("controls/tree_comparison", "evidence/tree-comparison")
                        for p in (ROOT / folder).glob("*") if p.is_file())
    dependencies.update(p.relative_to(ROOT).as_posix()
                        for p in (ROOT / "evidence/layout-assembly").rglob("*") if p.is_file())
    dependencies.discard("evidence/reconciled.csv")
    manifest = []
    for name in sorted(dependencies):
        text(name)
        manifest.append({"input": name, "sha256": verify.sha(ROOT / name)})

    outputs = {"traceability.csv": combined, "intrusive-acceptance.csv": list(current.values()),
               "evidence/reconciled.csv": reviewed, "evidence/review-inputs.csv": manifest}
    for name, rows in outputs.items():
        body = render(rows)
        if write:
            (ROOT / name).write_bytes(body.encode("utf-8"))
        else:
            require(body == text(name), f"Stale or inconsistent report {name}")
    print("Intrusive", dict(Counter(row["intrusive_status"] for row in current.values())))
    print("Combined", dict(Counter(row["status"] for row in combined)))
    print("Reconciled", dict(Counter(row["annex"] for row in reviewed)),
          "joint checks outstanding", sum(row["joint_status"] == "blocked" for row in reviewed))
    print("Checked", len(manifest), "input fingerprints")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--annex", type=Path, help="Original Markdown with annexes B and C")
    parser.add_argument("--historic", type=Path, help="Original tree traceability.csv")
    args = parser.parse_args()
    table, _, paths = verify.check_inputs()
    publish(table, paths, annex=args.annex, historic=args.historic)


if __name__ == "__main__":
    main()
