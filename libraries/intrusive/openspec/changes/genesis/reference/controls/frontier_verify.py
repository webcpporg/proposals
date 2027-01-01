# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check the recorded benchmark matrices without native compilers or archived sources."""

import argparse
import csv
from itertools import product
from pathlib import Path
import re
from shutil import copyfile
from tempfile import TemporaryDirectory

from frontier_build import ALL, ROOT, digest
from frontier_iteration import report
from frontier_measure import COMPILERS, OPS
from frontier_report import audit, summarize

EVIDENCE = ROOT / "evidence"


def fingerprints():
    # Include the measured clients, the layout-only examples and the generic interface.
    paths = sorted((ROOT / "source/include").rglob("*.hpp"))
    examples = ROOT / "source/example/intrusive/examples"
    for unit in ("bitcoin/frontier.hpp", "bitcoin/merkle.hpp", "support/digest.hpp",
                 "support/hash_provider.hpp", "ct/frontier.hpp", "torrent/frontier.hpp",
                 "torrent/merkle.hpp", "utreexo/frontier.hpp"):
        paths.append(examples / unit)
    paths.append(ROOT / "controls/measure_levels.cpp")
    paths.extend(sorted((ROOT / "controls").glob("frontier_*.*")))
    return "".join(f"{digest(p)}  {p.relative_to(ROOT).as_posix()}\n"
                   for p in paths if p.suffix in {".cpp", ".hpp", ".py"})


def rows(folder, name, keys, dimensions):
    path = folder / ("frontier-" + name + ".csv")
    with path.open() as stream:
        records = list(csv.DictReader(stream))
    index = {tuple(r[k] for k in keys): r for r in records}
    if len(index) != len(records) or set(index) != set(product(*dimensions)):
        raise ValueError(path)
    for record in records:
        for key, field in record.items():
            if key.endswith("sha256") and not re.fullmatch("[0-9a-f]{64}", field):
                raise ValueError((key, field))
    return index


def check_run(folder, temp):
    for name in ("samples.csv", "layout.csv"):
        copyfile(folder / ("frontier-" + name), temp / name)
    summarize(temp, temp, 7)
    summary = "frontier-summary.csv"
    if (temp / summary).read_bytes() != (folder / summary).read_bytes():
        raise ValueError(folder / summary)
    pair = ["compiler", "model"]
    groups = [COMPILERS, ALL]
    rows(folder, "layout", pair, groups)
    sizes = rows(folder, "clients", pair, groups)
    bodies = rows(folder, "code", pair + ["op"], groups + [OPS])
    for cc in COMPILERS:
        aliases = ("canonical", "options", "alias")
        for key in ("exe_text_sha256", "dso_text_sha256"):
            if len({sizes[cc, name][key] for name in aliases}) != 1:
                raise ValueError((cc, key))
        for op in OPS:
            if len({bodies[cc, name, op]["instruction_sha256"] for name in aliases}) != 1:
                raise ValueError((cc, op))
    print(folder.name, "complete client, layout and assembly matrices with equal aliases")


def check_controls(temp):
    counts = ("1", "2", "5", "65537", "1000000")
    tests = rows(EVIDENCE, "audit", ["compiler", "model", "leaves"], [COMPILERS, ALL, counts])
    for cc, name in product(COMPILERS, ALL):
        with (temp / f"{cc}-{name}.checks").open("w") as handle:
            writer = csv.writer(handle, lineterminator="\n")
            for n in counts:
                writer.writerow(list(tests[cc, name, n].values())[2:])
    audit(temp, temp)
    filename = "frontier-audit.csv"
    if (temp / filename).read_bytes() != (EVIDENCE / filename).read_bytes():
        raise ValueError(filename)
    print(len(tests), "checked roots, pair counts, allocations, wipes and observed calls")
    names = ("intrusive/frontier_traits.hpp", "intrusive/algorithm/compute_root.hpp",
             "intrusive/frontier.hpp", "intrusive/basic_tree.hpp",
             "intrusive/incremental_tree.hpp", "intrusive/algorithm.hpp", "intrusive.hpp")
    probes = rows(EVIDENCE, "headers", ["compiler", "header", "repeat"],
                  [COMPILERS, names, ("1", "2", "3")])
    for cc in COMPILERS:
        if len({r["exe_text_sha256"] for r in probes.values() if r["compiler"] == cc}) != 1:
            raise ValueError(cc + " include text mismatch")
    print(len(probes), "checked header probes")


def check_rebuild():
    sizes = rows(EVIDENCE, "clients", ["compiler", "model"], [COMPILERS, ALL])
    compared = rows(EVIDENCE, "rebuild", ["compiler", "model", "image"],
                    [COMPILERS, ALL, ("exe", "dso")])
    for (cc, model, image), row in compared.items():
        if row["identical_text"] != "1":
            raise ValueError(row)
        for suffix in ("bytes", "sha256"):
            expected = sizes[cc, model][image + "_text_" + suffix]
            if row["measured_" + suffix] != expected or row["rebuild_" + suffix] != expected:
                raise ValueError(row)
    print(len(compared), "checked rebuilt image fingerprints")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inputs", action="store_true",
                        help="Print input digests for a new run instead of verifying a report")
    if parser.parse_args().inputs:
        print(fingerprints(), end="")
        raise SystemExit
    if (EVIDENCE / "frontier-inputs.log").read_text() != fingerprints():
        raise ValueError("Benchmark inputs differ from the recorded files")
    with TemporaryDirectory() as scratch:
        check_run(EVIDENCE, Path(scratch))
        check_controls(Path(scratch))
        check_rebuild()
    report(EVIDENCE / "frontier-adjacent.csv")
