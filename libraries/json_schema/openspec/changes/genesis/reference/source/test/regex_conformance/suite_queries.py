#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""The regex-dependent tests of the JSON-Schema-Test-Suite, as queries a regex backend answers.

Writes suite_queries.json, which regex_suite_test.cpp reads: the spike's method
(reference/research/JSON_SCHEMA_ENGINE_SPIKE.md, section 1). A small evaluator walks each test of
the drafts json_schema reads (draft4, draft6, draft7, draft2019-09, draft2020-12, v1) and never
short-circuits, so the queries a test makes never depend on their answers; a test is
regex-dependent when it makes one. A query is a search, `pattern` or `patternProperties`, whether
the pattern matches somewhere in the text, or a compile, `format: "regex"`, whether the text is a
pattern (asserted only where the suite asserts formats: optional/format/ in every draft, and v1's
format/). The structural keywords are evaluated here once for every backend, so the regex part is
the only thing judged: for each test the file lists its queries and every combination of their
answers under which the evaluator gives the suite's verdict, so the test needs neither V8 nor
Python. A group that uses a keyword the evaluator does not implement is skipped, its tests listed.

Usage: suite_queries.py <JSON-Schema-Test-Suite/tests> <suite_queries.json>
"""

from __future__ import annotations

import json
import math
import os
import sys
import urllib.parse
from collections.abc import Callable
from typing import Any

DRAFTS = ('draft4', 'draft6', 'draft7', 'draft2019-09', 'draft2020-12', 'v1')

# The keywords the evaluator implements; any other makes its group skipped. The annotations
# $schema, $id, title and description are read as nothing.
KNOWN = frozenset({
    '$schema', '$id', 'title', 'description', '$defs', 'definitions', '$ref', 'type', 'pattern',
    'format', 'properties', 'patternProperties', 'additionalProperties', 'propertyNames',
    'unevaluatedProperties', 'required', 'maximum', 'minItems', 'maxItems', 'allOf', 'anyOf',
    'oneOf', 'not', 'if', 'then', 'else'})

# The most queries one test may make: its answers are enumerated.
MOST_QUERIES = 16

Query = tuple[str, ...]


class Unsupported(Exception):
    """A keyword the evaluator does not implement."""


class Evaluator:
    """Validity over the keywords of KNOWN, every query asked of `answer`."""

    def __init__(self, draft: str, root: Any, formats: bool,
                 answer: Callable[[Query], bool]) -> None:
        self.draft = draft
        self.root = root
        self.formats = formats
        self.answer = answer

    def valid(self, schema: Any, instance: Any) -> tuple[bool, set[str]]:
        """Whether `instance` is valid, and the property names the schema evaluated."""
        if schema is True:
            return True, set()
        if schema is False:
            return False, set()
        if not isinstance(schema, dict):
            raise Unsupported('a schema that is not an object')
        for key in schema:
            if key not in KNOWN:
                raise Unsupported(key)
        if '$ref' in schema and self.draft in ('draft4', 'draft6', 'draft7'):
            return self.valid(self.resolve(schema['$ref']), instance)
        ok = True
        evaluated: set[str] = set()
        for result, names in self.keywords(schema, instance):
            ok = ok and result
            evaluated |= names
        if 'unevaluatedProperties' in schema and isinstance(instance, dict):
            # Every value is evaluated, so that the queries never depend on the answers; only
            # the properties still unevaluated count.
            for name, value in instance.items():
                result, _ = self.valid(schema['unevaluatedProperties'], value)
                if name not in evaluated:
                    ok = ok and result
            if ok:
                evaluated |= set(instance)
        return ok, evaluated if ok else set()

    def keywords(self, schema: dict[str, Any], instance: Any) -> list[tuple[bool, set[str]]]:
        """The verdict and the evaluated names of each keyword but unevaluatedProperties."""
        out: list[tuple[bool, set[str]]] = []
        if '$ref' in schema:
            out.append(self.valid(self.resolve(schema['$ref']), instance))
        if 'type' in schema:
            types = schema['type'] if isinstance(schema['type'], list) else [schema['type']]
            out.append((any(self.has_type(instance, t) for t in types), set()))
        if isinstance(instance, str):
            if 'pattern' in schema:
                out.append((self.answer(('search', schema['pattern'], instance)), set()))
            if 'format' in schema and schema['format'] == 'regex' and self.formats:
                out.append((self.answer(('compiles', instance)), set()))
        if isinstance(instance, dict):
            out.extend(self.object_keywords(schema, instance))
        if isinstance(instance, list):
            if 'minItems' in schema:
                out.append((len(instance) >= schema['minItems'], set()))
            if 'maxItems' in schema:
                out.append((len(instance) <= schema['maxItems'], set()))
        if 'maximum' in schema and is_number(instance):
            out.append((instance <= schema['maximum'], set()))
        out.extend(self.applicators(schema, instance))
        return out

    def object_keywords(self, schema: dict[str, Any],
                        instance: dict[str, Any]) -> list[tuple[bool, set[str]]]:
        out: list[tuple[bool, set[str]]] = []
        properties: dict[str, Any] = schema.get('properties', {})
        patterns: dict[str, Any] = schema.get('patternProperties', {})
        matched: set[str] = set()
        for name, value in instance.items():
            if name in properties:
                result, _ = self.valid(properties[name], value)
                out.append((result, {name}))
            for pattern, subschema in patterns.items():
                hit = self.answer(('search', pattern, name))
                result, _ = self.valid(subschema, value)
                if hit:
                    matched.add(name)
                    out.append((result, {name}))
        if 'additionalProperties' in schema:
            for name, value in instance.items():
                # Every value is evaluated; only the additional ones count.
                result, _ = self.valid(schema['additionalProperties'], value)
                if name not in properties and name not in matched:
                    out.append((result, {name}))
        if 'propertyNames' in schema:
            for name in instance:
                result, _ = self.valid(schema['propertyNames'], name)
                out.append((result, set()))
        if 'required' in schema:
            out.append((all(name in instance for name in schema['required']), set()))
        return out

    def applicators(self, schema: dict[str, Any],
                    instance: Any) -> list[tuple[bool, set[str]]]:
        out: list[tuple[bool, set[str]]] = []
        if 'allOf' in schema:
            results = [self.valid(s, instance) for s in schema['allOf']]
            out.append((all(r for r, _ in results), union(n for _, n in results)))
        if 'anyOf' in schema:
            results = [self.valid(s, instance) for s in schema['anyOf']]
            out.append((any(r for r, _ in results), union(n for r, n in results if r)))
        if 'oneOf' in schema:
            results = [self.valid(s, instance) for s in schema['oneOf']]
            passed = [n for r, n in results if r]
            out.append((len(passed) == 1, union(passed)))
        if 'not' in schema:
            result, _ = self.valid(schema['not'], instance)
            out.append((not result, set()))
        if 'if' in schema:
            condition, names = self.valid(schema['if'], instance)
            then = self.valid(schema['then'], instance) if 'then' in schema else (True, set())
            otherwise = self.valid(schema['else'], instance) if 'else' in schema else (True, set())
            branch = then if condition else otherwise
            out.append((branch[0], (names if condition else set()) | branch[1]))
        return out

    def resolve(self, reference: str) -> Any:
        if not reference.startswith('#'):
            raise Unsupported('$ref ' + reference)
        node = self.root
        try:
            for token in urllib.parse.unquote(reference[1:]).split('/')[1:]:
                token = token.replace('~1', '/').replace('~0', '~')
                node = node[int(token)] if isinstance(node, list) else node[token]
        except (KeyError, IndexError, TypeError, ValueError) as why:
            raise Unsupported('$ref ' + reference) from why
        return node

    def has_type(self, instance: Any, name: str) -> bool:
        if name == 'integer':
            if isinstance(instance, bool) or not is_number(instance):
                return False
            if isinstance(instance, int):
                return True
            return self.draft != 'draft4' and math.isfinite(instance) and instance == int(instance)
        checks: dict[str, Callable[[Any], bool]] = {
            'string': lambda v: isinstance(v, str),
            'object': lambda v: isinstance(v, dict),
            'array': lambda v: isinstance(v, list),
            'boolean': lambda v: isinstance(v, bool),
            'null': lambda v: v is None,
            'number': is_number,
        }
        if name not in checks:
            raise Unsupported('type ' + name)
        return checks[name](instance)


def is_number(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def union(sets: Any) -> set[str]:
    out: set[str] = set()
    for s in sets:
        out |= s
    return out


def names_a_regex(schema: Any) -> bool:
    """Whether a schema names pattern, patternProperties or a format: the groups worth reading."""
    text = json.dumps(schema)
    return any(k in text for k in ('"pattern"', '"patternProperties"', '"format"'))


def asserts_formats(draft: str, relative: str) -> bool:
    """Whether the suite asserts formats in the file: optional/format/, and v1's format/."""
    return relative.startswith('optional/format/') or (draft == 'v1'
                                                       and relative.startswith('format/'))


