# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""COV-006. Match unobserved outcomes and assembly listings to the measured inputs."""

from collections import Counter
from pathlib import Path
import re

from coverage_codegen import OPERATIONS
import native_coverage as native
from verify import check_coverage, require, rows, sha, targets

ROOT = native.ROOT
RESULTS = ROOT / 'evidence/coverage'


def check_audit(measured, explanations):
    def position(row):
        return row['header'], row['line'], row['column']

    missed = Counter()
    require(measured, 'empty source profile')
    for row in measured:
        for side in native.unseen((int(row['true_count']), int(row['false_count']))):
            missed[(*position(row), side)] += 1
    audited = Counter((*position(row), row['missing']) for row in explanations)
    require(audited == missed and all(n == 1 for n in audited.values()),
            f'inconsistent decisions {missed - audited} {audited - missed}')
    for row in explanations:
        require(all(row[k].strip() for k in ('reason', 'assessment', 'next_check')), row)


def check_entries(records):
    expected = {(tool, op) for tool in ('gcc', 'clang') for op in OPERATIONS}
    native.verify_names(expected, [(r['tool'], r['operation']) for r in records])
    for row in records:
        for stage in ('before', 'after'):
            require(int(row[stage + '_text_bytes']) > 0, row)
            require(re.fullmatch('[a-f0-9]{64}', row[stage + '_listing_sha256']), row)
        same = row['before_listing_sha256'] == row['after_listing_sha256']
        require(row['same_listing'] == str(int(same)), row)


def check_transition(prior, current, bridge):
    """Account for both closed and surviving source gaps using their old identities."""
    def position(row, where):
        return row["header"], where, row["missing"]

    def coordinate(row):
        return position(row, row["line"] + ":" + row["column"])

    old_points = [coordinate(r) for r in prior]
    new_points = [coordinate(r) for r in current]
    native.verify_names(set(old_points), [position(r, r["before"]) for r in bridge])
    native.verify_names(set(new_points), [position(r, r["after"]) for r in bridge if r["after"]])
    for i, row in enumerate(bridge, 1):
        require(row["id"] == f"C{i:02}" and row["explanation"].strip(), row)
        require(position(row, row["before"]) == old_points[i - 1], row)


def check_revisions(before, after):
    """Keep the raw populations distinct. Only the unit ledger gains programs."""
    added = {'structural_state', 'individual_traits', 'individual_algorithms'}
    for tool, prefix in [('gcc', 'g++'), ('clang', 'clang++')]:
        def programs(path):
            return [line.split()[1] for line in (path / (tool + '.log')).read_text().splitlines()
                    if line.startswith(prefix + ' ') and line.endswith(' pass')]
        prior = programs(before)
        current = programs(after)
        require(len(prior) == len(set(prior)) and not added.intersection(prior), tool)
        native.verify_names(set(prior) | added, current)
    check_audit(rows(before / 'clang-all.csv'), rows(before / 'decisions.csv'))
    check_transition(rows(before / 'decisions.csv'), rows(after / 'decisions.csv'),
                     rows(after / 'transition.csv'))
    prior_lines = (before / 'gcc-missing.txt').read_text().splitlines()
    require(len(prior_lines) == 8 and len(rows(before / 'decisions.csv')) == 31,
            'changed review population')
    require((before / 'tries-build.sha256').read_bytes() == (after / 'before.sha256').read_bytes(),
            'assembly baseline drift')
    require((after / 'b2-inputs.sha256').read_bytes() ==
            (ROOT / 'evidence/tries-build.sha256').read_bytes(), 'B2 input drift')
    for record in (after / 'b2-inputs.sha256').read_text().splitlines():
        digest, path = record.split('  ', 1)
        require(sha(ROOT / 'source' / path) == digest, path)
    for row in rows(after / 'assembly.csv'):
        for stage in ('before', 'after'):
            for field in ('entry_bytes', 'instructions', 'text_bytes'):
                require(int(row[stage + '_' + field]) > 0, row)
    spec = (ROOT.parent / 'specs/intrusive/spec.md').read_text()
    native.verify_names({f'REV-{number:03}' for number in range(1, 13)},
                        re.findall(r'^#### Scenario: (REV-\d{3}) ', spec, re.M))


