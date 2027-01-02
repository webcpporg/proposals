# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Cross-check the declared family inventory against direct unit clients."""
import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import sys

REF = Path(__file__).resolve().parents[1]
SRC = REF / "source"
INCLUDE = SRC / "include/webcpp/intrusive/algorithm"
sys.path.insert(0, str(REF))
from verify import require, rows, targets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sources-only", action="store_true")
    args = parser.parse_args()
    _, index = targets()
    calls = {}
    for file, target in index.items():
        source = (SRC / "test" / file).read_text()
        calls[file] = set(re.findall(
            r"\b(?:wi|webcpp::intrusive)::(\w+)(?:<[^;\n]+?>)?\s*\(", source))
    # The review lists every function by family. Check the current public declaration
    # style independently and fail if an entry or header is missing.
    tables = dict(re.findall(r"^\| (\w+\.hpp) \| ([\w, ]+) \|", (REF / "algorithms.md").read_text(), re.M))
    families = sorted(INCLUDE.glob("*.hpp"))
    require({f.name for f in families} == set(tables), "Unexpected algorithm family")
    checked = []
    for header in families:
        source = re.sub(r"namespace detail \{.*?\}  // namespace detail", "",
                        header.read_text(), flags=re.S)
        overloads = Counter(re.findall(r"^\[\[nodiscard\]\].*? (?!decltype\()(\w+)\(", source, re.M))
        require(set(overloads) == set(tables[header.name].split(", ")), header.name)
        for name, count in overloads.items():
            clients = sorted(file for file, uses in calls.items() if name in uses)
            require(clients, name)
            checked.append((header.name, name, count, clients))
    if args.sources_only:
        print("Source references", len(checked), "names", sum(r[2] for r in checked), "declarations")
        return
    results = rows(REF / "evidence/lanes.csv") + rows(REF / "evidence/release.csv")
    runtime = {(r["target"], r["name"]) for r in results
               if r["kind"] == "run" and r["result"] == "pass"}
    expected = {"native", "wasip2", "wasip3", "emscripten", "gcc-14", "clang-linux-24"}
    output = csv.writer(sys.stdout, lineterminator="\n")
    output.writerow(["header", "name", "declarations", "direct_unit_sources", "b2_programs"])
    for header, name, count, clients in checked:
        names = sorted({index[f]+suffix for f in clients for suffix in ("", "_no_exceptions")})
        for program in names:
            require(all((target, program) in runtime for target in expected), (name, program))
        output.writerow(["algorithm/" + header, name, count, "|".join(clients), "|".join(names)])


if __name__ == "__main__":
    main()
