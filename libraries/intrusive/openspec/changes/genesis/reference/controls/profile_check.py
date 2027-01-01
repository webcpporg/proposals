# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Audit recorded CUT-008 evidence, or replay both native modes into scratch."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys

from profile_vectors import validate_vectors, vector_ledger

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence"
INTEROP = ROOT / "source/test/interop"
CLIENTS = ("sequence", "mls", "forest", "sparse")
LOGS = {"on": "profiles.log", "off": "profiles-no.log"}
FIELDS = ("source_cases", "selected_cases", "excluded_cases", "cpp_records",
          "positive", "negative", "incomplete")

# Number of files and the seven independent source/record counts in FIELDS order.
PLAN = {
    "BTC": ("sequence", 3, 17, 17, 0, 24, 24, 0, 0),
    "BT2": ("sequence", 12, 20, 20, 0, 47, 42, 3, 2),
    "MLS": ("mls", 6, 132, 128, 4, 128, 128, 0, 0),
    "Utreexo": ("forest", 4, 76, 76, 0, 76, 74, 2, 0),
    "MS-SMT": ("sparse", 8, 9, 9, 0, 8, 7, 1, 0),
    "CT": ("sequence", 685, 685, 685, 0, 685, 43, 642, 0),
}
MANIFEST = "da8b40a8bd664960030dca4c9d566692949d1261486fd58ad4a9278640b864be"


def require(value, message):
    if not value:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_file(path, expected):
    require(digest(path) == expected, f"changed input {path}")


def read_table(path):
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def write_table(path, records):
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, records[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)


def inventory():
    path = ROOT / "sources.csv"
    check_file(path, MANIFEST)
    return read_table(path)


def summary(rows, mode):
    ids = {r["suite_id"] for r in rows}
    require(len(rows) == len(ids) == 719, "missing or duplicated source")
    local = {(r["fixture_root"], r["source_path"]) for r in rows if r["fixture_root"]}
    require(len(local) == 718, "missing or duplicated fixture")
    for row in rows:
        name = row["suite_id"]
        if name == "MMR-GRIN":
            require(not row["fixture_root"] and row["cpp_records"] == "0", name)
            continue
        require(row["fixture_root"] and re.fullmatch("[0-9a-f]{64}", row["sha256"]), name)
        require(row["execution_status"] == "pass" and row["expected"], name)
        counts = [int(row[k]) for k in FIELDS]
        require(min(counts) >= 0 and counts[0] == counts[1] + counts[2], name)
        require(counts[3] == sum(counts[4:]), name)
        require(bool(counts[2]) == bool(row["exclusion_reason"].strip()), name)

    result = []
    for profile, (driver, files, *expected) in PLAN.items():
        group = [r for r in rows if r["protocol"] == profile]
        actual = {k: sum(int(r[k]) for r in group) for k in FIELDS}
        require(len(group) == files and all(r["driver"] == driver for r in group), profile)
        require(list(actual.values()) == expected, f"changed partition for {profile}")
        result.append(dict(mode=mode, log=LOGS[mode], driver=driver, protocol=profile,
                           scope="auxiliary" if profile == "CT" else "primary",
                           files=files, **actual, generated=512 if profile == "Utreexo" else 0,
                           overlapping_records=28 if profile == "Utreexo" else 0))
    return result


