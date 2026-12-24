#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Counts the tests of the official suite that json_schema's page says it passes.

tools/doc/counts.py runs this script with json_schema's directory as its one argument, and gives
the page each `name=<number>` line it prints as an attribute, beside the counts of every library.
For each dialect and each group of its tests, `required`, `optional` and `format`:

* `n-<group>-<dialect>`, the tests of the superproject's pinned JSON-Schema-Test-Suite;
* `n-<group>-<dialect>-passed`, those that test/known_failures/<dialect>.json does not list.

And `n-openapi3-0` with `n-openapi3-0-passed`, for the cases that suite-openapi3-0 runs: draft 4's
required ones whose schemas are Schema Objects, chosen by the rule of test/suite/runner.hpp, and
those of test/openapi. No test runs here: every lane runs them all, and fails unless the tests that
fail are the listed ones, so what passes is what is not listed.

A count that finds nothing fails, rather than put a zero on the page. A fault is written on the
standard error, and the standard output holds only counts.

Usage: counts.py <library-directory>. Exit 0 printing the counts, 1 naming a fault, 2 on a usage
error.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Any

DIALECTS = ('draft2020-12', 'draft2019-09', 'draft7', 'draft6', 'draft4')
GROUPS = ('required', 'optional', 'format')

# The members of a draft 4 schema that OpenAPI 3.0's Schema Object has too, whatever their value.
SCHEMA_OBJECT = frozenset({
    'title', 'multipleOf', 'maximum', 'exclusiveMaximum', 'minimum', 'exclusiveMinimum',
    'maxLength', 'minLength', 'pattern', 'maxItems', 'minItems', 'uniqueItems', 'maxProperties',
    'minProperties', 'required', 'enum', 'allOf', 'oneOf', 'anyOf', 'not', 'properties',
    'additionalProperties', 'description', 'format', 'default'})


class Fault(Exception):
    """A count that cannot be made, said to the user."""


def read(path: Path) -> list[dict[str, Any]]:
    """The cases of a file of the suite, or the entries of a list of known failures."""
    return json.loads(path.read_text(encoding='utf-8'))


def group_of(file: str) -> str:
    """The group of a test, by its file's path under tests/<dialect>/."""
    if file.startswith('optional/format/'):
        return 'format'
    return 'optional' if file.startswith('optional/') else 'required'


def is_member(name: str, value: Any) -> bool:
    """Whether a member of a draft 4 schema is the Schema Object's and means the same there."""
    if name == 'type':
        return isinstance(value, str) and value != 'null'
    if name == 'items':
        return isinstance(value, dict)
    if name == '$ref':
        return isinstance(value, str) and value.startswith('#')
    return name in SCHEMA_OBJECT


def subschemas(name: str, value: Any) -> list[Any]:
    """The schemas that a member of a schema holds."""
    if name == 'properties':
        return list(value.values())
    if name in ('allOf', 'anyOf', 'oneOf'):
        return list(value)
    if name in ('items', 'not') or (name == 'additionalProperties' and isinstance(value, dict)):
        return [value]
    return []


def is_schema_object(schema: Any) -> bool:
    """Whether a draft 4 schema is a Schema Object of OpenAPI 3.0 too, meaning the same."""
    work = [schema]
    while work:
        each = work.pop()
        if not isinstance(each, dict) or not all(map(is_member, each, each.values())):
            return False
        for name, value in each.items():
            work += subschemas(name, value)
    return True


def counted(name: str, total: int, listed: int) -> dict[str, int]:
    """A group's two counts, neither of them zero."""
    if total - listed <= 0:
        raise Fault(f'counts.py: {name} has {total} tests and lists {listed} as failing')
    return {f'n-{name}': total, f'n-{name}-passed': total - listed}


def count(library: Path) -> dict[str, int]:
    """Every count."""
    suite = library.parents[1] / 'third_party/libs/JSON-Schema-Test-Suite/tests'
    known = library / 'test/known_failures'
    counts: dict[str, int] = {}
    for dialect in DIALECTS:
        totals: dict[str, int] = dict.fromkeys(GROUPS, 0)
        for path in sorted((suite / dialect).rglob('*.json')):
            group = group_of(path.relative_to(suite / dialect).as_posix())
            totals[group] += sum(len(case['tests']) for case in read(path))
        listed = [group_of(entry['file']) for entry in read(known / f'{dialect}.json')]
        for group in GROUPS:
            counts |= counted(f'{group}-{dialect}', totals[group], listed.count(group))
    borrowed = sum(len(case['tests']) for path in (suite / 'draft4').glob('*.json')
                   for case in read(path) if is_schema_object(case['schema']))
    # A case that says where its schema is refused is one test.
    own = sum(len(case.get('tests', [None])) for path in (library / 'test/openapi').glob('*.json')
              for case in read(path))
    return counts | counted('openapi3-0', borrowed + own, len(read(known / 'openapi3-0.json')))


def main(argv: list[str]) -> int:
    if len(argv) != 1 or not Path(argv[0]).is_dir():
        print('usage: counts.py <library-directory>', file=sys.stderr)
        return 2
    try:
        counts = count(Path(argv[0]).resolve())
    except (Fault, OSError) as fault:
        print(fault, file=sys.stderr)
        return 1
    for name, value in counts.items():
        print(f'{name}={value}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
