# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare a fresh build against the measured .text fingerprints."""

import argparse
import csv
from pathlib import Path

from frontier_build import ALL
from frontier_measure import COMPILERS


def compare(work, measured, output):
    with measured.open() as handle:
        reader = csv.reader(handle)
        next(reader)
        baseline = {(row[0], row[1]): row for row in reader}
    different = []
    total = 0
    with output.open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "image", "measured_bytes", "measured_sha256",
                         "rebuild_bytes", "rebuild_sha256", "identical_text"])
        for compiler in COMPILERS:
            for model in ALL:
                path = work / f"{compiler}-{model}.size"
                with path.open() as report:
                    row, = csv.reader(report)
                if row[:2] != [compiler, model] or len(row) != 10:
                    raise ValueError(path)
                control = baseline[compiler, model]
                for kind, pos in [("exe", 6), ("dso", 8)]:
                    before, after = control[pos:pos+2], row[pos:pos+2]
                    same = before == after
                    writer.writerow([compiler, model, kind, *before, *after, int(same)])
                    total += 1
                    if not same:
                        different.append((compiler, model, kind))
    print(total, "images compared,", len(different), "different code sections")
    if different:
        raise ValueError(different)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("measured", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    compare(args.work, args.measured, args.output)