def check():
    check_revisions(ROOT / 'evidence/review12/before', RESULTS)
    programs = native.inputs() | native.examples()
    require(native.manifest(programs) == (RESULTS / 'inputs.sha256').read_text(),
            'coverage inputs changed')
    for tool, prefix in [('gcc', 'g++'), ('clang', 'clang++')]:
        log = (RESULTS / (tool + '.log')).read_text().splitlines()
        native.verify_names(set(programs), [line.split()[1] for line in log
                                           if line.startswith(prefix + ' ') and line.endswith(' pass')])
    measured = rows(RESULTS / 'clang-all.csv')
    audit = rows(RESULTS / 'decisions.csv')
    check_audit(measured, audit)
    for row in audit:
        source = (native.HEADERS / row['header']).read_text().splitlines()
        require(row['source'] == source[int(row['line']) - 1].strip(), row)
    check_entries(rows(RESULTS / 'assembly.csv'))
    for record in (RESULTS / 'assembly-inputs.sha256').read_text().splitlines():
        digest, path = record.split('  ', 1)
        require(sha(ROOT / path) == digest, path)
    for subset in ('units', 'extended', 'supplemented', 'all'):
        check_coverage(rows(RESULTS / f'gcc-{subset}.csv'), native.HEADERS)
    check_coverage(rows(RESULTS / 'gcc-examples.csv'), ROOT / 'source/example')
    original = (ROOT / 'evidence/gcov-unobserved.txt').read_text().splitlines()
    decisions = [(row['header'], row['line'] + ':' + row['column'], side)
                 for row in rows(ROOT / 'evidence/trie-outcomes.csv')
                 for side in native.unseen((int(row['true_count']), int(row['false_count'])))]
    review = (ROOT / 'coverage-review.md').read_text()
    require(len(original) == 25 and len(decisions) == 15, 'changed baseline')
    for n, text in enumerate(original, 1):
        header, line, _ = text.split(maxsplit=2)
        require(review.count(f'| G{n:02} | {Path(header).name} {line} |') == 1, text)
    for n, (header, pos, side) in enumerate(decisions, 1):
        require(review.count(f'| C{n:02} | {header} {pos} {side} |') == 1, pos)
    missing = (RESULTS / 'gcc-missing.txt').read_text().splitlines()
    gcc = rows(RESULTS / 'gcc-all.csv')
    counts = Counter()
    for entry in missing:
        filename, line, code = entry.split(maxsplit=2)
        counts[filename] += 1
        text = (native.HEADERS / filename).read_text().splitlines()
        require(text[int(line) - 1].strip() == code, entry)
    require(len(missing) == len(set(missing)), 'duplicate missing line')
    for row in gcc:
        gap = len(missing) if row['header'] == 'total' else counts[row['header']]
        require(int(row['lines']) - int(row['hit']) == gap, row)
    wasm = (RESULTS / 'wasm32.log').read_text()
    for profile, total in [(1, 3), (2, 3), (3, 3), (4, 1), (5, 3)]:
        require(wasm.count('SUC-005-L' + str(profile) + ' ') == total, profile)
    require((RESULTS / 'limits64.log').read_text().count('guards=intact') == 5, 'limits64')
    checks, _ = targets()
    listed = rows(RESULTS / 'b2.csv')
    expected = {(lane, key, kind) for lane in ('native', 'wasip2', 'wasip3', 'emscripten')
                for key, kind in checks.items()}
    native.verify_names(expected, [(r['lane'], r['target'], r['kind']) for r in listed])
    require(all(row['verdict'] == 'pass' for row in listed), 'B2 failure')
    print('GCC lines', gcc[-1]['hit'], '/', gcc[-1]['lines'])
    print('LLVM source outcomes', 2 * len(measured) - len(audit), '/', 2 * len(measured))
    print('Residual review', dict(Counter(row['assessment'] for row in audit)))
    print('B2', dict(Counter(row['lane'] for row in listed)))
    print('Profiles per compiler', len(programs), 'assembly pairs', len(OPERATIONS) * 2)


if __name__ == '__main__':
    check()