def check_log(text):
    # Require the full ordered transcript, including every client's own source hash.
    def banner(name):
        return f"{name} {digest(INTEROP / (name + '.cpp'))}"

    expected = [
        banner("sequence"),
        "PASS 10 Bitcoin Core testnet blocks including 2 witness commitments",
        "PASS 36 BEP 52 FileHasher comparisons (9 lengths x 4 piece sizes)",
        "PASS 685 transparency-dev fixtures (98 prefixes, 98 inclusion, 489 subtree)",
        "PASS Bitcoin Core 9001-leaf benchmark root and 13 bitcoinjs mutation reductions",
        "PASS 11 libtorrent and anacrolix metadata fixtures",
        banner("mls"),
        "Verified 128 public MLS records",
        "Verified 131 wire encodings including 13 updated trees and 14 parent hashes",
        "Verified seven occupied parent edits and seven batched cache updates",
        "2036 positions, 3178 hashes and resolutions, 219 blank SHA-256 leaves",
        banner("forest"),
        "No errors detected.",
        "Checked 47 Rust and 29 Python cases (28 overlap if included) and 512 independent rebuilds",
        banner("sparse"),
        "No errors detected.",
        "MS-SMT checked 8 cases including 1001 inclusion and 10 exclusion proofs",
    ]
    require(text.splitlines() == expected, "stale, incomplete or unexpected profile log")


def verify_selection(rows, paths):
    # Compare the inventory classification with decoded upstream inputs.
    def read(key):
        return json.loads(paths[key].read_bytes())

    wg = read("MLS-S03")
    duplicates = [i for i, change in enumerate(read("MLS-S19")) if i < len(wg) and change == wg[i]]
    require(duplicates == [0, 1, 3, 4], "changed excluded MLS operations")
    rust = read("UTR-S01")
    python = read("UTR-S04")
    overlap = sum(case in rust[key] for key, group in python.items() for case in group)
    require(overlap == 28, "changed Utreexo overlap")
    metadata = {r["source_path"]: r["expected"] for r in read_table(ROOT / "sequence-sources.csv")
                if r["source_path"].endswith(".torrent")}
    require(len(metadata) == 11, "changed metadata selection")
    for row in rows:
        key, protocol = row["suite_id"], row["protocol"]
        source = row["source_path"]
        negative = incomplete = 0
        if protocol == "CT":
            cases, negative = 1, int(read(key)["wantErr"])
        elif source.endswith(".torrent"):
            verdict = metadata[source]
            require(verdict == row["expected"], key)
            cases, negative, incomplete = 1, int(verdict == "invalid"), int(verdict == "incomplete")
        elif key == "BTC-S001":
            cases = len(read(key)) - 1  # Column headings
        elif key in ("UTR-S01", "UTR-S04"):
            records = rust if key == "UTR-S01" else python
            cases = sum(len(group) for group in records.values())
            negative = sum(not test["expected"] for test in records["proof_tests"])
        elif protocol == "MS-SMT" and source.endswith(".json"):
            records = read(key)
            negative = len(records["error_test_cases"] or [])
            cases = len(records["valid_test_cases"] or []) + negative
        elif protocol in ("MLS", "Utreexo"):
            cases = len(read(key))
        else:
            continue
        require((cases, negative, incomplete) == tuple(int(row[field]) for field in
                ("source_cases", "negative", "incomplete")), f"wrong source classification {key}")


def probes(fixtures, paths):
    # Keep the original framing required by each client. Only the first
    # expected commitment in its input will change in the negative control.
    sequence = runpy.run_path(str(INTEROP / "sequence.py"))
    block = next(sequence["bitcoin"](fixtures))
    file = next(r for r in sequence["bittorrent"](fixtures) if r[1] == "1")
    yield "BTC", " ".join(block) + "\n", block[3], "Rejected block row 1"
    yield "BT2", " ".join(file) + "\n", file[3], "Rejected file row 1"

    mls = runpy.run_path(str(INTEROP / "mls.py"))
    tree = mls["record"](json.loads(paths["MLS-S10"].read_bytes())[0])
    require(tree[0] == "root", "missing MLS root input")
    row = " ".join(map(str, tree)) + "\n"
    yield "MLS", row * 128 + "end\n", tree[-1], "case 0 failed in root"

    forest = runpy.run_path(str(INTEROP / "forest.py"))
    row = next(forest["lines"](paths["UTR-S01"].parent))
    yield "Utreexo", "588\n" + (row + "\n") * 588, row.split()[-1], "case 0 failed"

    sparse = runpy.run_path(str(INTEROP / "sparse.py"))
    data = json.loads(paths["MSM-S01"].read_bytes())
    batch = sparse["cases"](data)[0]
    root = data["valid_test_cases"][0]["root_hash"]
    yield "MS-SMT", "8\n" + (batch + "\n") * 8, root, "run_case(table)"


