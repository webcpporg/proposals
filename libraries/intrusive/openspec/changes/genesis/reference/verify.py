# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Fail closed on incomplete B2 lanes, logs, coverage or the acceptance inventory."""
import argparse
import csv
import hashlib
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE / "source"
LOG = HERE / "evidence"
TARGETS = {"native", "wasip2", "wasip3", "emscripten"}
RELEASE_TARGETS = {"gcc-14", "clang-linux-24"}
COUNTS = {"GEN": 50, **dict.fromkeys("BTC BT2 MLS UTR MSM".split(), 20)}
COUNTS.update(dict.fromkeys("BST INT LNK SHR OWN CUT DOC".split(), 10))
COUNTS.update({"TOP-" + group: 10 for group in
               "MIG CON STL BGL TRE FOR TRI DAG NET ALG CUR APP".split()})
COUNTS.update({"FRC": 13, "MRK": 7, "COST": 1, "TRE": 15})
EXPECTED = {f"{group}-{i:03}" for group, size in COUNTS.items() for i in range(1, size+1)}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def rows(path):
    with path.open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


def save(path, fields, records):
    with path.open("w", newline="", encoding="utf-8") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(records)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def required_text(path):
    require(path.is_file() and path.stat().st_size, f"Missing evidence {path.name}")
    return path.read_text(encoding="utf-8")


def validate_ids(table):
    ids = Counter(row["scenario_id"] for row in table)
    require(set(ids) == EXPECTED, f"ID mismatch {set(ids) ^ EXPECTED}")
    require(all(value == 1 for value in ids.values()), "Duplicate scenario")


def unit_targets():
    jam = required_text(SRC / "test/Jamfile")
    tests = {}
    indexed = {}
    for name, sources in re.findall(r"^intrusive-run (\w+) : ([^:;]+)", jam, re.M):
        require(name not in tests and name + "_no_exceptions" not in tests,
                f"Duplicate test {name}")
        tests[name] = tests[name+"_no_exceptions"] = "run"
        for source in sources.split():
            require(source not in indexed, f"Duplicate input {source}")
            indexed[source] = name
    require(set(indexed) == {f.name for f in (SRC/"test").glob("*.cpp")}, "Unregistered test")
    require(tests and "tree_test" in tests, "Missing tree unit client")
    return tests, indexed


def executables():
    """Return expected run and example targets, preserving kind even for equal stems."""
    from controls import install_check
    tests, _ = unit_targets()
    clients = install_check.registrations(required_text(SRC / "example/Jamfile"))
    require(clients.keys() == install_check.CLIENTS.keys(), "Program inventory")
    tests.update({"example/" + name: "example" for name in clients})
    return tests


def check_executables(names):
    expected = executables()
    require(len(names) == len(expected) and set(names) == expected.keys(),
            f"Incomplete or duplicate executable inventory {set(names) ^ expected.keys()}")


def umbrella(base, headers):
    """Require the entire public graph to be reachable through the umbrella."""
    pending = [base / "intrusive.hpp"]
    registered = set(headers)
    seen = set()
    while pending:
        owner = pending.pop()
        if owner in seen:
            continue
        require(owner in registered, f"Unexpected umbrella dependency {owner}")
        seen.add(owner)
        includes = re.findall(r"^\s*#\s*include\s*<webcpp/(intrusive/[^>]+)>",
                              required_text(owner), re.M)
        require(len(includes) == len(set(includes)), f"Duplicate include in {owner}")
        pending.extend(base / name for name in includes)
    require(seen == registered, f"Umbrella mismatch {seen ^ registered}")


