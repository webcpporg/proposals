# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Verify the C17 and C++23 clients, including the guide tables, offline."""

import argparse
import csv
import hashlib
from itertools import product
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[2]
DEFAULT = ROOT / "evidence/tree-comparison"
COMPILERS = ("gcc", "clang")
TYPES = ("example_tree", "incremental", "explicit_tree", "reordered_tree")
CLIENTS = ("c", *TYPES, "no_exceptions")
AUDITS = ("c_audit", "cpp_audit")
TIMED = tuple(product(COMPILERS, ("c", "example_tree", "no_exceptions")))
TRIALS = 21
REPEAT = 256
CASES = {
    "ascending": (range(1, 16), b"", 0),
    "duplicate": ([1, 2, 3, 3], b"", 0),
    "neighbors": ([1, 2, 2, 3], b"", 0),
    "repeated_pair": ([1, 2, 1, 2], b"", 0),
    "full": (range(1, 17), b"", 2),
    "short": ([1, 2], b"xyz", 1),
    "empty": ([], b"", 0),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def table(folder, name):
    with (folder / (name + ".csv")).open() as stream:
        return list(csv.DictReader(stream))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def checked_matrix(rows, fields, dimensions):
    names = tuple(fields.split())
    entries = {tuple(row[key] for key in names): row for row in rows}
    require(len(entries) == len(rows) and set(entries) == set(product(*dimensions)),
            "Incomplete or duplicate measurement " + fields)
    return entries


def identifier(index):
    return index.to_bytes(32, "little")


def inputs(case):
    ids, tail, _ = CASES[case]
    return b"".join(map(identifier, ids)) + tail


def reference(case):
    """Rebuild complete rows from scratch for each query and extract the expected events."""
    traces, lines, counts = [], [], []
    ids, _, _ = CASES[case]
    for n in range(1, min(len(ids), 15) + 1):
        traces.append("append")
        row = list(map(identifier, ids[:n]))
        mutated = False
        height = 0
        parents = (n & -n).bit_length() - 1
        phases = [[], []]
        while len(row) > 1:
            mutated |= any(left == right for left, right in zip(row[::2], row[1::2]))
            if len(row) % 2:
                row.append(row[-1])
            left, right = row[-2:]
            first = hashlib.sha256(left + right).digest()
            row = [hashlib.sha256(hashlib.sha256(a + b).digest()).digest()
                   for a, b in zip(row[::2], row[1::2])]
            # Only the rightmost parent of each row is new. A complete suffix is
            # committed during append. All remaining rows are temporary root work.
            phases[int(height >= parents)] += [
                "init", "wipe 112", "update " + left.hex(), "update " + right.hex(),
                "out " + first.hex(), "wipe 112", "init", "wipe 112", "update " + first.hex(),
                "out " + row[-1].hex(), "wipe 112"]
            height += 1
        traces += phases[0] + ["root"] + phases[1]
        lines.append(f"{n} {n.bit_count()} {int(mutated)} {row[0].hex()}")
        counts.append([n, n.bit_count(), parents, height - parents, 7 * parents,
                       7 * (height - parents), 4 * height])
    if len(ids) > 15:
        traces.append("append")
    if case == "ascending":
        anchor = "2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7"
        require(lines[4].endswith(anchor),
                "Unexpected five-leaf fixture")
    return traces, lines, counts


def encode(lines):
    return "".join(line + "\n" for line in lines).encode("ascii")


def verify_trace(case, trace):
    expected, _, _ = reference(case)
    require(trace == expected, "Wrong events for " + case)


def verify_runs(rows):
    runs = checked_matrix(rows, "compiler client case", [COMPILERS, CLIENTS + AUDITS, CASES])
    for (_, model, case), row in runs.items():
        traces, lines, _ = reference(case)
        expected = traces + lines if model in AUDITS else lines
        require(int(row["exit_code"]) == CASES[case][2] and int(row["prefixes"]) == len(lines)
                and row["output_sha256"] == sha(encode(expected)), row)


def verify_images(rows):
    images = checked_matrix(rows, "compiler client", [COMPILERS, CLIENTS])
    for (compiler, kind), row in images.items():
        fingerprint = row["text_sha256"]
        require(0 < int(row["text_bytes"]) < int(row["file_bytes"]) and
                re.fullmatch("[a-f0-9]{64}", fingerprint), row)
        if kind in TYPES:
            base = images[compiler, "example_tree"]
            require(row["verified_same_code"] == "1" and
                    (row["text_bytes"], fingerprint) == (base["text_bytes"], base["text_sha256"]),
                    "C++ text differs " + kind)
        else:
            require(row["verified_same_code"] == "", row)
    return images


def order(trial):
    index = (trial // 2) % len(TIMED)
    names = TIMED[index:] + TIMED[:index]
    return names[::-1] if trial % 2 else names


def summary(samples):
    expected = sha(encode(reference("ascending")[1]))
    groups = {key: [] for key in TIMED}
    require(len(samples) == TRIALS * len(TIMED), "Missing timing sample")
    for index, sample in enumerate(samples):
        trial, position = divmod(index, len(TIMED))
        key = (sample["compiler"], sample["client"])
        require(order(trial)[position] == key and sample["result_sha256"] == expected, sample)
        require((int(sample["trial"]), int(sample["position"]), int(sample["repeat"])) ==
                (trial, position + 1, REPEAT), sample)
        times = [int(sample[clock + "_ns"]) / REPEAT for clock in ("wall", "cpu")]
        require(min(times) > 0, sample)
        groups[key].append(times)
    result = []
    for key, times in groups.items():
        stats = []
        for clock in zip(*times):
            stats.extend([round(median(clock)), round(sorted(clock)[(95 * TRIALS - 1) // 100])])
        result.append([*key, *stats])
    return result


def fingerprints():
    examples = ROOT / "source/example/intrusive/examples"
    checked = list((ROOT / "source/include").rglob("*.hpp"))
    checked += [examples / name for name in ("bitcoin/frontier.hpp", "bitcoin/merkle.hpp",
                                            "support/digest.hpp", "support/hash_provider.hpp")]
    checked += [p for p in Path(__file__).resolve().parent.iterdir()
                if p.suffix in {".c", ".h", ".cpp", ".py"}]
    return "".join(f"{sha(path.read_bytes())}  {path.relative_to(ROOT)}\n"
                   for path in sorted(checked))


def verify_calls(rows):
    expected = {"br_sha256_init", "br_sha224_update", "br_sha256_out"}
    supported = set(product(COMPILERS, CLIENTS))
    sites = {key: {} for key in supported}
    for row in rows:
        key = (row["compiler"], row["client"])
        address = int(row["offset"], 16)
        require(key in supported and address not in sites[key] and int(row["destination"], 16)
                and row["instruction"] in {"call", "jmp"}, row)
        sites[key][address] = row["symbol"]
    for (compiler, client), calls in sites.items():
        require(set(calls.values()) == expected, (compiler, client))
        if client in TYPES:
            require(calls == sites[compiler, "example_tree"], "Different spelling call sites")


def guide_tables(images, times, counts):
    compilers = {"gcc": "GCC", "clang": "Clang"}
    names = {"c": "C17", "example_tree": "{cpp}23", "no_exceptions": "{cpp}23, exceptions off"}
    rows = [f"|{compilers[cc]} |{names[kind]} |{images[cc, kind]['text_bytes']} "
            f"|{cpu} |{p95}" for cc, kind, _, _, cpu, p95 in times]
    steps = [" ".join("|" + str(n) for n in counts[i-1]) for i in (1, 2, 3, 4, 5, 7, 8, 13, 15)]
    return "\n".join(steps), "\n".join(rows)


def verify_guide(images, times, counts):
    source = (ROOT / "source/doc/tree-comparison.adoc").read_text()
    for rows in guide_tables(images, times, counts):
        require("\n" + rows + "\n|===" in source, "Stale guide comparison")
    report = (ROOT / "tree-comparison.md").read_text()
    for suffix, start, end in [("cpp", "namespace wi", "static_assert(std::same_as<example_tree"),
                                ("c", "static void digest(", "typedef struct")]:
        body = Path(__file__).with_name("tree." + suffix).read_text()
        excerpt = body[body.index(start):body.index(end)].rstrip()
        require(excerpt in report, "Stale code excerpt " + suffix)


def verify(folder, guide=True):
    require((folder / "inputs.log").read_text() == fingerprints(), "Changed study inputs")
    verify_runs(table(folder, "runs"))
    verify_trace("ascending", (folder / "ascending.log").read_text().splitlines())
    expected_counts = reference("ascending")[2]
    require([[int(v) for v in row.values()] for row in table(folder, "counts")] == expected_counts,
            "Wrong operation counts")
    images = verify_images(table(folder, "text"))
    times = summary(table(folder, "samples"))
    require([list(row.values()) for row in table(folder, "summary")] ==
            [[str(v) for v in row] for row in times], "Inconsistent timing summary")
    verify_calls(table(folder, "calls"))
    for compiler in COMPILERS:
        assembly = (folder / (compiler + ".log")).read_text()
        require(assembly.count("[evaluate]") == 2 and "br_sha256_init" in assembly,
                "Missing side-by-side " + compiler + " assembly")
    if guide:
        verify_guide(images, times, expected_counts)
    print("TRE-010 COST-001 independent C17 control, 4 C++ type spellings, GCC and Clang, "
          f"{len(CASES)} inputs, {len(TIMED) * TRIALS} timing samples verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", nargs="?", type=Path, default=DEFAULT)
    parser.add_argument("--tables", action="store_true",
                        help="verify a fresh measurement and print the guide table bodies")
    args = parser.parse_args()
    verify(args.directory, guide=not args.tables)
    if args.tables:
        for rows in guide_tables(verify_images(table(args.directory, "text")),
                                 summary(table(args.directory, "samples")), reference("ascending")[2]):
            print(rows)
