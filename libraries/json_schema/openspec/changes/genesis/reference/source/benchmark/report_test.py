#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""Tests report.py on results of three schemas: python3 report_test.py."""

import copy
import importlib.machinery
import pathlib
import re
import types
import typing
import unittest
import xml.etree.ElementTree

# By its path: tools/report is the superproject's, and Pyright would take that for it.
report: typing.Any = types.ModuleType('report')
importlib.machinery.SourceFileLoader(
    'report', str(pathlib.Path(__file__).resolve().parent / 'report.py')).exec_module(report)


def taken(blaze: 'int | None', ajv: 'int | None', linux: 'int | None', native: 'int | None',
          wasip2: 'int | None') -> dict:
    """One schema's times: each figure of a program is the nanoseconds given for it."""
    given = {'blaze': blaze, 'ajv': ajv, 'json_schema-linux': linux,
             'json_schema-native': native, 'json_schema-wasip2': wasip2}
    return {'documents': 1200, 'times': {
        name: None if time is None else dict.fromkeys(('cold', 'warm', 'compile', 'parse'), time)
        for name, time in given.items()}}


RESULTS: 'dict[str, typing.Any]' = {
    'date': '2026-12-24', 'runs': 5,
    'machine': {'cpu': 'A CPU', 'cores': 8, 'memory_gib': 16, 'os': 'An OS 1',
                'containers': {'engine': 'podman version 6.2.1', 'cores': 4, 'memory_gib': 6}},
    'versions': {
        'benchmark': 'b' * 40, 'blaze': 'a' * 40, 'ajv': '8.17.1', 'node': 'v26.13.1',
        'json_schema': 'c' * 40, 'json_schema-linux': 'GNU C++ version 16.2.0, Boost 1.92.0',
        'json_schema-native': 'Clang version 21.0.0 (clang-2100), Boost 1.92.0',
        'json_schema-wasip2': 'Clang version 23.1.0-wasi-sdk (https://x 89), Boost 1.92.0',
        'wasmtime': 'wasmtime 52.0.1 (f2806c6e8 2026-12-22)'},
    'micro': {'json_schema-native': {'compile': 500000, 'warm': 20000},
              'json_schema-wasip2': {'compile': 1000000, 'warm': 30000}},
    'results': {
        'one': taken(1000, 10000, 4000, 2000, 6000),
        'two': taken(4000, 4000, 1000, 2000, 2000),
        'gone': taken(None, None, 1500, 1500, 1500)}}


class PageTest(unittest.TestCase):
    def test_the_page_opens_with_the_notice_and_says_that_it_is_generated(self) -> None:
        page = report.page(RESULTS)
        self.assertTrue(page.startswith('// Copyright (c) 2026 WebCpp.org\n'))
        self.assertIn('never edited by hand', page)
        self.assertTrue(page.endswith('\n'))

    def test_every_version_and_the_machine_are_named(self) -> None:
        page = ' '.join(report.page(RESULTS).split())
        for words in ['24 December 2026', '(A CPU, 8 cores, 16 GiB, An OS 1)',
                      '(podman 6.2.1, 4 cores, 6 GiB)', '`' + 'b' * 8, '`' + 'a' * 8, '8.17.1',
                      'Node.js 26.13.1', '`' + 'c' * 8, 'GCC 16.2.0', 'Clang 21.0.0',
                      'Clang 23.1.0', 'Boost 1.92.0', 'wasmtime 52.0.1', 'median of 5 runs']:
            self.assertIn(words, page)

    def test_the_schemas_that_an_implementation_refuses_are_named(self) -> None:
        page = ' '.join(report.page(RESULTS).split())
        self.assertIn('Blaze has no time for `gone`', page)
        self.assertIn('ajv has no time for `gone`', page)
        self.assertNotIn('json_schema has no time', page)

    def test_what_any_program_of_an_implementation_refuses_is_named(self) -> None:
        refusing = {'b': taken(1, 1, None, 1, 1), 'a': taken(1, 1, 1, 1, None)}
        said = ' '.join(report.refusals(refusing).split())
        self.assertIn('json_schema has no time for `a` and `b`', said)

    def test_only_a_commit_is_cut_short(self) -> None:
        elsewhere = RESULTS | {'versions': RESULTS['versions'] | {'json_schema': 'fork@01234567'}}
        self.assertIn('at `fork@01234567`', ' '.join(report.page(elsewhere).split()))


class MeansTest(unittest.TestCase):
    def test_a_mean_is_geometric_over_the_schemas_that_all_have(self) -> None:
        means = report.means(RESULTS['results'], 'warm')
        # Over one and two, against Blaze's: ajv 10 and 1, linux 4 and 1/4, native 2 and 1/2.
        self.assertAlmostEqual(1, means['blaze'])
        self.assertAlmostEqual(10 ** 0.5, means['ajv'])
        self.assertAlmostEqual(1, means['json_schema-linux'])
        self.assertAlmostEqual(1, means['json_schema-native'])
        self.assertAlmostEqual(3 ** 0.5, means['json_schema-wasip2'])

    def test_a_ratio_keeps_two_digits(self) -> None:
        self.assertEqual(['0.08', '0.21', '1', '1.3', '9.9', '10', '138', '1,200'], [
            report.ratio_of(ratio) for ratio in (0.0764, 0.214, 1, 1.26, 9.94, 9.96, 138.2, 1200)])


class TableTest(unittest.TestCase):
    def test_a_row_holds_each_time_in_microseconds(self) -> None:
        table = report.table(RESULTS['results'], 'warm', 'A title')
        self.assertIn('| `one` | 1,200 | 1.0 | 10.0 | 4.0 | 2.0 | 6.0', table)
        self.assertIn('| `gone` | 1,200 | - | - | 1.5 | 1.5 | 1.5', table)

    def test_a_long_time_has_no_decimals(self) -> None:
        self.assertEqual(['0.1', '99.9', '100', '12,346'],
                         [report.microseconds(time) for time in (51, 99940, 99960, 12345678)])


class ChartTest(unittest.TestCase):
    def drawn(self, results: dict) -> xml.etree.ElementTree.Element:
        return xml.etree.ElementTree.fromstring(report.chart(results))

    def titles(self, results: dict) -> 'list[str | None]':
        return [title.text for title in self.drawn(results).findall('.//{*}title')]

    def test_each_mark_says_its_schema_its_program_and_its_ratio(self) -> None:
        titles = self.titles(RESULTS['results'])
        self.assertIn('one, ajv: 10 times the fastest (10.0 µs)', titles)
        self.assertIn('two, json_schema: the fastest (1.0 µs)', titles)
        self.assertIn('two, Blaze: 4 times the fastest (4.0 µs)', titles)

    def test_only_what_ran_in_the_containers_is_drawn(self) -> None:
        titles = [title for title in self.titles(RESULTS['results']) if title and ', ' in title]
        self.assertEqual(7, len(titles))

    def test_the_axis_reaches_the_slowest(self) -> None:
        results = copy.deepcopy(RESULTS['results'])
        results['one']['times']['ajv']['warm'] = 731000
        texts = [text.text for text in self.drawn(results).findall('.//{*}text')]
        self.assertIn('1000', texts)
        self.assertNotIn('2000', texts)

    def test_every_mark_is_inside_the_picture(self) -> None:
        text = report.chart(RESULTS['results'])
        width = float(re.findall(r'viewBox="0 0 (\d+) \d+"', text)[0])
        for x in re.findall(r'translate\(([\d.]+) ', text):
            self.assertLessEqual(float(x), width - 6)


if __name__ == '__main__':
    unittest.main()