def targets():
    from controls import install_check
    tests, indexed = unit_targets()
    headers = sorted(install_check.registered_headers(SRC))
    base = SRC / "include/webcpp"
    wrapper = required_text(base / "intrusive.hpp")
    algorithms = required_text(base / "intrusive/algorithm.hpp")
    tree = required_text(base / "intrusive/tree.hpp")
    aliases = {"basic_tree", "incremental_tree", "dense_tree", "sparse_tree", "mmr_tree",
               "radix_tree", "compressed_sparse_tree", "bucket_tree", "succinct"}
    umbrella(base, headers)
    install_check.check_targets(required_text(SRC / "build.jam"))
    example_headers = {
        "bitcoin": {"frontier", "merkle", "taproot"}, "torrent": {"frontier", "merkle"},
        "ct": {"frontier", "consistency"}, "mls": {"tree"}, "mssmt": {"tree"},
        "utreexo": {"frontier", "forest"}, "support": {"digest", "hash_provider"},
    }
    expected = set()
    for folder, stems in example_headers.items():
        root = SRC / "example" / "intrusive" / "examples" / folder
        for stem in stems:
            expected.add(root / f"{stem}.hpp")
    actual = {p for p in (SRC / "example").rglob("*.hpp") if not p.name.endswith("fixture.hpp")}
    require(expected == actual, "Example header inventory")
    require(set(headers) == set((SRC / "include").rglob("*.hpp")), "Unexpected include root")
    for path in expected:
        folder = path.parent.name
        body = required_text(path)
        require(re.search(r"^namespace webcpp::intrusive::examples::" + folder + r"\s*\{", body, re.M),
                f"Wrong example namespace {path}")
        require(not re.search(r'^\s*#\s*include\s*"', body, re.M), f"Quoted header in {path}")
        for source in re.findall(r'^\s*#\s*include\s*<([^>]+)>', body, re.M):
            require(".." not in source.split("/") and not source.startswith("/"), source)
            if source.startswith("webcpp/"):
                require((SRC / "include" / source).is_file() or source.startswith("webcpp/hash/"), source)
            if source.startswith("intrusive/"):
                require(source.startswith(("intrusive/examples/support/", f"intrusive/examples/{folder}/"))
                        and (SRC / "example" / source) in expected, source)
    require({p.name for p in (base / "intrusive/merkle").glob("*.hpp")} ==
            {"frontier.hpp", "structures.hpp"}, "Only structural Merkle headers are public")
    for path in headers:
        name = "alone-" + "-".join(path.relative_to(base).with_suffix("").parts)
        if path.parent.name in ("algorithm", "merkle", "intrusive"):
            owner = tree if path.stem in aliases else wrapper
            if path.parent.name == "algorithm":
                owner = algorithms
            include = f"<webcpp/{path.relative_to(base).as_posix()}>"
            require(owner.count(include) == 1, f"Umbrella misses or duplicates {path}")
        require(name not in tests, f"Duplicate header {path}")
        tests[name] = "compile"
        text = path.read_text()
        require(not re.search(r'^\s*#\s*include\s*"', text, re.M),
                f"Use public include paths in {path}")
        for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)', text, re.M):
            if include.startswith("webcpp/"):
                require(include.startswith(("webcpp/intrusive/", "webcpp/config/")) or
                        include == "webcpp/config.hpp", f"Non-structural dependency in {path}")
            if include.startswith("webcpp/intrusive/"):
                require((SRC / "include" / include).is_file(), f"Profile imported by {path}")
            require(not include.startswith("intrusive/") and "example/" not in include and ".." not in include.split("/"), include)
        require(not re.search(r"\b(?:bitcoin|bittorrent|utreexo|rfc9162|mssmt|taproot)\w*",
                              text, re.I), f"Protocol-specific declaration or comment in {path}")
    guide = "\n".join(path.read_text() for path in (SRC/"doc").glob("*.adoc"))
    examples = required_text(SRC/"example/Jamfile")
    digest_target = "<library>/webcpp/hash//hash"
    require(digest_target not in examples.split("webcpp.example", 1)[0],
            "Digest dependency on structural examples")
    registrations = install_check.registrations(examples)
    require(registrations.keys() == install_check.CLIENTS.keys(), "Program inventory")
    programs = set((SRC / "example").rglob("*.cpp"))
    for stem in registrations:
        name = f"intrusive/examples/{install_check.CLIENTS[stem]}/{stem}"
        path = SRC / "example" / (name + ".cpp")
        require(path in programs, name)
        programs.remove(path)
        require(name + ".cpp" in guide and name + ".expected" in guide, name)
        required_text(path.with_suffix(".expected"))
        tests["example/" + stem] = "example"
    require(not programs, f"Unregistered programs {programs}")
    for client in (SRC / "example", SRC / "test", SRC / "bench"):
        for path in client.rglob("*"):
            if path.suffix in (".cpp", ".hpp"):
                require(not re.search(r'^\s*#\s*include\s*[<"]webcpp/hash\.hpp[>"]',
                                      path.read_text(), re.M), f"Use modular digest headers in {path}")
    return tests, indexed


