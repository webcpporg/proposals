# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check Callgrind dumps and remove the matched empty-call calibration."""

import csv
import re
import sys
from collections import defaultdict
from pathlib import Path
from statistics import median

raw, out = map(Path, sys.argv[1:])
with (raw / "labels.csv").open() as fp:
    rows = list(csv.DictReader(fp))
assert len(rows) == 10 * 3 * 8 * 3
dumps = {}
for path in raw.glob("callgrind.*.*"):
    data = path.read_text(errors="replace")
    tag = re.search(r"^desc: Trigger: Client Request: (.+)$", data, re.M)[1]
    assert "events: Ir\n" in data and tag not in dumps
    total = int(re.search(r"^summary: (\d+)$", data, re.M)[1])
    assert total == int(re.search(r"^totals: (\d+)$", data, re.M)[1]), tag
    dumps[tag] = total
assert set(dumps) == {r["label"] for r in rows}
summary = int(re.search(r"Collected : (\d+)", (raw / "driver.log").read_text())[1])
assert sum(dumps.values()) == summary, (summary, sum(dumps.values()))
by_key = defaultdict(list)
with (out / "instruction-batches.csv").open("w") as fp:
    writer = csv.writer(fp, lineterminator="\n")
    writer.writerow("input phase op round loops raw_ir empty_ir net_ir_per_document".split())
    for r in rows:
        name, phase, op = r["input"], r["phase"], r["op"]
        measured = dumps[r["label"]]
        overhead = dumps[f"{name}-{phase}-empty_call-{r['round']}"]
        cost = (measured - overhead) / int(r["loops"])
        writer.writerow([name, phase, op, r["round"], r["loops"], measured, overhead, cost])
        if op != "empty_call":
            assert cost > 0
            by_key[name, phase, op].append(cost)
with (out / "instructions.csv").open("w") as fp:
    writer = csv.writer(fp, lineterminator="\n")
    writer.writerow("input phase op ir min_ir max_ir".split())
    for (name, phase, op), costs in by_key.items():
        assert len(costs) == 3
        writer.writerow([name, phase, op, median(costs), min(costs), max(costs)])
print(out.name, "checked", len(dumps), "regions totaling", summary, "Ir")
