#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""The official suite as Bowtie's cases, and Bowtie's report of them (run.sh).

    suite.py cases <suite> <draft>
        writes a draft's tests, from a checkout of the suite, as the cases `bowtie run` reads, one
        a line. Bowtie's own `suite` command reads only the suite's later layout, and names no
        file; so each case is described here as "<file>: <description>".
    suite.py compare <cases> <report> <known failures>
        exits with 1 unless the tests that fail in the report are those of the draft's list,
        test/known_failures/<draft>.json.
    suite.py annotations <report>
        exits with 1 unless every assertion of a report of `bowtie annotation-suite` holds.

Bowtie's exit status says that it ran, not that the answers are right: the last two judge them.
Bowtie gives an implementation no option, so the files whose tests ask formats or content to
assert are left out of both.
"""

import collections
import json
import pathlib
import sys
import urllib.parse

REMOTES = 'http://localhost:1234/'


def needs_an_option(file: str) -> bool:
    """Whether the suite's runner compiles a file's schemas with an option (test/suite)."""
    return file.startswith('optional/format/') or file in {
        'optional/format-assertion.json', 'optional/content.json'}


def cases_of(suite: pathlib.Path, draft: str) -> list[dict]:
    """The cases of a draft, in the order of their files' names."""
    remotes = {REMOTES + path.relative_to(suite / 'remotes').as_posix():
               json.loads(path.read_text(encoding='utf-8'))
               for path in sorted((suite / 'remotes').rglob('*.json'))}
    directory = suite / 'tests' / draft
    cases = []
    for path in sorted(directory.rglob('*.json')):
        file = path.relative_to(directory).as_posix()
        if needs_an_option(file):
            continue
        for case in json.loads(path.read_text(encoding='utf-8')):
            made = {'description': f'{file}: {case["description"]}', 'schema': case['schema'],
                    'tests': [{'description': test['description'], 'instance': test['data'],
                               'valid': test['valid']} for test in case['tests']]}
            if REMOTES in json.dumps(case['schema']):
                made['registry'] = remotes
            cases.append(made)
    if not cases:
        sys.exit(f'suite.py: {directory} has no case')
    return cases


def cut_short(report: list[dict]) -> list[str]:
    """The problem of a report without the footer that ends each whole one, or nothing."""
    whole = bool(report) and 'did_fail_fast' in report[-1]
    return [] if whole else ['the report has no footer']


def compare(cases: list[dict], report: list[dict], known: list[dict]) -> list[str]:
    """What is wrong with a report of `cases`, a line each: nothing when the list says it all.

    A report holds each case and its results in two records, joined by their `seq`, and ends with
    a footer. A test fails when its answer is not the one expected, or is none.
    """
    problems = cut_short(report)
    described = {json.dumps(record['seq']): record['case']['description']
                 for record in report if 'case' in record}
    answers = collections.defaultdict(list)
    for record in report:
        if 'expected' in record:
            answers[described[json.dumps(record['seq'])]].append(record.get('results', []))
    failed = set()
    for case in cases:
        if not answers[case['description']]:
            problems.append(f'not in the report: {case["description"]}')
            continue
        results = answers[case['description']].pop(0)
        for i, test in enumerate(case['tests']):
            if i >= len(results) or results[i].get('valid') is not test['valid']:
                failed.add(f'{case["description"]}: {test["description"]}')
    listed = {f'{entry["file"]}: {entry["case"]}: {entry["test"]}'
              for entry in known if not needs_an_option(entry['file'])}
    problems += [f'unexpected failure: {name}' for name in sorted(failed - listed)]
    problems += [f'listed, but passes: {name}' for name in sorted(listed - failed)]
    return problems


def annotation_problems(report: list[dict]) -> list[str]:
    """What is wrong with a report of the annotation suite, a line each.

    An assertion names the annotations a keyword gives a value, by the keyword's location, and
    holds when the answer has those and no other.
    """
    def by_location(annotations: dict) -> str:
        return json.dumps({urllib.parse.unquote(where): value
                           for where, value in annotations.items()}, sort_keys=True)

    problems = cut_short(report)
    cases = {json.dumps(record['seq']): record['case'] for record in report if 'case' in record}
    asserted = 0
    for record in report:
        if 'expected' not in record:
            continue
        case = cases[json.dumps(record['seq'])]
        results = record.get('results') or [{} for _ in case['tests']]
        for test, result, assertions in zip(case['tests'], results, record['expected'],
                                            strict=True):
            for assertion in assertions or []:
                asserted += 1
                place, keyword = assertion['instanceLocation'], assertion['keyword']
                given = {each['keywordLocation']: each['annotation']
                         for each in result.get('annotations', [])
                         if (each['instanceLocation'], each['keyword']) == (place, keyword)}
                if 'annotations' not in result or \
                        by_location(given) != by_location(assertion['expected']):
                    problems.append(f'wrong annotations: {case["description"]}: '
                                    f'{test["description"]}: {keyword} at "{place}"')
    return problems if asserted else [*problems, 'the report asserts nothing']


def lines_of(path: str) -> list[dict]:
    """The records of a file with one JSON value a line."""
    with open(path, encoding='utf-8') as file:
        return [json.loads(line) for line in file]


def main(arguments: list[str]) -> int:
    """Runs the command that the arguments name."""
    if arguments[:1] == ['cases'] and len(arguments) == 3:
        for case in cases_of(pathlib.Path(arguments[1]), arguments[2]):
            print(json.dumps(case))
        return 0
    if arguments[:1] == ['compare'] and len(arguments) == 4:
        cases = lines_of(arguments[1])
        known = json.loads(pathlib.Path(arguments[3]).read_text(encoding='utf-8'))
        problems = compare(cases, lines_of(arguments[2]), known)
        for problem in problems:
            print(problem)
        tests = sum(len(case['tests']) for case in cases)
        print(f'{len(cases)} cases, {tests} tests, {len(problems)} problems')
        return 1 if problems else 0
    if arguments[:1] == ['annotations'] and len(arguments) == 2:
        problems = annotation_problems(lines_of(arguments[1]))
        for problem in problems:
            print(problem)
        print(f'{len(problems)} problems')
        return 1 if problems else 0
    sys.exit(__doc__)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