def complete(actual, expected):
    require(bool(actual) and actual == expected, f"Missing or extra checks {actual.keys() ^ expected.keys()}")


def must_reject(operation):
    try:
        operation()
    except ValueError:
        return
    raise ValueError("Negative control was accepted")


def check_coverage(records, base):
    """Keep compile-only headers visible and validate the observed denominators."""
    headers = sorted(p.relative_to(base).as_posix() for p in base.rglob("*.hpp"))
    require([r["header"] for r in records] == [*headers, "total"], "Coverage inventory")
    for count, observed in (("lines", "hit"), ("functions", "called"), ("arcs", "taken")):
        require(all(0 <= int(r[observed]) <= int(r[count]) for r in records), observed)
        for field in (count, observed):
            require(sum(int(r[field]) for r in records[:-1]) == int(records[-1][field]) > 0,
                    "Coverage total " + field)


def support_test(client, name, header):
    """Link a split operation test to its calling translation unit."""
    # These checks follow the test driver's two explicit exception modes.
    client = re.sub(r"//[^\n]*|/\*.*?\*/", "", client, flags=re.S)
    header = re.sub(r"//[^\n]*|/\*.*?\*/", "", header, flags=re.S)
    test = "test_" + name + "_operations"
    include = rf'^\s*#\s*include\s*"support/{name}_operations.hpp"\s*$'
    require(re.search(include, client, re.M), f"Missing include for {test}")
    require(re.search(rf"\bvoid\s+{test}\s*\(\s*\)\s*\{{", header), f"Missing body for {test}")
    suite = re.search(r"\bvoid\s+run_tests\s*\(\s*\)\s*\{([^{}]*)\}", client)
    require(suite and re.search(rf"\b{test}\s*\(\s*\)\s*;", suite[1]), f"Missing call to {test}")
    main = re.search(r"\bint\s+main\s*\(\s*\)\s*\{(.*)", client, re.S)
    modes = re.search(r"#ifdef WEBCPP_HAS_EXCEPTIONS\s+(.*?)#else\s+(.*?)#endif",
                      main[1] if main else "", re.S)
    require(modes and all(re.search(r"\brun_tests\s*\(\s*\)\s*;", branch)
                          for branch in modes.groups()), "Missing run_tests invocation")


