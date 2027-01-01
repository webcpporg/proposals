# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Verify evidence failures without modifying a checked listing or a library header."""

import csv
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
import unittest

import layout_assembly as audit


class Reports(unittest.TestCase):
    def setUp(self):
        scratch = TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.folder = Path(scratch.name) / "evidence"
        shutil.copytree(audit.ROOT / "evidence/layout-assembly", self.folder)

    def replace(self, name, old, new):
        path = self.folder / name
        source = path.read_text()
        self.assertIn(old, source)
        path.write_text(source.replace(old, new, 1))

    def test_guide_follows_local_function_bodies(self):
        with (self.folder / "summary.csv").open() as rows:
            values = {(r["symbol"], r["compiler"], r["version"]): r["local_bytes"]
                      for r in csv.DictReader(rows)}
        guide = (audit.ROOT / "source/doc/trees.adoc").read_text()
        labels = ("Dense lookup, in-order records", "Dense lookup, heap records",
                  "First retained peak", "Read a retained MMR leaf",
                  "Look up a three-bit sparse key", "Append to the reduced tree",
                  "Append to the MMR")
        for name, label in zip(audit.CASES, labels, strict=True):
            results = [" to ".join(values[name, cc, version] for version in audit.VERSIONS)
                       for cc in audit.COMPILERS]
            self.assertIn("|" + label + " |" + " |".join(results), guide.splitlines())

    def test_missing_driver(self):
        self.replace("runs.log", "clang before PASS", "clang before SKIP")
        with self.assertRaisesRegex(ValueError, "Missing checked client"):
            audit.check(self.folder)

    def test_listing_disagrees_with_object(self):
        self.replace("gcc-after-leaf_at.asm", "__popcountdi2", "other_function")
        with self.assertRaisesRegex(ValueError, "leaf_at"):
            audit.check(self.folder)

    def test_missing_instruction(self):
        name = "read_inorder"
        lines = (self.folder / "gcc-after-read_inorder.asm").read_text().splitlines()
        del lines[1]
        with self.assertRaises(ValueError):
            audit.analyze("\n".join(lines), name)

    def test_incomplete_summary(self):
        path = self.folder / "summary.csv"
        path.write_text("\n".join(path.read_text().splitlines()[:-1]) + "\n")
        with self.assertRaisesRegex(ValueError, "Summary mismatch"):
            audit.check(self.folder)

    def test_stale_headers(self):
        self.replace("after.sha256", "tree.hpp", "other.hpp")
        with self.assertRaisesRegex(ValueError, "Headers changed"):
            audit.check(self.folder)

    def test_wrong_baseline(self):
        self.replace("before.sha256", "tree.hpp", "other.hpp")
        with self.assertRaisesRegex(ValueError, "baseline"):
            audit.check(self.folder)


if __name__ == "__main__":
    unittest.main()
