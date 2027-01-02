# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Test the iterator rule and diagnostic accounting independently of compiler runs."""

import csv
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import analyzer
import member_review
import quality_review
import quality_tidy


class IteratorRule(unittest.TestCase):
    @staticmethod
    def examine(name, base):
        record = dict(kind="CXXRecordDecl", name=name, completeDefinition=True,
                      bases=[{"type": {"desugaredQualType": base + "<T>"}}],
                      inner=[{"name": "operator++", "kind": "CXXMethodDecl"}])
        return list(member_review.iterator_bases(record, ("intrusive", "detail")))

    def test_known_boost_interfaces(self):
        for name in ("tree_iterator", "edge_cursor", "vertex_cursor"):
            owner = "detail::" + name
            with self.subTest(name=name):
                self.assertEqual(self.examine(name, member_review.CURSOR_BASES[owner]), [owner])

    def test_unrelated_base(self):
        with self.assertRaisesRegex(ValueError, "must use boost::iterator_facade"):
            self.examine("tree_iterator", "private_cursor")

    def test_new_iterator_needs_review(self):
        for base in ("private_cursor", "boost::iterator_facade"):
            with self.subTest(base=base), self.assertRaisesRegex(ValueError, "Review new iterator"):
                self.examine("untested_cursor", base)


class AnalyzerSelection(unittest.TestCase):
    def test_project_default(self):
        with patch.dict(os.environ, {}, clear=True):
            self.assertEqual(quality_tidy.analyzer_path(Path("webcpp")),
                             Path("webcpp/.local/clang-tidy/bin/clang-tidy"))

    def test_override(self):
        with patch.dict(os.environ, {"CLANG_TIDY": "/opt/review/bin/clang-tidy"}):
            self.assertEqual(quality_tidy.analyzer_path(Path("webcpp")),
                             Path("/opt/review/bin/clang-tidy"))

    def test_llvm_version(self):
        for banner in ("Ubuntu LLVM version 24.0.0", "LLVM version 24.1.0git"):
            with self.subTest(banner=banner):
                quality_tidy.check_version(banner)
        for banner in ("LLVM version 23.1.9", "LLVM version 25.0", "LLVM version 240.0",
                       "clang version 24.0.0", ""):
            with self.subTest(banner=banner), self.assertRaises(ValueError):
                quality_tidy.check_version(banner)

    def test_prerequisite_receipts(self):
        banner = "Ubuntu LLVM version 24.0.0\n  Optimized build.\nSHA256 " + "a" * 64
        matrix = banner + "\nHeaderFilterRegex filter"
        quality_review.same_analyzer(banner, matrix)
        for other in ("", banner[:-1], banner[:-1] + "b", banner + "\nSHA256 " + "a" * 64,
                      banner.replace("24.0", "23.1")):
            with self.subTest(receipt=other), self.assertRaises(ValueError):
                quality_review.same_analyzer(other, matrix)

    def test_aggregate_license_and_inventory(self):
        _, text = analyzer.inventory()
        sample = (analyzer.SOURCE / "test/algorithm_forest.cpp").read_text()
        self.assertEqual(text.split("#include", 1)[0], sample.split("#include", 1)[0])
        root = analyzer.SOURCE / "include"
        expected = sorted(f"#include <{p.relative_to(root).as_posix()}>"
                          for p in root.rglob("*.hpp"))
        self.assertEqual([line for line in text.splitlines() if line.startswith("#include")],
                         expected)


class Diagnostics(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name)
        self.summary = self.path / "summary"
        self.log = self.path / "graph_test.cpp.log"
        self.enterContext(patch.object(quality_tidy, "UNITS", ["graph_test"]))
        self.enterContext(patch.object(quality_tidy, "EXTRA", []))
        source = quality_tidy.ROOT / "source/test/graph_test.cpp"
        self.warning = f"{source}:1:7: error: sample [test-rule,-warnings-as-errors]\n"

    def test_visible(self):
        self.summary.write_text("graph_test.cpp 1\n")
        self.log.write_text(self.warning)
        self.assertTrue(quality_tidy.collect(self.path))
        with (self.path / "open.csv").open() as report:
            entry, = csv.DictReader(report)
        self.assertEqual(entry["check"], "test-rule")
        self.assertEqual(entry["source"], "source/test/graph_test.cpp")

    def test_missing_or_duplicate(self):
        for count in (0, 2):
            self.summary.write_text("graph_test.cpp 0\n" * count)
            with self.subTest(count=count), self.assertRaises(ValueError):
                quality_tidy.collect(self.path)

    def test_exit_and_output_must_agree(self):
        for status, text in [(0, self.warning), (0, ""), (1, "No warnings"), (2, self.warning)]:
            self.summary.write_text(f"graph_test.cpp {status}\n")
            self.log.write_text(text)
            with self.subTest(status=status, text=text), self.assertRaises(ValueError):
                quality_tidy.collect(self.path)


class AllClients(unittest.TestCase):
    def setUp(self):
        self.units = {"test/a.cpp", "example/a.cpp", "aggregate.cpp"}
        self.expected = {(mode, name) for mode in ("on", "off") for name in self.units}
        self.records = [(mode, name, 0, 0) for mode, name in sorted(self.expected)]

    def test_complete(self):
        analyzer.check_cases(self.units, self.records)

    def test_missing_duplicate_foreign_and_empty(self):
        for bad in (self.records[1:], self.records + self.records[:1],
                    self.records + [("on", "a.cpp", 0, 0)], []):
            with self.subTest(records=bad), self.assertRaises(ValueError):
                analyzer.check_cases(self.units, bad)

    def test_dirty_and_crashed(self):
        for status, count in [(0, 1), (1, 0), (1, 1), (-9, 0)]:
            bad = self.records.copy()
            bad[0] = (*bad[0][:2], status, count)
            with self.subTest(record=bad[0]), self.assertRaises(ValueError):
                analyzer.check_cases(self.units, bad)

    def test_changed_inputs(self):
        with self.assertRaises(ValueError):
            analyzer.check_inputs("old", "new")

    def test_logs(self):
        clean = "11 warnings generated.\nSuppressed 11 warnings (11 in non-user code).\n"
        self.assertEqual(analyzer.diagnostics(clean), 0)
        self.assertEqual(analyzer.diagnostics("file.cpp:3:4: error: broken [thing]"), 1)
        self.assertEqual(analyzer.diagnostics("clang: fatal error: bad option"), 1)
        for log in ("", "   ", "error: incomplete input"):
            with self.subTest(log=log), self.assertRaises(ValueError):
                analyzer.check_log(log, "test")


if __name__ == "__main__":
    unittest.main()