def check_inputs():
    table = rows(HERE/"acceptance.csv")
    validate_ids(table)
    declared = re.findall(r"^#### Scenario: ((?:FRC|MRK|COST|TRE)-[0-9]+) ",
                          required_text(HERE.parent/"specs/intrusive/spec.md"), re.M)
    required = {name for name in EXPECTED if name.startswith(("FRC-", "MRK-", "COST-", "TRE-"))}
    require(len(declared) == len(required) and set(declared) == required,
            "New scenario missing from Genesis")
    tests, paths = targets()
    for name in ("dense", "level"):
        support_test(required_text(SRC / "test/tree_test.cpp"), name,
                     required_text(SRC / f"test/support/{name}_operations.hpp"))
    check_coverage(rows(LOG / "gcov.csv"), SRC / "include/webcpp")
    check_coverage(rows(LOG / "gcov-examples.csv"), SRC / "example")
    must_reject(lambda: validate_ids(table[:-1]))
    must_reject(lambda: validate_ids(table+[table[0]]))
    must_reject(lambda: required_text(LOG/"absent-evidence.file"))
    must_reject(lambda: complete({}, tests))
    for file in ("profiles.log", "profiles-no.log"):
        log = required_text(LOG/file)
        for driver in (SRC/"test/interop").glob("*.cpp"):
            require(driver.stem + " " + sha(driver) in log, f"Stale {driver.name} in {file}")
        for token in ["10 Bitcoin", "36 BEP", "685 transparency", "128 public MLS",
                      "131 wire encodings", "3178 hashes", "47 Rust", "512 independent",
                      "8 cases including 1001 inclusion and 10 exclusion"]:
            require(log.count(token) == 1, f"Missing or duplicate profile results {token}")
    inputs = rows(HERE/"sources.csv")
    require(len(inputs) == len({r["suite_id"] for r in inputs}) == 719, "Source manifest")
    require(sum(int(r["cpp_records"] or 0) for r in inputs) == 968, "Corpus mismatch")
    for record in inputs:
        require(re.fullmatch("[a-f0-9]{64}", record["sha256"]), record["suite_id"])
    require(required_text(LOG/"extra.log").count("No errors detected.") == 2, "Extra clients")
    require(required_text(LOG/"isolation.log").count("PASS ") == 7, "Isolation clients")
    require(required_text(LOG/"replay.log").count("PASS ") == 4, "Standalone controls")
    require("rendered-check" in required_text(LOG/"guide.log"), "No rendered check")
    snippets = rows(LOG/"snippets.csv")
    from controls import install_check
    require(len(snippets) == len(install_check.excerpts()) and f"Verified {len(snippets)} tagged" in
            required_text(LOG/"example-review.log"), "Missing snippets")
    require(required_text(LOG/"example-review.log").count("PASS ") == 3, "Independent expected outputs")
    require("PASS inventory" in required_text(LOG/"workspace.log"), "Baseline differs")
    require("migration.csv 315" in required_text(LOG/"migration.log"), "Missing inventory")
    bench = {k: rows(LOG/f"measure-{k}.csv") for k in ("sequence", "sparse", "graph")}
    require(sum(map(len, bench.values())) == 64, "Incomplete measurements")
    for group in bench.values():
        for r in group:
            require(0 <= int(r["min_ns"]) <= int(r["median_ns"]) <= int(r["max_ns"]),
                    "Measurement out of range")
    for r in bench["sequence"]:
        require(len(r["samples_ns"].split()) == int(r["iterations"]), "Sample count")
    subprocess.run([sys.executable, "-B", HERE/"migration-check.py"], check=True)
    print("Negative controls rejected a missing ID, duplicate ID, missing log and empty lane")
    return table, tests, paths


def lane_files(supplied, mode):
    expected = RELEASE_TARGETS if mode == "release" else TARGETS
    files = {}
    for item in supplied:
        platform, filename = item.split("=", 1)
        require(platform in expected and platform not in files, platform)
        files[platform] = Path(filename)
    require(set(files) == expected, f"Expected {mode} lanes {sorted(expected)}")
    require(len({sha(src) for src in files.values()}) == len(files), "Duplicate XML input")
    for path in files.values():
        with path.open("rb") as xml:
            command = next((item.text for _, item in ET.iterparse(xml)
                            if item.tag == "command"), "")
        require(command and '"-a"' in command and '"--dump-tests"' in command,
                f"Not a clean B2 lane in {path}")
        variants = re.findall(r'"(?:variant=)?(release|debug|profile)"', command or "")
        require(variants == [mode] or (mode == "debug" and command and not variants),
                f"Wrong or missing B2 variant in {path}")
    return files


def read_lanes(root, supplied, tests, mode="debug"):
    files = lane_files(supplied, mode)
    sys.path.insert(0, str(root / "tools/report"))
    import lanes
    executions = []
    release_log = []
    for platform, filename in sorted(files.items()):
        lane = lanes.read_lane(platform, filename)
        require(not lane.outside, f"External build failure in {platform}")
        actual = {}
        for full_name, row in lane.rows.items():
            if row.library != "intrusive":
                continue
            name = full_name.removeprefix("intrusive/")
            require(name not in actual and row.builds and row.verdict() == lanes.PASS,
                    f"{platform} {row.name} missing or unsuccessful")
            # B2 may omit the default variant from its command. Check every build.
            segment = f"/{lane.toolset}/{mode}/"
            require(all(segment in "/" + build.directory + "/" for build in row.builds),
                    f"{platform} {row.name} wrong build variant")
            actual[name] = row.type
            executions.append([platform, lane.toolset, row.type, name, row.verdict()])
        complete(actual, tests)
        print(platform, lane.toolset, dict(Counter(actual.values())))
        if mode == "release":
            require(lane.toolset == platform, f"Unexpected compiler for {platform}")
            counts = Counter(actual.values())
            release_log.append(f"{platform} {counts} {filename.name} {sha(filename)}\n")
    report = "release.csv" if mode == "release" else "lanes.csv"
    save(LOG / report, ["target", "toolset", "kind", "name", "result"], executions)
    if mode == "release":
        (LOG / "release.log").write_text("".join(release_log), encoding="utf-8")
    else:
        save(LOG/"xml.csv", ["target", "file", "sha256"],
             [[k, v.name, sha(v)] for k,v in sorted(files.items())])


