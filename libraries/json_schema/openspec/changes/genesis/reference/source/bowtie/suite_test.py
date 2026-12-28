#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""Tests suite.py, which run.sh runs first: python3 suite_test.py."""

import contextlib
import io
import json
import pathlib
import tempfile
import unittest

import suite

CASES = [
    {'description': 'type.json: integer', 'schema': {'type': 'integer'}, 'tests': [
        {'description': 'one', 'instance': 1, 'valid': True},
        {'description': 'text', 'instance': 'a', 'valid': False}]},
    {'description': 'optional/bignum.json: big', 'schema': True, 'tests': [
        {'description': 'big', 'instance': 2, 'valid': True}]}]


def report_of(*answers: dict) -> list[dict]:
    """Bowtie's report of CASES: a header, each case and its answer apart, and a footer."""
    records: list[dict] = [{'bowtie_version': '1', 'dialect': 'd'}]
    for seq, (case, answer) in enumerate(zip(CASES, answers)):
        records.append({'seq': seq, 'case': case})
        records.append({'seq': seq, 'implementation': 'i', **answer,
                        'expected': [test['valid'] for test in case['tests']]})
    return [*records, {'did_fail_fast': False}]


FIRST = {'results': [{'valid': True}, {'valid': False}]}
SECOND = {'results': [{'valid': True}]}
BIG = {'file': 'optional/bignum.json', 'case': 'big', 'test': 'big', 'reason': 'r'}


class Compare(unittest.TestCase):
    """What the comparison says of a report."""

    def problems(self, records: list[dict], known: list[dict]) -> list[str]:
        """The problems of a report against a list of known failures."""
        return suite.compare(CASES, records, known)

    def test_a_clean_report(self) -> None:
        """Every answer as expected, and nothing listed."""
        self.assertEqual(self.problems(report_of(FIRST, SECOND), []), [])

    def test_a_wrong_answer(self) -> None:
        """Each test is judged by itself."""
        wrong = {'results': [{'valid': True}, {'valid': True}]}
        self.assertEqual(self.problems(report_of(wrong, SECOND), []),
                         ['unexpected failure: type.json: integer: text'])

    def test_no_answer_is_a_failure(self) -> None:
        """A case that errored, a test skipped, and one with no answer."""
        errored = {'errored': True, 'context': {'message': 'm'}}
        self.assertEqual(self.problems(report_of(FIRST, errored), []),
                         ['unexpected failure: optional/bignum.json: big: big'])
        self.assertEqual(self.problems(report_of(FIRST, errored), [BIG]), [])
        skipped = {'results': [{'skipped': True}, {'valid': False}]}
        self.assertEqual(self.problems(report_of(skipped, SECOND), []),
                         ['unexpected failure: type.json: integer: one'])
        self.assertEqual(self.problems(report_of({'results': [{'valid': True}]}, SECOND), []),
                         ['unexpected failure: type.json: integer: text'])

    def test_the_list_never_lies(self) -> None:
        """A listed test that passes is a problem, unless Bowtie is not asked it."""
        self.assertEqual(self.problems(report_of(FIRST, SECOND), [BIG]),
                         ['listed, but passes: optional/bignum.json: big: big'])
        asserts = {**BIG, 'file': 'optional/format/date.json'}
        self.assertEqual(self.problems(report_of(FIRST, SECOND), [asserts]), [])

    def test_a_report_cut_short(self) -> None:
        """A case that is absent, one with no result, and no footer."""
        whole = report_of(FIRST, SECOND)
        self.assertEqual(self.problems([*whole[:3], whole[-1]], []),
                         ['not in the report: optional/bignum.json: big'])
        self.assertEqual(self.problems([*whole[:4], whole[-1]], []),
                         ['not in the report: optional/bignum.json: big'])
        self.assertEqual(self.problems(whole[:-1], []), ['the report has no footer'])