def check_probe(accepted, rejected, diagnostic, marker):
    require(accepted == 0 and rejected == 1 and marker in diagnostic,
            f"missing expected divergence ({marker})")


def challenge(binary, payload, expected, marker):
    require(re.fullmatch("[0-9a-f]{64}", expected) and expected in payload, marker)
    changed = format(int(expected[0], 16) ^ 1, "x") + expected[1:]
    wrong = payload.replace(expected, changed, 1)
    good, bad = [subprocess.run([binary], text=True, input=data, capture_output=True, timeout=60)
                 for data in (payload, wrong)]
    check_probe(good.returncode, bad.returncode, bad.stderr, marker)
    return good.returncode, bad.returncode


OUTPUTS = (*LOGS.values(), "profile-summary.csv", "profile-inputs.csv",
           "profile-dependencies.csv", "profile-vectors.csv", "profile-probes.csv",
           "profile-check.log")
ALGORITHMS = {"sequence": "consistency", "mls": "fold_hashes", "forest": "forest",
              "sparse": "sparse", "edges": "sequence"}
ADAPTERS = {
    "sequence": ('bitcoin/frontier', 'torrent/frontier', 'ct/frontier'),
    "mls": ('mls/tree',),
    "forest": ('utreexo/frontier', 'utreexo/forest'),
    "sparse": ('mssmt/tree',),
    "edges": ('bitcoin/frontier', 'torrent/frontier', 'mssmt/tree', 'utreexo/forest'),
}
SUPPORT = "tools/throw_exception.cpp"
EXTERNAL = {
    SUPPORT, "libs/config/include/webcpp/config.hpp", "libs/config/include/webcpp/version.hpp",
    *(f"libs/hash/include/webcpp/hash/{name}.hpp" for name in
      ("config", "error", "digest", "byte_pieces", "kdf", "hmac", "detail/limits",
       "detail/engines", "backends/hash2")),
    *(f"libs/secure/include/webcpp/secure/{name}.hpp" for name in
      ("config", "erase_secret", "timing_guard", "detail/wipe")),
}
SCRIPTS = {"sources.csv", "sequence-sources.csv", "run_profiles.py",
           "controls/profile_check.py", "controls/profile_vectors.py",
           "controls/profile_test.py", "controls/profile_edges.sh",
           *(f"source/test/interop/{name}.py" for name in CLIENTS)}
UNITS = {name: f"source/test/interop/{name}.cpp" for name in CLIENTS}
UNITS["edges"] = "controls/profile_edges.cpp"


def project_path(origin, path):
    require(origin and path, "incomplete project input")
    rel = Path(path)
    require(not rel.is_absolute() and ".." not in rel.parts, f"nonportable path {rel}")
    if origin == "reference":
        require(path in SCRIPTS or path in UNITS.values() or
                (path.startswith(("source/include/webcpp/intrusive/", "source/example/"))
                 and path.endswith(".hpp")), path)
    else:
        require(origin == "webcpp" and path in EXTERNAL, path)


