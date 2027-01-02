# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Record both outcomes at every condition range exported by LLVM."""

import csv
import json
import sys
from pathlib import Path

HEADERS = {"algorithm/prefix.hpp", "bit_vector.hpp", "bucket_tree.hpp",
           "compressed_sparse.hpp", "radix.hpp", "succinct.hpp"}


def group(branches):
    """Collect observations without dropping unvisited or folded locations."""
    counts = {}
    for branch in branches:
        if len(branch) != 9 or any(type(x) is not int or x < 0 for x in branch):
            raise ValueError("expected an LLVM branch region and unsigned counts")
        values = counts.setdefault(tuple(branch[:4]), [0, 0])
        for index in range(2):
            values[index] += branch[4 + index]
    if not counts:
        raise ValueError("empty source profile")
    return counts


def report(destination, filenames):
    if len(filenames) != len(set(filenames)):
        raise ValueError("repeated translation unit")
    files = {}
    for source in filenames:
        (data,) = json.loads(source.read_bytes())["data"]
        if not data["files"]:
            raise ValueError(f"empty export in {source.name}")
        for record in data["files"]:
            key = record["filename"].partition("/webcpp/intrusive/")[2]
            files.setdefault(key, []).extend(record["branches"])
    if set(files) != HEADERS:
        raise ValueError(f"wrong headers {sorted(files)}")
    with destination.open("w", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["header", "line", "column", "end_line", "end_column",
                         "true_count", "false_count"])
        total = covered = 0
        for key in sorted(files):
            regions = group(files[key])
            for coords, hits in sorted(regions.items()):
                writer.writerow([key, *coords, *hits])
            n = sum(hit > 0 for hits in regions.values() for hit in hits)
            print(f"{key} {n}/{2 * len(regions)}")
            covered += n
            total += 2 * len(regions)
        print(f"Source outcomes {covered}/{total}, unobserved {total - covered}")


if __name__ == "__main__":
    report(Path(sys.argv[1]), list(map(Path, sys.argv[2:])))