def check_frontier_costs():
    """Require the precise workload, layout and audit identities as well as timing totals."""
    compilers = ("gcc", "clang")
    models = {"canonical", "options", "alias", "member", "append",
              "static", "observed", "direct", "bear", "bear_direct"}
    clients = rows(LOG/"frontier-clients.csv")
    audits = rows(LOG/"frontier-audit.csv")
    samples = rows(LOG/"frontier-samples.csv")
    require(len(clients) == 20 and len(audits) == 100 and len(samples) == 6440,
            "Incomplete frontier cost comparison")
    groups = Counter((r["compiler"], r["model"], r["operation"], int(r["n"])) for r in samples)
    workloads = [("leaf", 1), ("pair", 2), ("fill", 5), ("finish", 5),
                 ("reduce", 5), ("reduce", 65537), ("reduce", 1000000)]
    workloads.extend((op, n) for op in ("walk", "reverse", "roots") for n in (13, 65535, 65537))
    require(groups == {(compiler, model, op, n): (7 if n == 1000000 else 21)
                       for compiler in compilers for model in models for op, n in workloads},
            "Missing or duplicate measurements")
    for compiler in compilers:
        selected = [r for r in clients if r["compiler"] == compiler]
        require({r["model"] for r in selected} == models, compiler)
        aliases = [r for r in selected if r["model"] in ("canonical", "alias", "options")]
        for field in ("exe_text_sha256", "dso_text_sha256"):
            hashes = {r[field] for r in aliases}
            require(len(hashes) == 1 and re.fullmatch("[a-f0-9]{64}", hashes.pop()), field)
        for n, pairs in [(1, 0), (2, 1), (5, 6), (65537, 65552), (1000000, 1000007)]:
            subset = [r for r in audits if r["compiler"] == compiler and int(r["leaves"]) == n]
            require({r["model"] for r in subset} == models, (compiler, n))
            require(len({r["root"] for r in subset}) == 1, "Different audit roots")
            for row in subset:
                count = 4 if row["model"] in ("bear", "bear_direct") else 6
                require([int(row[f]) for f in ("pairs", "wipes", "failed_wipes", "allocations")]
                        == [pairs, pairs*count, 0, 0], (compiler, n, row["model"]))
                if row["model"] in ("bear", "bear_direct", "observed"):
                    require((int(row["observed_hashes"]), int(row["observed_updates"])) ==
                            (2 * pairs, 3 * pairs), (compiler, n, row["model"]))
    for target in TARGETS:
        sizes = rows(LOG/f"levels-{target}.csv")
        require(len(sizes) == 132 and len({(r["profile"], r["count_bits"], r["leaves"])
                                          for r in sizes}) == 132, target)
        for r in sizes:
            levels = int(r["leaves"]).bit_length()
            require(levels == int(r["levels"]) <= int(r["count_bits"]) and
                    int(r["storage"]) == int(r["slot"]) * levels, r)


