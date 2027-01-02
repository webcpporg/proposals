# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""A changed-line report must not count repeated definitions twice."""
import unittest
import trie_coverage as coverage


class Coverage(unittest.TestCase):
    def test_delta(self):
        changed = coverage.additions(["same", "old"], ["same", "new", "body"])
        self.assertEqual(changed, {2, 3})
        groups = coverage.Counters(changed)
        for count in (0, 7, 0):
            branch = dict(source_block_id=1, destination_block_id=2, count=count)
            groups.observe(dict(
                lines=[dict(line_number=1, count=9, branches=[]),
                       dict(line_number=2, count=count, branches=[branch, dict(branch, count=0)]),
                       dict(line_number=3, count=0, branches=[])],
                functions=[dict(name="f", start_line=2, execution_count=count)]))
        self.assertEqual(groups.result(), (2, 1, 1, 1, 2, 1))


if __name__ == "__main__":
    unittest.main()