def required(draft: str, relative: str) -> bool:
    """Required: outside optional/, v1's format/ among them."""
    return not relative.startswith('optional/') or (draft == 'v1'
                                                    and relative.startswith('format/'))


def files_of(directory: str) -> list[str]:
    out: list[str] = []
    for path, _, names in os.walk(directory):
        for name in names:
            if name.endswith('.json'):
                relative = os.path.relpath(os.path.join(path, name), directory)
                out.append(relative.replace(os.sep, '/'))
    return sorted(out)


def main() -> int:
    if len(sys.argv) != 3:
        print('usage: suite_queries.py <JSON-Schema-Test-Suite/tests> <suite_queries.json>',
              file=sys.stderr)
        return 2
    suite, output = sys.argv[1], sys.argv[2]
    queries: dict[Query, int] = {}
    tests: list[dict[str, Any]] = []
    skipped: list[dict[str, Any]] = []
    for draft in DRAFTS:
        for relative in files_of(os.path.join(suite, draft)):
            with open(os.path.join(suite, draft, relative), encoding='utf-8') as opened:
                groups = json.load(opened)
            for group in groups:
                if not names_a_regex(group['schema']):
                    continue
                for test in group['tests']:
                    where = {'draft': draft, 'file': relative, 'group': group['description'],
                             'test': test['description']}
                    asked: list[Query] = []

                    def record(q: Query, asked: list[Query] = asked) -> bool:
                        if q not in asked:
                            asked.append(q)
                        return False

                    formats = asserts_formats(draft, relative)
                    try:
                        Evaluator(draft, group['schema'], formats, record).valid(
                            group['schema'], test['data'])
                    except Unsupported as why:
                        skipped.append(where | {'why': str(why)})
                        continue
                    except RecursionError:
                        skipped.append(where | {'why': 'a $ref that never descends'})
                        continue
                    if not asked:
                        continue
                    if len(asked) > MOST_QUERIES:
                        raise SystemExit(f'{where}: {len(asked)} queries, over {MOST_QUERIES}')
                    accepted: list[int] = []
                    for mask in range(1 << len(asked)):
                        def oracle(q: Query, asked: list[Query] = asked, mask: int = mask) -> bool:
                            return bool(mask >> asked.index(q) & 1)

                        result, _ = Evaluator(draft, group['schema'], formats, oracle).valid(
                            group['schema'], test['data'])
                        if result == test['valid']:
                            accepted.append(mask)
                    if not accepted:
                        raise SystemExit(f'{where}: no answers give the suite\'s verdict')
                    indices = [queries.setdefault(q, len(queries)) for q in asked]
                    tests.append(where | {'required': required(draft, relative),
                                          'queries': indices, 'accepted': accepted})
    with open(output, 'w', encoding='utf-8', newline='\n') as out:
        out.write('{\n    "drafts": ' + json.dumps(list(DRAFTS)) + ',\n    "queries": [\n')
        ordered = sorted(queries.items(), key=lambda item: item[1])
        out.write(',\n'.join('        ' + json.dumps(list(q), ensure_ascii=False)
                             for q, _ in ordered))
        out.write('\n    ],\n    "tests": [\n')
        out.write(',\n'.join('        ' + json.dumps(t, ensure_ascii=False) for t in tests))
        out.write('\n    ],\n    "skipped": [\n')
        out.write(',\n'.join('        ' + json.dumps(s, ensure_ascii=False) for s in skipped))
        out.write('\n    ]\n}\n')
    print(f'{len(tests)} regex-dependent tests, {len(queries)} distinct queries, '
          f'{len(skipped)} skipped')
    return 0


if __name__ == '__main__':
    sys.exit(main())