def resolve(row, paths):
    links = set()
    names = set()
    if row["scenario_id"] in ("TOP-MIG-005", "CUT-003", "CUT-004"):
        links.add("isolation.log")
    if row["family"] == "DOC":
        links.add("guide.log")
    if row["family"] == "TRE" and row["scenario_id"] not in ("TRE-010", "TRE-015"):
        links.update(["release.csv", "browser.csv"])
        if row["scenario_id"] == "TRE-009":
            links.update(["snippets.csv", "example-review.log", "install-results.csv"])
        else:
            links.add("tree-matrix.log")
    for item in filter(None, row["test"].split("|")):
        name = item.split("::")[0]
        if name == "workspace-check":
            names.add("checkout audit")
            links.add("workspace.log")
            continue
        code = (SRC if name.startswith(("test/", "example/")) else HERE) / name
        required_text(code)
        if row["family"] in ("FRC", "MRK", "TRE") and "::" in item:
            require(item.split("::")[1] in code.read_text(), f"Missing test {item}")
        if name.startswith("test/interop/"):
            names.add(code.stem+" (host)")
            links.update(["profiles.log", "profiles-no.log"])
        elif name.startswith("test/"):
            names.add(paths[code.name])
            links.add("lanes.csv")
        elif name.startswith("example/"):
            names.add("example/"+code.stem)
            links.add("lanes.csv")
        elif name == "controls/isolation.sh":
            names.add("structural compilation")
            links.add("isolation.log")
        elif name == "controls/profile_check.py":
            names.add("migrated profile replay")
            links.update(["profile-check.log", "profile-summary.csv", "profile-inputs.csv",
                          "profile-probes.csv", "profile-vectors.csv", "profile-dependencies.csv",
                          "profiles.log", "profiles-no.log"])
        elif name == "controls/acceptance_review.py":
            names.add("inherited assertion reconciliation")
            # The generated report is checked by publish after resolving the complete table.
            links.update(["lanes.csv", "xml.csv", "profiles.log", "profiles-no.log"])
        elif name == "controls/install_check.py":
            names.add("installed public clients")
            links.update(["install-results.csv", "install-manifest.csv", "install-check.log",
                          "install-deps.csv", "snippets.csv"])
        elif name == "controls/layout_assembly.py":
            names.add("native tree layout probes")
            links.add("layout-assembly/summary.csv")
        elif name == "controls/tree_comparison/check.py":
            names.add("native C17 and C++23 tree clients")
            reports = list((LOG / "tree-comparison").glob("*"))
            require(reports and all(path.is_file() for path in reports), "Missing C comparison")
            links.update(path.relative_to(LOG).as_posix() for path in reports)
        elif name in ("controls/borrowed.cpp", "controls/shared_top.cpp",
                      "controls/shared_gen.cpp", "controls/profile_edges.cpp",
                      "controls/profile_edges.sh"):
            names.add(code.stem + " (control)")
            links.add(code.stem.replace("_", "-") + ".log")
        elif name == "controls/frontier_report.py":
            names.add("native frontier comparisons")
            links.update(["frontier-code.csv", "frontier-clients.csv", "frontier-samples.csv",
                          "frontier-summary.csv", "frontier-audit.csv"])
            links.update(f"levels-{target}.csv" for target in TARGETS)
            check_frontier_costs()
        elif name.startswith("controls/"):
            names.add(code.stem+" (host)")
            if name != "controls/hash-client.cpp":
                links.add("replay.log")
            links.add("isolation.log" if name.endswith("hash-client.cpp") else code.stem+".log")
        elif name == "review_examples.py":
            names.add("compiled examples")
            links.update(["lanes.csv", "example-review.log", "snippets.csv"])
        elif name == "migration-check.py":
            links.add("migration.log")
            names.add("inventory")
        elif name == "verify.py":
            names.add("report")
            links.update(["lanes.csv", "xml.csv"])
        else:
            raise ValueError(item)
    state = row["expected_status"]
    require(state in {"pass", "blocked", "not_run"} and row["assertion_or_gap"], row)
    if state == "pass":
        require(names and links, row)
        for link in links:
            required_text(LOG/link)
    return [row["scenario_id"], row["family"], row["test"], "|".join(sorted(names)),
            row["assertion_or_gap"], row["storage"], row["oracle"], state,
            "|".join("evidence/"+link for link in sorted(links)) if state == "pass" else ""]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--lane", action="append", default=[])
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--check-inputs", action="store_true")
    options.add_argument("--import-lanes", choices=("debug", "release"),
                         help="Check and stage only the supplied B2 reports")
    args = parser.parse_args()
    if args.import_lanes:
        read_lanes(args.webcpp, args.lane, targets()[0], args.import_lanes)
        return
    table, tests, paths = check_inputs()
    if args.check_inputs:
        print("Input checks only, no pass status published.")
        return
    read_lanes(args.webcpp, args.lane, tests)
    from controls import acceptance_review
    acceptance_review.publish(table, paths, write=True)


if __name__ == "__main__":
    main()