class Annotations(unittest.TestCase):
    """What is said of a report of the annotation suite."""

    def problems(self, *annotations: dict, expected: dict) -> list[str]:
        """The problems of a report of one test, with one assertion, on the title of the root."""
        assertion = {'instanceLocation': '', 'keyword': 'title', 'expected': expected}
        case = {'description': 'c', 'tests': [{'description': 't', 'assertions': [assertion]}]}
        return suite.annotation_problems([
            {'dialect': 'd'}, {'seq': 1, 'case': case},
            {'seq': 1, 'results': [{'valid': True, 'annotations': list(annotations)}],
             'expected': [[assertion]]},
            {'did_fail_fast': False}])

    def test_each_assertion(self) -> None:
        """The annotations of its keyword at its place, by location, and no other."""
        title = {'keyword': 'title', 'instanceLocation': '', 'keywordLocation': '#/a%20b/title',
                 'annotation': 'x'}
        elsewhere = {**title, 'instanceLocation': '/a'}
        other = {**title, 'keyword': 'default'}
        self.assertEqual(self.problems(title, elsewhere, other, expected={'#/a b/title': 'x'}), [])
        self.assertEqual(self.problems(elsewhere, other, expected={}), [])
        wrong = ['wrong annotations: c: t: title at ""']
        self.assertEqual(self.problems(title, expected={}), wrong)
        self.assertEqual(self.problems(expected={'#/title': 'x'}), wrong)
        self.assertEqual(self.problems(title, expected={'#/a b/title': 'y'}), wrong)
        self.assertEqual(self.problems({**title, 'annotation': 1}, expected={'#/a b/title': True}),
                         wrong)

    def test_nothing_asserted(self) -> None:
        """A report with no assertion says nothing, which is a problem."""
        self.assertEqual(suite.annotation_problems([{'did_fail_fast': False}]),
                         ['the report asserts nothing'])
        self.assertEqual(suite.annotation_problems([]),
                         ['the report has no footer', 'the report asserts nothing'])

    def test_no_answer(self) -> None:
        """A case that errored fails each of its assertions."""
        assertion = {'instanceLocation': '/a', 'keyword': 'title', 'expected': {}}
        self.assertEqual(suite.annotation_problems([
            {'seq': 1, 'case': {'description': 'c', 'tests': [{'description': 't'}]}},
            {'seq': 1, 'errored': True, 'expected': [[assertion]]},
            {'did_fail_fast': False}]), ['wrong annotations: c: t: title at "/a"'])


class Cases(unittest.TestCase):
    """The cases made from a checkout of the suite."""

    def test_the_cases_of_a_draft(self) -> None:
        """Files by name, the registry where it is needed, and no file that needs an option."""
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            remote = {'type': 'integer'}
            plain = {'description': 'c', 'schema': {'const': 1.0},
                     'tests': [{'description': 't', 'data': 1, 'valid': True, 'comment': 'x'}]}
            refers = {**plain, 'schema': {'$ref': 'http://localhost:1234/sub/r.json'}}
            for name, content in {
                    'remotes/sub/r.json': remote,
                    'tests/draft7/a.json': [plain],
                    'tests/draft7/optional/b.json': [refers],
                    'tests/draft7/optional/content.json': [plain],
                    'tests/draft7/optional/format/date.json': [plain],
                    'tests/draft6/z.json': [plain]}.items():
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(json.dumps(content), encoding='utf-8')
            tests = [{'description': 't', 'instance': 1, 'valid': True}]
            self.assertEqual(suite.cases_of(root, 'draft7'), [
                {'description': 'a.json: c', 'schema': {'const': 1.0}, 'tests': tests},
                {'description': 'optional/b.json: c', 'schema': refers['schema'], 'tests': tests,
                 'registry': {'http://localhost:1234/sub/r.json': remote}}])

    def test_no_case(self) -> None:
        """A directory that is no checkout stops the run."""
        with tempfile.TemporaryDirectory() as directory, self.assertRaises(SystemExit), \
                contextlib.redirect_stderr(io.StringIO()):
            suite.cases_of(pathlib.Path(directory), 'draft7')


if __name__ == '__main__':
    unittest.main()
