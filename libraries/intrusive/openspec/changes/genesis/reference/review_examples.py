# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check published snippets and run current public consumers against frozen expected values."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "source"
EXAMPLES = SOURCE / "example"
PROFILES = {
    "tree": "Tree options and structural capabilities",
    "bitcoin_frontier": "Bitcoin reduction rules and projections",
    "merkle_profiles": "BEP 52, RFC 9162 and Utreexo",
    "external_frontier": "external reversed Bitcoin level table",
    "bitcoin": "Core ordered txids",
    "taproot": "BIP 341 wallet scriptPubKey 5",
    "bittorrent": "BEP 52 file and piece verification",
    "consistency": "RFC 9162 log append",
    "mls": "RFC 9420 tree hashes",
    "linked_mls": "MLS public links and incidence",
    "mssmt": "MS-SMT asset commitments",
    "utreexo": "Utreexo historical peaks",
    "radix_quick": "Radix - radix quick",
    "ipv4": "Radix - ipv4",
    "ipv6": "Radix - ipv6",
    "prefix_search": "Radix - prefix search",
    "radix_aos": "Radix - radix aos",
    "radix_soa": "Radix - radix soa",
    "radix_wasm": "Radix - radix wasm",
    "compact": "Compact - compact",
    "terminal": "Terminal collapse", "checkpoints": "Bounded path reconstruction",
    "burst": "Buckets - burst",
    "hat": "Buckets - hat",
    "external": "Buckets - external",
    "capacity": "Buckets - capacity",
    "rank_select": "Succinct - rank select",
    "louds": "Succinct - louds",
    "constexpr": "Succinct - constexpr",
    "static_dictionary": "Succinct - static dictionary",
    "autocomplete": "Succinct - autocomplete",
}


def check(condition, label):
    if not condition:
        raise ValueError(label)


def dependencies(path, found):
    """Follow local sources and reusable example imports, keeping duplicate basenames distinct."""
    source = path.resolve().relative_to(EXAMPLES.resolve()).as_posix()
    if source in found:
        return found
    found.add(source)
    for included in re.findall(r'^#include "([^"]+)"', path.read_text(), re.M):
        dependencies(path.parent / included, found)
    for included in re.findall(r'^#include <(intrusive/examples/[^>]+)>', path.read_text(), re.M):
        dependencies(EXAMPLES / included, found)
    return found


def snippets():
    checks = []
    programs = {p.stem: dependencies(p, set()) for p in sorted(EXAMPLES.glob("intrusive/examples/*/*.cpp"))}
    check(programs.keys() == PROFILES.keys(), "example profile list")
    for path in [SOURCE / "README.md", HERE / "migration.md"]:
        check(not re.search(r"^```(?:c\+\+|cpp)", path.read_text(), re.M), "untested C++ block")
    for path in sorted((SOURCE / "doc").glob("*.adoc")):
        for match in re.finditer(r"include::\{examples\}/([\w/]+\.[ch]pp)\[tag=([\w-]+)", path.read_text()):
            filename, tag = match.groups()
            content = (EXAMPLES/filename).read_text()
            start, end = f"tag::{tag}[]", f"end::{tag}[]"
            check(content.count(start) == content.count(end) == 1, tag)
            body = content.split(start)[1].split(end)[0]
            check(content.index(start) < content.index(end) and body.strip(), tag)
            owners = [name for name in programs if filename in programs[name]]
            check(bool(owners), f"Uncompiled source {filename}")
            for owner in owners:
                checks.append([path.name, filename, tag, owner, PROFILES[owner],
                               hashlib.sha256(body.encode()).hexdigest()])
    check({row[3] for row in checks} == set(programs), "missing guide consumer")
    with (HERE/"evidence/snippets.csv").open("w") as stream:
        out = csv.writer(stream, lineterminator="\n")
        out.writerow(["section", "source", "tag", "program", "profile", "sha256"])
        out.writerows(checks)
    print(f"Verified {len(checks)} tagged source associations across {len(programs)} programs")


def run(binary, expected):
    output = subprocess.run([binary], check=True, stdout=subprocess.PIPE).stdout
    check(expected.read_bytes() == output, binary.name)
    return output.decode()


def main():
    args = argparse.ArgumentParser()
    args.add_argument("current_bin", type=Path)
    options = args.parse_args()
    snippets()
    programs = {name: run(options.current_bin / name, next(EXAMPLES.glob("intrusive/examples/*/" + name + ".expected")))
                for name in PROFILES}
    # Retain only the independently verified public values used in the comparison.
    anchors = {
        "bittorrent": ['27e4ccf8e3d554bfce504235da1292c2c8beb24ba5b3e1cd62f41bd692517fbe'],
        "mssmt": ['c7901fd145288ed984460ce100ce23dfea0c00435f01e836b8b2766f964c9a6f'],
        "taproot": ['b57bfa183d28eeb6ad688ddaabb265b4a41fbf68e5fed2c72c74de70d5a786f4', 'ccbd66c6f7e8fdab47b3a486f59d28262be857f30d4773f2d5ea47f7761ce0e2'],
    }
    for current, expected in anchors.items():
        actual = re.findall(r"[0-9a-f]{64}", programs[current])
        check(all(actual.count(value) == 1 for value in expected), current)
        print("PASS", current, *expected)


if __name__ == "__main__":
    main()