def validate_dependencies(records):
    groups = {(mode, driver): set() for mode in LOGS for driver in UNITS}
    for record in records:
        group = record["mode"], record["driver"]
        path = record["path"]
        project_path(record["origin"], path)
        require(group in groups and path not in groups[group] and path not in SCRIPTS, path)
        groups[group].add(path)
    for name, unit in UNITS.items():
        enabled = groups["on", name]
        disabled = groups["off", name]
        required = {unit, f"source/include/webcpp/intrusive/algorithm/{ALGORITHMS[name]}.hpp",
                    "libs/hash/include/webcpp/hash/backends/hash2.hpp",
                    *(f"source/example/intrusive/examples/{adapter}.hpp" for adapter in ADAPTERS[name])}
        require(required <= enabled and SUPPORT not in enabled, f"incomplete client {name}")
        owners = {p.split("/")[4] for p in enabled if p.startswith("source/example/intrusive/examples/")}
        require(owners == {"support", *(path.split("/")[0] for path in ADAPTERS[name])},
                f"unexpected profile in {name}")
        require(disabled == enabled | {SUPPORT}, f"unexpected dependency difference in {name}")


def inputs(webcpp, boost, cxx):
    # Use the same flags as the build and ask for project headers per translation unit.
    flags = runpy.run_path(str(ROOT / "run_profiles.py"))["compiler_flags"]
    files = {("reference", path): ROOT / path for path in SCRIPTS}
    records = []
    for mode in LOGS:
        common = flags(webcpp, boost, cxx, mode == "off")
        for name, unit in UNITS.items():
            sources = [ROOT / unit]
            if mode == "off":
                sources.append(webcpp / SUPPORT)
            deps = subprocess.check_output([*common, "-MM", "-MT", "client", *sources], text=True)
            paths = {Path(p).resolve() for line in deps.replace("\\\n", " ").splitlines()
                     for p in shlex.split(line.removeprefix("client: "))}
            for path in paths:
                if path.is_relative_to(ROOT):
                    origin, rel = "reference", path.relative_to(ROOT).as_posix()
                else:
                    origin, rel = "webcpp", path.relative_to(webcpp).as_posix()
                project_path(origin, rel)
                files[origin, rel] = path
                records.append(dict(mode=mode, driver=name, origin=origin, path=rel))
    validate_dependencies(records)
    checksums = [dict(origin=origin, path=path, sha256=digest(files[origin, path]))
                 for origin, path in sorted(files)]
    return checksums, sorted(records, key=lambda r: (r["mode"], r["driver"], r["origin"], r["path"]))


def audit(dest, webcpp=None):
    receipt = (dest / "profile-check.log").read_text().splitlines()
    require(len(receipt) == 5 + len(OUTPUTS[:-1]) and receipt[0].startswith("compiler ") and
            receipt[1].startswith("boost ") and receipt[2] == "718 verified input files",
            "incomplete replay receipt")
    for index, mode in enumerate(LOGS, start=3):
        require(receipt[index] == f"exceptions {mode} exit 0 verified 5 divergences", mode)
    for line, name in zip(receipt[5:], OUTPUTS[:-1], strict=True):
        require(line == f"{digest(dest / name)}  {name}", f"changed output {name}")

    table = read_table(dest / "profile-summary.csv")
    expected = [row for mode in LOGS for row in summary(inventory(), mode)]
    require(table == [{k: str(v) for k, v in row.items()} for row in expected],
            "profile totals diverge")
    for log in LOGS.values():
        check_log((dest / log).read_text())

    seen = set()
    for row in read_table(dest / "profile-inputs.csv"):
        origin, path = row["origin"], row["path"]
        project_path(origin, path)
        require((origin, path) not in seen, f"duplicate {path}")
        seen.add((origin, path))
        base = ROOT if origin == "reference" else webcpp
        if base is not None:
            check_file(base / path, row["sha256"])
    dependencies = read_table(dest / "profile-dependencies.csv")
    validate_dependencies(dependencies)
    observed = {(r["origin"], r["path"]) for r in dependencies}
    require(observed | {("reference", path) for path in SCRIPTS} == seen, "dependency closure")
    validate_vectors(read_table(dest / "profile-vectors.csv"), inventory())

    probes_seen = read_table(dest / "profile-probes.csv")
    primary = [(r["mode"], r["protocol"]) for r in table if r["scope"] == "primary"]
    require([(r["mode"], r["protocol"]) for r in probes_seen] == primary, "missing probes")
    for probe in probes_seen:
        require(probe["original_exit"] == "0" and probe["changed_exit"] == "1" and
                probe["diagnostic"], "unexpected divergence result")


