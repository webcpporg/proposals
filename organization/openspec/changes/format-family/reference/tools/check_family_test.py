# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Exercise the organization checks against mutations of the real headers and targets."""

import shutil
import tempfile
import unittest
from pathlib import Path

from check_family import FAMILY, WIRE, check


class FamilyTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        for source, name in ((FAMILY, "data_formats"), (WIRE, "wire")):
            destination = self.root / name
            shutil.copytree(source / "include", destination / "include")
            shutil.copyfile(source / "build.jam", destination / "build.jam")
        self.family = self.root / "data_formats"
        self.wire = self.root / "wire"
        self.headers = self.family / "include/webcpp/data_formats"

    def rejects(self, path, addition, message):
        with path.open("a", encoding="utf-8") as target:
            target.write("\n" + addition + "\n")
        self.assertIn(message, "\n".join(check(self.family, self.wire)))

    def test_reference(self):
        self.assertEqual(check(self.family, self.wire), [])

    def test_transitive_sibling(self):
        self.rejects(self.headers / "csv/config.hpp", "#include <webcpp/data_formats/bson.hpp>",
                     "sibling")

    def test_core_adapter(self):
        self.rejects(self.headers / "bson/error.hpp", "#include <webcpp/codecs.hpp>", "codecs")

    def test_cbor_core(self):
        self.rejects(self.headers / "cbor.hpp", "#include <webcpp/wire.hpp>", "wire")

    def test_old_namespace(self):
        self.rejects(self.headers / "cbor.hpp",
                     "namespace webcpp { namespace cbor = data_formats::cbor; }", "alias")

    def test_missing_namespace(self):
        path = self.headers / "bson/error.hpp"
        path.write_text("namespace webcpp::data_formats {}", encoding="utf-8")
        self.assertIn("namespace", "\n".join(check(self.family, self.wire)))

    def test_redundant_operations(self):
        for name in ("parse_into", "serialize", "encode", "decode", "decode_into"):
            with self.subTest(name=name):
                self.rejects(self.headers / "csv.hpp",
                             f"namespace webcpp::data_formats::csv {{ void {name}(); }}", name)

    def test_indirect_b2_dependency(self):
        path = self.family / "build.jam"
        original = path.read_text(encoding="utf-8")
        path.write_text(original.replace("alias cbor :", "alias cbor : bridge") +
                        "\nalias bridge : : : : <library>csv ;\n", encoding="utf-8")
        self.assertIn("cbor reaches csv", "\n".join(check(self.family, self.wire)))

    def test_wire_independence(self):
        self.rejects(self.wire / "include/webcpp/wire.hpp",
                     "#include <webcpp/data_formats.hpp>", "wire.hpp")


if __name__ == "__main__":
    unittest.main()
