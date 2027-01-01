# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Exercise rejection of incomplete or contradictory COST-001 records."""

from copy import deepcopy
import unittest

import check


class CostReview(unittest.TestCase):
    def test_changed_type(self):
        rows = check.table(check.DEFAULT, "text")
        check.verify_images(rows)
        for field in ("client", "text_sha256", "text_bytes", "verified_same_code"):
            changed = deepcopy(rows)
            row = next(r for r in changed if r["client"] == "reordered_tree")
            row[field] = {"client": "explicit_tree", "text_sha256": "a" * 64,
                          "text_bytes": "11", "verified_same_code": "0"}[field]
            with self.assertRaises(ValueError):
                check.verify_images(changed)

    def test_bad_trace(self):
        trace = (check.DEFAULT / "ascending.log").read_text().splitlines()
        check.verify_trace("ascending", trace)
        for old, new in [("wipe 112", "wipe 111"), ("update 01", "update 02"),
                         ("append", "root"), ("out 4bb6", "out 0000")]:
            with self.subTest(old=old):
                changed = "\n".join(trace).replace(old, new, 1).splitlines()
                with self.assertRaises(ValueError):
                    check.verify_trace("ascending", changed)

    def test_stale_clock(self):
        samples = check.table(check.DEFAULT, "samples")
        check.summary(samples)
        for field in ("cpu_ns", "repeat", "compiler", "position", "result_sha256"):
            changed = deepcopy(samples)
            changed[1][field] = "0"
            with self.assertRaises(ValueError):
                check.summary(changed)

    def test_unreported_execution(self):
        rows = check.table(check.DEFAULT, "runs")
        check.verify_runs(rows)
        for changed in (rows[1:], rows + [rows[0]], rows[:-1] + [rows[0]]):
            with self.assertRaises(ValueError):
                check.verify_runs(changed)

    def test_invalid_call_sites(self):
        rows = check.table(check.DEFAULT, "calls")
        check.verify_calls(rows)
        for changed in (rows + [rows[0]], rows[1:]):
            with self.assertRaises(ValueError):
                check.verify_calls(changed)
        rows[0]["instruction"] = "mov"
        with self.assertRaises(ValueError):
            check.verify_calls(rows)

    def test_wrong_error(self):
        rows = check.table(check.DEFAULT, "runs")
        row = next(r for r in rows if r["case"] == "full")
        row["exit_code"] = "0"
        with self.assertRaises(ValueError):
            check.verify_runs(rows)


if __name__ == "__main__":
    unittest.main()