def replay(webcpp, boost, fixtures, dest, cxx):
    require(not dest.is_relative_to(ROOT), "use an external scratch directory")
    rows = inventory()
    table = [row for mode in LOGS for row in summary(rows, mode)]
    paths = {}
    for row in rows:
        if row["fixture_root"]:
            path = fixtures / row["fixture_root"] / row["source_path"]
            check_file(path, row["sha256"])
            paths[row["suite_id"]] = path
    require(len(paths) == 718, "incomplete corpus")
    # The two additional draft files are byte-identical to selected JSON inputs.
    # A reduced archive may omit them. When present, confirm the exclusion.
    for key in ("MSM-S02", "MSM-S03"):
        other = paths["MSM-S05"].with_name(paths[key].name)
        if other.exists():
            check_file(other, digest(paths[key]))
    verify_selection(rows, paths)
    dest.mkdir(exist_ok=True, parents=True)
    compiler = subprocess.check_output([cxx, "--version"], text=True).splitlines()[0]
    version = re.search(r"^#define BOOST_VERSION (\d+)$",
                        (boost / "boost/version.hpp").read_text(), re.MULTILINE)
    receipt = [f"compiler {compiler}", f"boost {version[1]}", f"{len(paths)} verified input files"]
    checksums, dependencies = inputs(webcpp, boost, cxx)
    controls = []
    for mode, log in LOGS.items():
        command = [sys.executable, "-B", ROOT / "run_profiles.py", webcpp, boost, fixtures,
                   dest / mode, "--cxx", cxx]
        if mode == "off":
            command.append("--no-exceptions")
        with (dest / log).open("w") as output:
            run = subprocess.run(command, stdout=output, stderr=subprocess.STDOUT, check=True)
        check_log((dest / log).read_text())
        for profile, payload, expected, marker in probes(fixtures, paths):
            binary = dest / mode / PLAN[profile][0]
            good, bad = challenge(binary, payload, expected, marker)
            controls.append(dict(mode=mode, protocol=profile, original_exit=good,
                                 changed_exit=bad, diagnostic=marker))
        count = sum(row["mode"] == mode for row in controls)
        receipt.append(f"exceptions {mode} exit {run.returncode} verified {count} divergences")
    for row in checksums:
        base = ROOT if row["origin"] == "reference" else webcpp
        check_file(base / row["path"], row["sha256"])
    ledger = vector_ledger(rows, *(read_table(dest / mode / "records.csv") for mode in LOGS))
    write_table(dest / "profile-vectors.csv", ledger)
    write_table(dest / "profile-dependencies.csv", dependencies)
    write_table(dest / "profile-summary.csv", table)
    write_table(dest / "profile-inputs.csv", checksums)
    write_table(dest / "profile-probes.csv", controls)
    receipt.extend(f"{digest(dest / name)}  {name}" for name in OUTPUTS[:-1])
    (dest / "profile-check.log").write_text("\n".join(receipt) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--replay", nargs=4, type=Path, metavar=("WEB_CPP", "BOOST", "FIXTURES", "OUT"))
    parser.add_argument("--cxx", default="g++")
    args = parser.parse_args()
    dest, webcpp = EVIDENCE, None
    if args.replay:
        webcpp, boost, fixtures, dest = [path.resolve() for path in args.replay]
        replay(webcpp, boost, fixtures, dest, args.cxx)
    audit(dest, webcpp)
    print("CUT-008 checked both modes, each with 283 sourced primary records, "
          "512 independent rebuilds, 685 auxiliary CT records and 5 divergence probes")


if __name__ == "__main__":
    main()
