# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Test the evidence inventory independently of any compiler's exit status."""

import unittest

import coverage_review as review


class Review(unittest.TestCase):
    def test_audit(self):
        sample = dict(header="example.hpp", line="12", column="4", missing="false",
                      reason="constant", assessment="constant", next_check="observe exits")
        measured = dict(sample, true_count="2", false_count="0")
        review.check_audit([measured], [sample])
        for rows in ([], [sample, sample], [dict(sample, missing="true")],
                     [dict(sample, column="3")], [dict(sample, reason="")]):
            with self.assertRaises(ValueError):
                review.check_audit([measured], rows)
        with self.assertRaises(ValueError):
            review.check_audit([dict(measured, true_count="0")], [sample])

    def test_transition(self):
        first = dict(header="a.hpp", line="2", column="6", missing="false")
        second = dict(first, line="3")
        current = [dict(second, line="9")]
        closed = dict(first, id="C01", before="2:6", after="", explanation="checked directly")
        kept = dict(second, id="C02", before="3:6", after="9:6", explanation="invariant")
        review.check_transition([first, second], current, [closed, kept])
        for bad in ([closed], [closed, kept, kept], [kept, closed], [closed, dict(kept, after="")],
                    [closed, dict(kept, id="C01")], [closed, dict(kept, explanation=" ")],
                    [closed, dict(kept, before="4:6")], [closed, dict(kept, after="9:9")]):
            with self.assertRaises(ValueError):
                review.check_transition([first, second], current, bad)

    def test_entries(self):
        records = [dict(tool=cc, operation=op, before_text_bytes="100", after_text_bytes="90",
                        same_listing="0", before_listing_sha256="a"*64, after_listing_sha256="b"*64)
                   for cc in ("gcc", "clang") for op in review.OPERATIONS]
        review.check_entries(records)
        for invalid in (records[:-1], records + records[:1],
                        [dict(records[0], same_listing="1"), *records[1:]]):
            with self.assertRaises(ValueError):
                review.check_entries(invalid)


if __name__ == "__main__":
    unittest.main()
