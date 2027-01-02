#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run from the superproject root: python check-native.py REF XML MODE TOOLSET."""
from collections import Counter
from pathlib import Path
import sys

if len(sys.argv) != 5:
    raise SystemExit(__doc__)
ref, xml, mode, toolset = sys.argv[1:]
if mode not in ("debug", "release"):
    raise SystemExit("Expected debug or release")
sys.path[:0] = [str(Path("tools/report").resolve()), str(Path(ref).resolve())]
import lanes
import verify

expected, _ = verify.targets()
lane = lanes.read_lane("native", Path(xml))
problems = lanes.problems(lane)
if problems or lane.outside or lane.toolset != toolset:
    raise SystemExit(f"Unexpected native lane {lane.toolset}, expected {toolset}: {problems}")
variant = {"release":"rls", "debug":"dbg"}[mode] if toolset.startswith("msvc-") else mode
actual = {}
for full, row in lane.rows.items():
    if row.library != "intrusive":
        continue
    name = full.removeprefix("intrusive/")
    if name in actual or not row.builds or row.verdict() != lanes.PASS:
        raise SystemExit(f"Missing, failed or duplicate target: {name}")
    if any(f"/{toolset}/{variant}/" not in "/" + b.directory.replace(chr(92), "/") + "/"
           for b in row.builds):
        raise SystemExit(f"Unexpected build path for {full}: {row.builds}")
    actual[name] = row.type
verify.complete(actual, expected)
counts = Counter(actual.values())
if counts != {"compile": 63, "run": 106, "example": 31}:
    raise SystemExit(f"Unexpected inventory: {counts}")
print(lane.toolset, mode, counts, "all targets passed")
