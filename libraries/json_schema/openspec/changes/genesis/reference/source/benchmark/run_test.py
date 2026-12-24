#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""Tests what run.py computes, without a container, a clone or a build: python3 run_test.py."""

import pathlib
import re
import unittest

import run

HERE = pathlib.Path(__file__).resolve().parent


class WithoutFormatsTest(unittest.TestCase):
    def test_a_format_goes_wherever_it_is(self) -> None:
        schema = {'format': 'uri', 'items': [{'format': 'date', 'type': 'string'}],
                  'properties': {'a': {'format': 'email'}}}
        self.assertEqual({'items': [{'type': 'string'}], 'properties': {'a': {}}},
                         run.without_formats(schema))

    def test_a_property_called_format_stays_unless_its_schema_is_empty_or_a_boolean(self) -> None:
        schema = {'properties': {'format': {'type': 'string', 'format': 'uri'}}}
        self.assertEqual({'properties': {'format': {'type': 'string'}}},
                         run.without_formats(schema))
        self.assertEqual({'properties': {}},
                         run.without_formats({'properties': {'format': {}}}))
        self.assertEqual({'properties': {}},
                         run.without_formats({'properties': {'format': True}}))

    def test_the_members_keep_their_order(self) -> None:
        self.assertEqual(['b', 'a'], list(run.without_formats({'b': 1, 'format': 'x', 'a': 2})))


class FiguresTest(unittest.TestCase):
    def test_a_line_of_nanoseconds_is_read_by_name(self) -> None:
        self.assertEqual({'cold': 4, 'warm': 3, 'compile': 2, 'parse': 1},
                         run.figures_of('4,3,2,1\n', run.TIMED))

    def test_another_line_is_refused(self) -> None:
        for text in ['', '1,2,3', '1,2,3,4,5', '1,2,x,4', '1,2,-3,4', '1,2,3,4\n5,6,7,8']:
            with self.subTest(text=text), self.assertRaises(ValueError):
                run.figures_of(text, run.TIMED)


class TurnsTest(unittest.TestCase):
    def test_each_side_takes_its_turns_alone_and_its_first_round_is_not_counted(self) -> None:
        self.assertEqual(
            [('a', False), ('b', False), ('a', True), ('b', True), ('a', True), ('b', True),
             ('c', False), ('c', True), ('c', True)],
            list(run.turns((('a', 'b'), ('c',)), 2)))

    def test_every_program_is_on_one_side(self) -> None:
        sides = [name for side in run.SIDES for name in side]
        self.assertEqual(
            ['ajv', 'blaze', 'json_schema-linux', 'json_schema-native', 'json_schema-wasip2'],
            sorted(sides))


class MediansTest(unittest.TestCase):
    def test_each_figure_has_a_median_of_its_own(self) -> None:
        samples = [{'warm': 1, 'cold': 9}, {'warm': 7, 'cold': 2}, {'warm': 3, 'cold': 5}]
        self.assertEqual({'warm': 3, 'cold': 5}, run.medians_of(samples))

    def test_the_median_of_an_even_number_of_runs_is_whole(self) -> None:
        self.assertEqual({'warm': 2}, run.medians_of([{'warm': 1}, {'warm': 4}]))

    def test_an_implementation_that_always_fails_has_no_time(self) -> None:
        self.assertIsNone(run.medians_of([None, None]))

    def test_one_that_fails_in_some_runs_alone_is_a_fault(self) -> None:
        with self.assertRaises(ValueError):
            run.medians_of([{'warm': 1}, None])


class PinsTest(unittest.TestCase):
    def test_the_readme_pins_the_benchmark_and_blaze_by_commit(self) -> None:
        pins = run.pins_of((HERE / 'README.md').read_text(encoding='utf-8'))
        self.assertEqual({'Benchmark', 'Blaze'}, set(pins))
        for name, commit in pins.items():
            self.assertRegex(commit, '^[0-9a-f]{40}$', name)

    def test_a_readme_without_a_pin_is_a_fault(self) -> None:
        with self.assertRaises(ValueError):
            run.pins_of('Benchmark: ' + '0' * 40 + '\n')

    def test_every_image_is_pinned_by_its_digest(self) -> None:
        text = (HERE / 'Dockerfile').read_text(encoding='utf-8')
        stages = set(re.findall(r'^FROM \S+ AS (\S+)$', text, re.MULTILINE))
        images = set(re.findall(r'^FROM (\S+)', text, re.MULTILINE)) - stages
        self.assertEqual({'blaze', 'ajv', 'json_schema'}, stages - {'compiler'})
        self.assertTrue(images)
        for image in images:
            self.assertRegex(image, r':[\w.-]+@sha256:[0-9a-f]{64}$')


if __name__ == '__main__':
    unittest.main()
