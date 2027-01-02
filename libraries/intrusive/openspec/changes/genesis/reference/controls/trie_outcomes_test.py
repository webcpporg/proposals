# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Check coordinate identity and absence detection on LLVM source profiles."""

import unittest

import trie_outcomes


class Outcomes(unittest.TestCase):
    def test_aggregate(self):
        # Keep separate short-circuit subexpressions on the same line.
        data = [[1, 1, 1, 3, 2, 0, 0, 0, 4], [1, 7, 1, 9, 0, 0, 0, 0, 4],
                [1, 1, 1, 3, 0, 3, 0, 0, 4], [3, 1, 4, 3, 1, 0, 0, 0, 4]]
        self.assertEqual(trie_outcomes.group(data),
                         {(1, 1, 1, 3): [2, 3], (1, 7, 1, 9): [0, 0],
                          (3, 1, 4, 3): [1, 0]})

    def test_invalid(self):
        for data in ([], [[1]], [[1, 1, 1, 3, -1, 0, 0, 0, 4]]):
            with self.assertRaises(ValueError):
                trie_outcomes.group(data)


if __name__ == "__main__":
    unittest.main()
