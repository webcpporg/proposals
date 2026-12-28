# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Audit the candidate evidence and optionally refresh the per-target table.

Usage: python3 verify.py PATH_TO_HASH [--reports OFFICIAL_REPORT_DIRECTORIES ...]
Each directory must be the result of report.py for one lane. Pass --strict
to require all four supported local toolsets and all scenario rows green.
"""
import argparse
from collections import Counter
import csv
from hashlib import sha256
from pathlib import Path
import re

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('hash', type=Path)
parser.add_argument('--reports', type=Path, nargs='+')
parser.add_argument('--strict', action='store_true')
args = parser.parse_args()
root = args.hash
spec = (here.parent / 'specs/hash/spec.md').read_text()
expected = {f'{group}-{i:03}' for group in ('GEN', 'BTC', 'BT2', 'MLS', 'UTR', 'MSM')
            for i in range(1, 51 if group == 'GEN' else 21)}
lanes = {'native', 'wasip2', 'wasip3', 'emscripten'}


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def read(name):
    with (here / name).open() as stream:
        return list(csv.DictReader(stream))


def exact(values, keys, label):
    values = Counter(values)
    require(set(values) == keys and max(values.values()) == 1,
            f'{label}: missing {keys - values.keys()}, extra {values.keys() - keys}, '
            f'duplicated {[k for k, v in values.items() if v != 1]}')


scenarios = re.findall(r'#### Scenario: (\w+-\d+) .*?\n+\- \*\*GIVEN\*\* .+?\n'
                       r'- \*\*WHEN\*\* .+?\n- \*\*THEN\*\* (.+)', spec)
exact((row[0] for row in scenarios), expected, 'spec')
inc = root / 'include/webcpp/hash'
headers = {'trees.hpp'} | {str(p.relative_to(inc)) for p in (inc / 'trees').rglob('*.hpp')}
exact((row['header'] for row in read('headers.csv')), headers, 'header matrix')
targets = {}
jam = (root / 'test/Jamfile').read_text()
for header in headers:
    name = 'hash/' + header
    require(jam.count(name) == 1, f'{name} has no unique header check')
    targets['alone-' + name[:-4].replace('/', '-')] = 'compile'
guide = (root / 'doc/trees.adoc').read_text()
examples = (root / 'example/Jamfile').read_text()
for path in sorted((root / 'example').glob('trees*.cpp')):
    require(f'webcpp.example {path.name}' in examples, f'unregistered example {path}')
    for part in [path, path.with_suffix('.expected')]:
        require(part.is_file() and f'{{examples}}/{part.name}[' in guide,
                f'missing example or documentation {part}')
    targets['example/' + path.stem] = 'example'
for path in (root / 'test').glob('trees*_test.cpp'):
    name = path.stem.removesuffix('_test')
    require(f'hash-run {name} :' in jam, f'unregistered test {name}')
    targets[name] = targets[name + '_no_exceptions'] = 'run'

if args.reports:
    records = []
    for directory in args.reports:
        start = len(records)
        page = (directory / 'hash.html').read_bytes()
        digest = sha256(page).hexdigest()
        for line in page.decode().splitlines():
            if 'role="rowheader"' not in line or 'class="type"' not in line:
                continue
            fields = re.split(r'</th>|</td>', line)
            name, kind = (re.sub('<[^>]+>', '', x).strip() for x in fields[:2])
            if kind == 'example':
                name = 'example/' + name
            if name not in targets:
                continue
            for part in fields[2:]:
                match = re.search('class="cell ([^"]+)" data-lane="([^"]+)"', part)
                if match:
                    result, lane = match.groups()
                    records.append([lane, name, kind, result, digest])
        require(len(records) > start, f'empty report {directory}')
    columns = ['lane', 'target', 'action', 'status', 'hash_html_sha256']
    runs = [dict(zip(columns, row, strict=True)) for row in sorted(records)]
else:
    runs = read('runs.csv')

seen = {row['lane'] for row in runs}
require(seen and seen <= lanes, 'unknown or empty lane set')
for lane in sorted(seen):
    group = [row for row in runs if row['lane'] == lane]
    exact((row['target'] for row in group), targets.keys(), lane)
    hashes = {row['hash_html_sha256'] for row in group}
    require(len(hashes) == 1 and re.fullmatch('[0-9a-f]{64}', next(iter(hashes))),
            f'{lane} missing or inconsistent report digest')
    for row in group:
        require(row['action'] == targets[row['target']] and row['status'] == 'pass',
                f'{lane} failed or skipped {row}')
    print(lane, dict(Counter(row['action'] for row in group)))
symbols = read('symbols.csv')
categories = {
    'type': 'public_types', 'concept': 'concepts', 'alias': 'associated_types',
    'deleted': 'deleted_overloads', 'call': 'public_functions',
    'field': 'data_members_and_enumerators', 'constant': 'data_members_and_enumerators',
    'enumerator': 'data_members_and_enumerators',
}
matrix = read('headers.csv')
expected_names = {(row['header'], column, name) for row in matrix
                  for column in set(categories.values()) for name in row[column].split()}
actual_names = {(row['header'], categories.get(row['kind']), row['qualified_name'])
                for row in symbols}
require(expected_names == actual_names,
        f'symbol matrix: missing {expected_names - actual_names}, extra {actual_names - expected_names}')
declarations = {(row['header'], row['qualified_name'], row['declaration_line']) for row in symbols}
require(len(declarations) == len(symbols), 'symbol matrix: duplicate declaration')
calls = Counter(row['header'] for row in symbols if row['kind'] == 'call')
for row in matrix:
    require(calls[row['header']] == int(row['callable_overloads']),
            f'unaccounted overload in {row["header"]}')
for symbol in symbols:
    if symbol['kind'] == 'call':
        tests = symbol['measured_test_targets'].split()
        require(tests and all(targets.get(name) == 'run' for name in tests),
                f'unaccounted symbol {symbol}')
for inventory in here.glob('*-sources.csv'):
    for row in read(inventory.name):
        count = row['applicable_cases']
        if count.isdigit() and int(count):
            require(row['execution_status'].lower() in ('pass', 'passed'),
                    f'unprocessed vector group {row["suite_id"]}')
trace = read('traceability.csv')
exact((row['scenario_id'] for row in trace), expected, 'traceability')
for row in trace:
    key = row['scenario_id']
    require(row['expected_result'] == dict(scenarios)[key], f'stale scenario {key}')
    local = row['test_file'] in ('verify.py', 'verify_lane_test.py')
    path = (here if local else root) / row['test_file']
    if local:
        require((here / row['fixture']).is_file(), f'missing test {key} fixture')
    require(path.is_file() and row['test_name'] in path.read_text(), f'missing test {key}')
    require(row['header'] in headers, f'unknown header {key}')
    require(row['status'] in ('pass', 'fail', 'blocked', 'not_run'), f'bad status {key}')
    require((here / row['evidence']).is_file(), f'missing evidence for {key}')
    if row['status'] == 'pass':
        require(row['actual_result'], f'empty result {key}')
        if row['evidence'] == 'runs.csv':
            require(any(r['lane'] == 'native' and r['target'] == row['test_target']
                        for r in runs), f'unexecuted {key}')
        else:
            require(row['oracle'] and row['fixture'], f'no external evidence {key}')
print(len(trace), 'scenarios', dict(Counter(row['status'] for row in trace)))
if args.strict:
    require(seen == lanes, f'missing lanes {lanes - seen}')
    require(all(row['status'] == 'pass' for row in trace), 'unclosed scenarios')
if args.reports:
    with (here / 'runs.csv').open('w') as f:
        writer = csv.DictWriter(f, fieldnames=columns, lineterminator='\n')
        writer.writeheader()
        writer.writerows(runs)
