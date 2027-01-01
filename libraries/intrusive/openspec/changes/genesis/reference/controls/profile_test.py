# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Regression checks for the CUT-008 evidence reader."""
from pathlib import Path
import tempfile
import unittest

import profile_check as pc


class Profiles(unittest.TestCase):
    def test_scope(self):
        rows = pc.inventory()
        for mode in ("on", "off"):
            table = pc.summary(rows, mode)
            primary = [r for r in table if r["scope"] == "primary"]
            self.assertEqual(len(primary), 5)
            self.assertEqual({r["mode"] for r in table}, {mode})
            for key, count in (("cpp_records", 283), ("generated", 512),
                               ("negative", 6), ("incomplete", 2), ("excluded_cases", 4)):
                self.assertEqual(sum(r[key] for r in primary), count)

        ledger = pc.read_table(pc.EVIDENCE / "profile-vectors.csv")
        pc.validate_vectors(ledger, rows)
        self.assertEqual(sum(r["off"] == "pass" for r in ledger), 1480)
        self.assertEqual(sum(r["on"] == "excluded" for r in ledger), 4)

    def test_reject_partial_and_duplicate(self):
        rows = pc.inventory()
        for invalid in (rows[1:], rows + [rows[0]], [rows[1], *rows[1:]]):
            with self.assertRaises(ValueError):
                pc.summary(invalid, "on")

        ledger = pc.read_table(pc.EVIDENCE / "profile-vectors.csv")
        for key in ("ordinal", "suite_id", "record_sha256", "off", "expected", "scenario_id"):
            bad = [dict(ledger[0], **{key: "invalid"}), *ledger[1:]]
            with self.subTest(key=key), self.assertRaises(ValueError):
                pc.validate_vectors(bad, rows)
        for bad in (ledger[1:], ledger + [ledger[0]], [ledger[1], *ledger[1:]]):
            with self.assertRaises(ValueError):
                pc.validate_vectors(bad, rows)

        output = [{k: r[k] for k in ("driver", "ordinal", "action", "record_sha256")}
                  for r in ledger if r["ordinal"]]
        self.assertEqual(ledger, pc.vector_ledger(rows, output, output))
        with self.assertRaises(ValueError):
            pc.vector_ledger(rows, output, [dict(output[0], record_sha256="a" * 64), *output[1:]])
        for bad in (output[1:], output + [output[0]]):
            with self.assertRaises(ValueError):
                pc.vector_ledger(rows, bad, bad)

    def test_reject_misclassified_or_unexplained_records(self):
        for key, value in (("positive", "-1"), ("execution_status", "fail"),
                           ("incomplete", "1"), ("selected_cases", "0"),
                           ("exclusion_reason", ""), ("sha256", "bad")):
            rows = pc.inventory()
            row = next(r for r in rows if r["excluded_cases"] != "0")
            row[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                pc.summary(rows, "off")

    def test_reject_partial_or_stale_log(self):
        text = (pc.EVIDENCE / "profiles.log").read_text()
        pc.check_log(text)
        for bad in ("", text[1:], text + text, text.replace("1001", "1000"),
                    text.replace("No errors detected.", "error"), text.split("forest")[0]):
            with self.assertRaises(ValueError):
                pc.check_log(bad)

    def test_changed_file(self):
        with tempfile.TemporaryDirectory() as dest:
            path = Path(dest) / "client"
            path.write_bytes(b"original")
            expected = pc.digest(path)
            pc.check_file(path, expected)
            path.write_bytes(b"changed")
            with self.assertRaises(ValueError):
                pc.check_file(path, expected)

    def test_duplicated_source_selection(self):
        with tempfile.TemporaryDirectory() as dest:
            paths = {}
            for name in ("MLS-S03", "MLS-S19", "UTR-S01", "UTR-S04"):
                paths[name] = Path(dest) / name
            paths["MLS-S03"].write_text("[0,1,8,3,4]")
            paths["MLS-S19"].write_text("[0,1,2,3,4]")
            for key in ("UTR-S01", "UTR-S04"):
                paths[key].write_text('{"insertion_tests":' + str(list(range(28))) + '}')
            pc.verify_selection([], paths)
            for key, bad in (("MLS-S19", "[0,1,3,4]"), ("UTR-S04", '{"insertion_tests":[1]}')):
                original = paths[key].read_text()
                paths[key].write_text(bad)
                with self.subTest(name=key), self.assertRaises(ValueError):
                    pc.verify_selection([], paths)
                paths[key].write_text(original)

    def test_wrong_reason_for_rejection(self):
        pc.check_probe(0, 1, "Rejected block row 1", "Rejected block row 1")
        for pair in ((0, 0), (1, 1), (0, -11)):
            with self.assertRaises(ValueError):
                pc.check_probe(*pair, "Rejected block row 1", "Rejected block row 1")
        with self.assertRaises(ValueError):
            pc.check_probe(0, 1, "unexpected record count", "Rejected block row 1")

    def test_project_dependencies(self):
        with self.assertRaises(ValueError):
            pc.project_path("webcpp", "libs/hash/include/webcpp/hash/unlisted.hpp")
        with self.assertRaises(ValueError):
            pc.project_path("reference", "../external.hpp")
        pc.project_path("webcpp", "libs/hash/include/webcpp/hash/digest.hpp")
        with self.assertRaises(ValueError):
            pc.project_path("reference", "source/include/webcpp/other/frontier.hpp")
        dependencies = pc.read_table(pc.EVIDENCE / "profile-dependencies.csv")
        pc.validate_dependencies(dependencies)
        for invalid in (dependencies[1:], dependencies + [dependencies[0]],
                        [d for d in dependencies if d["driver"] != "forest"]):
            with self.assertRaises(ValueError):
                pc.validate_dependencies(invalid)

    def test_evidence_closure(self):
        pc.audit(pc.EVIDENCE)
        with tempfile.TemporaryDirectory() as dest:
            scratch = Path(dest)
            for filename in pc.OUTPUTS:
                source = pc.EVIDENCE / filename
                (scratch / filename).write_bytes(source.read_bytes())
            for filename in pc.OUTPUTS:
                path = scratch / filename
                previous = path.read_bytes()
                path.write_bytes(previous + b"altered\n")
                with self.subTest(name=filename), self.assertRaises(ValueError):
                    pc.audit(scratch)
                path.write_bytes(previous)


if __name__ == "__main__":
    unittest.main()
