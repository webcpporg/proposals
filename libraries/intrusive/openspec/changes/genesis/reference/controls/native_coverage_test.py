# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Reject stale, incomplete and mismatched native profile sets."""

import unittest

import native_coverage as campaign


class NativeCoverage(unittest.TestCase):
    def test_inventory(self):
        units = campaign.inputs()
        self.assertEqual(len(units), 67)
        for name in ("structural_state", "individual_algorithms", "individual_traits"):
            with self.subTest(program=name):
                self.assertEqual(units[name], [campaign.ROOT / "source/test" / (name + ".cpp")])
        self.assertEqual(len(units['umbrella']), 2)
        for name in ['review_outcomes', 'review_views', 'review_walk']:
            self.assertIn(name, units)
        self.assertEqual(len(campaign.FOCUSED), 15)
        self.assertTrue(campaign.FOCUSED <= units.keys())
        self.assertNotIn('succinct_limits64', campaign.FOCUSED)

    def test_examples(self):
        programs = campaign.examples()
        self.assertEqual(len(programs), 31)
        self.assertFalse(programs.keys() & campaign.inputs().keys())
        sample, = programs['example_tree']
        output = sample.with_suffix('.expected').read_bytes()
        campaign.check_output(sample, output)
        with self.assertRaises(ValueError):
            campaign.check_output(sample, output + b'wrong')

    def test_scope(self):
        profile = {'filename': str(campaign.HEADERS / 'intrusive/error.hpp'), 'branches': []}
        outside = {'filename': str(campaign.ROOT / 'source/test/config_test.cpp'), 'branches': []}
        self.assertEqual(campaign.production_records('config', [outside]), {})
        self.assertEqual(campaign.production_records('digest', [outside]), {})
        self.assertEqual(campaign.production_records('error', [outside, profile]),
                         {'intrusive/error.hpp': []})
        with self.assertRaises(ValueError):
            campaign.production_records('config', [])
        with self.assertRaises(ValueError):
            campaign.production_records('error', [outside])
        with self.assertRaises(ValueError):
            campaign.production_records('error', [profile, profile])

    def test_missing(self):
        for files in ([], ['a'], ['a', 'a'], ['a', 'b', 'b'], ['a', 'c']):
            with self.assertRaises(ValueError):
                campaign.verify_names({'a', 'b'}, files)
        campaign.verify_names({'a', 'b'}, ['b', 'a'])

    def test_two_directions(self):
        self.assertEqual(campaign.unseen((0, 2)), ['true'])
        self.assertEqual(campaign.unseen((1, 0)), ['false'])
        self.assertEqual(campaign.unseen((0, 0)), ['true', 'false'])
        self.assertFalse(campaign.unseen((1, 1)))


if __name__ == "__main__":
    unittest.main()
