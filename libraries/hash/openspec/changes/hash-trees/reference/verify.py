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
from html.parser import HTMLParser
from pathlib import Path
import re

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('hash', type=Path)
parser.add_argument('--reports', type=Path, nargs='+')
parser.add_argument('--rendered', type=Path, help='Generated hash guide index.html')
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


class GuideIndex(HTMLParser):
    """Collect only real attributes, ignoring source examples and comments."""

    def __init__(self):
        super().__init__()
        self.ids = set()
        self.links = []

    def handle_starttag(self, tag, attrs):
        for name, value in attrs:
            if name == 'id' and value:
                require(value not in self.ids, f'duplicate rendered anchor {value}')
                self.ids.add(value)
            if name == 'href' and value and value.startswith('#') and len(value) > 1:
                self.links.append(value[1:])


def anchor_name(qualified):
    parts = qualified.split('::')
    if len(parts) == 2 and parts[0] == parts[1]:
        parts[1] = '2constructor'
    operators = {'operator=': 'operator_assign', 'operator==': 'operator_eq',
                 'operator<=>': 'operator_3way'}
    parts[-1] = operators.get(parts[-1], parts[-1])
    return '-'.join(parts)


def check_rendered(path):
    index = GuideIndex()
    index.feed(path.read_text(encoding='utf-8'))
    index.close()
    unresolved = set(index.links) - index.ids
    require(not unresolved, f'unresolved local link {sorted(unresolved)}')
    sections = set(re.findall(r'^\[#(hash-trees[\w-]*)\]$', guide, re.MULTILINE))
    require(sections and sections <= index.ids,
            f'missing rendered section {sorted(sections - index.ids)}')
    expected_counts = Counter(anchor_name(row['qualified_name']) for row in symbols)
    for key, count in expected_counts.items():
        if count > 1:
            expected_counts[key] += 1  # MrDocs also emits the overload group.
    prefix = 'webcpp-hash-trees-'
    found = Counter(re.sub(r'-0[0-9a-z]+$', '', name[len(prefix):])
                    for name in index.ids if name.startswith(prefix))
    require(expected_counts == found,
            f'rendered declaration mismatch: missing {expected_counts - found}, '
            f'extra {found - expected_counts}')
    print(len(index.ids), 'unique anchors,', len(index.links), 'local references,',
          len(sections), 'tree sections,', len(symbols), 'declarations,',
          sum(found.values()) - len(symbols), 'overload groups')


if args.rendered:
    check_rendered(args.rendered)

# The counts belong to the source revisions in this draft. A partial
# export cannot prove that every applicable group was accounted for.
inventory_sizes = {'mls-sources.csv': 20, 'msm-sources.csv': 19,
                   'profile-sources.csv': 727, 'utr-sources.csv': 5}
vector_drivers = {'trees_mls --vectors': 'test/trees_mls_vectors.py',
                  'trees_forest': 'test/trees_forest_test.cpp',
                  'mssmt': 'test/interop/mssmt.py',
                  'profiles': 'test/interop/profiles.cpp',
                  'utreexo': 'test/interop/utreexo.py'}
suites = set()
for name, size in inventory_sizes.items():
    require((here / name).is_file(), f'missing inventory {name}')
    entries = read(name)
    require(len(entries) == size, f'inventory size mismatch for {name}')
    for row in entries:
        key = row['suite_id']
        require(key and key not in suites, f'empty or duplicate suite {key}')
        suites.add(key)
        require(re.fullmatch('[0-9a-f]{64}', row['sha256']), f'invalid digest for {key}')
        counts = [row[field] for field in ('fixture_count', 'applicable_cases', 'excluded_cases')]
        require(all(re.fullmatch('[0-9]+', count) for count in counts), f'invalid count for {key}')
        total, applicable, excluded = map(int, counts)
        require(total == applicable + excluded, f'inconsistent counts for {key}')
        if applicable:
            require(row['execution_status'] == 'pass', f'unprocessed vector group {key}')
            adapter = vector_drivers.get(row['test_target'])
            require(adapter and adapter == row['local_adapter'] and (root / adapter).is_file(),
                    f'unknown vector target for {key}')
        else:
            require(row['execution_status'] == 'not_run', f'unsupported verdict for {key}')
        if excluded or not applicable:
            require(row['exclusion_reason'].strip(), f'unexplained exclusion for {key}')
exact((path.name for path in here.glob('*-sources.csv')), inventory_sizes.keys(), 'inventories')
print(len(suites), 'source rows accounted for')

drivers = {'headers': 'test/interop/headers.py', 'verify': 'verify.py',
           'verify_lane': 'verify_lane_test.py'}
for name in ('profiles', 'mssmt', 'utreexo'):
    drivers[name] = f'test/interop/{name}.cpp'
for name, kind in targets.items():
    if kind == 'run' and not name.endswith('_no_exceptions'):
        drivers[name] = f'test/{name}_test.cpp'
trace = read('traceability.csv')
exact((row['scenario_id'] for row in trace), expected, 'traceability')
for row in trace:
    key = row['scenario_id']
    require(row['requirement_id'] == key, f'requirement mismatch for {key}')
    require(drivers.get(row['test_target']) == row['test_file'], f'unknown test target for {key}')
    require(row['expected_result'] == dict(scenarios)[key], f'stale scenario {key}')
    local = row['test_file'] in ('verify.py', 'verify_lane_test.py')
    path = (here if local else root) / row['test_file']
    if local:
        require((here / row['fixture']).is_file(), f'missing test {key} fixture')
    require(row['test_name'].strip() and path.is_file() and row['test_name'] in path.read_text(),
            f'missing test {key}')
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
