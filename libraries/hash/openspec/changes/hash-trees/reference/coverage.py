# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Report distinct GCC lines, specializations and branch arcs for tree headers."""
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import sys

kinds = ('lines', 'functions', 'branches')
counts = {k: defaultdict(set) for k in kinds}
executed = {k: defaultdict(set) for k in kinds}
inputs = list(Path(sys.argv[1]).glob('*.gcov.json.gz'))
if not inputs:
    raise SystemExit('empty coverage directory')


def observe(kind, name, key, count):
    counts[kind][name].add(key)
    if count > 0:
        executed[kind][name].add(key)


for path in inputs:
    with gzip.open(path) as f:
        for part in json.load(f)['files']:
            name = part['file']
            if 'include/webcpp/hash/trees/' not in name:
                continue
            name = Path(name).name
            for fun in part['functions']:
                observe('functions', name, fun['name'], fun['execution_count'])
            for line in part['lines']:
                number = line['line_number']
                observe('lines', name, number, line['count'])
                for i, arc in enumerate(line['branches']):
                    key = (number, line.get('function_name', ''), i)
                    observe('branches', name, key, arc['count'])

writer = csv.writer(sys.stdout, lineterminator='\n')
writer.writerow(['header', 'metric', 'executed', 'total', 'percent', 'uncovered_lines'])
for kind in kinds:
    seen = hit = 0
    for name in sorted(counts[kind]):
        total = len(counts[kind][name])
        taken = len(executed[kind][name])
        missing = counts[kind][name] - executed[kind][name]
        writer.writerow([name, kind, taken, total, round(100 * taken / total, 2),
                         ' '.join(map(str, sorted(missing))) if kind == 'lines' else ''])
        seen += total
        hit += taken
    writer.writerow(['ALL', kind, hit, seen, round(100 * hit / seen, 2), ''])
