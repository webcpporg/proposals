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
        for path in ("Jamfile", "family_contracts.cpp", "reuse.cpp", "support/formats.hpp"):
            destination = self.family / "test" / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(FAMILY / "test" / path, destination)
        shutil.copytree(WIRE / "test/conformance", self.wire / "test/conformance")

    def rejects(self, path, addition, message):
        with path.open("a", encoding="utf-8") as target:
            target.write("\n" + addition + "\n")
        self.assertIn(message, "\n".join(check(self.family, self.wire)))

    def test_reference(self):
        self.assertEqual(check(self.family, self.wire), [])

    def test_new_unregistered_component(self):
        self.rejects(self.family / "build.jam", "alias extra_codecs : extra ;",
                     "shared fixture coverage mismatch")

    def test_fixture_with_wrong_name(self):
        source = self.family / "test/support/formats.hpp"
        source.write_text(source.read_text().replace('.name = "cbor"', '.name = "csv"'))
        self.assertIn("fixture identity mismatch", "\n".join(check(self.family, self.wire)))

    def test_unexplained_exclusion(self):
        source = self.family / "test/support/formats.hpp"
        source.write_text(source.read_text().replace(".nested_exclusion =", ".exclusion ="))
        self.assertIn("missing exclusion reason", "\n".join(check(self.family, self.wire)))

    def test_disabled_contract(self):
        source = self.wire / "test/conformance/csv.cpp"
        source.write_text(source.read_text().replace("typed_recovery();", ""))
        self.assertIn("missing specialized contract typed_recovery",
                      "\n".join(check(self.family, self.wire)))

    def test_missing_visitor(self):
        source = self.family / "test/reuse.cpp"
        source.write_text(source.read_text().replace("formats::each(", "formats::one("))
        self.assertIn("must run every registered format", "\n".join(check(self.family, self.wire)))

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
