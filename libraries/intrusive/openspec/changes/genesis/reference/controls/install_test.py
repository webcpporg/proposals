# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""CUT-010. Check the real delivery and reject incomplete or stale copies."""
import csv
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


import install_check as install
from install_check import COLUMNS, read_deps


REF = Path(__file__).resolve().parents[1]


class DependencyTest(unittest.TestCase):
    def test_origins(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            stage = root / "stage"
            stage.mkdir()
            record = stage / "deps.d"
            client = "consumer/client.cpp"
            manifest = {client: "unused"}
            record.write_text(f"client: {client} ../sdk/version.hpp")
            self.assertEqual(read_deps(record, stage, [root / "sdk"], manifest), [client])
            for path, reason in (("../source/example.cpp", "unapproved dependency"),
                                 ("ambient.hpp", "unknown staged dependency"),
                                 ("../sdk/webcpp/hash.hpp", "ambient WebCPP dependency")):
                record.write_text(f"client: {client} {path}")
                with self.subTest(path=path), self.assertRaisesRegex(ValueError, reason):
                    read_deps(record, stage, [root / "sdk"], manifest)


class ExampleTest(unittest.TestCase):
    def test_target_roots(self):
        jamfile = (install.SOURCE / "build.jam").read_text()
        install.check_targets(jamfile)
        for wrong in (jamfile + "\nalias extra : : : : <include>example ;",
                      jamfile.replace("<include>include", "<include>include <include>example")):
            with self.assertRaises(ValueError):
                install.check_targets(wrong)

    def test_nested_programs(self):
        self.assertEqual(len(install.programs()), 12)
        self.assertEqual(install.client_path("tree"), "consumer/intrusive/examples/trees/tree.cpp")
        self.assertEqual(install.client_path("linked_mls"),
                         "consumer/intrusive/examples/mls/linked_mls.cpp")
        self.assertEqual(install.client_path("merkle_profiles", "expected"),
                         "consumer/intrusive/examples/composition/merkle_profiles.expected")

    def test_core_visibility(self):
        for program in ("linked_mls", "tree"):
            self.assertEqual(install.include_flags(program), ["-Iinclude"])
            core = [install.client_path(program), "include/webcpp/intrusive/geometry.hpp"]
            install.check_paths(program, core)
            for path in ("providers/include/webcpp/hash/digest.hpp",
                         "consumer/intrusive/examples/mls/tree.hpp",
                         "consumer/intrusive/examples/support/digest.hpp"):
                with self.subTest(client=program, path=path), self.assertRaises(ValueError):
                    install.check_paths(program, core + [path])

    def test_selective_paths(self):
        for program in ("bitcoin", "merkle_profiles"):
            with self.subTest(program=program):
                headers = sorted(install.example_headers(program))
                paths = [install.client_path(program), "include/webcpp/intrusive/frontier.hpp",
                         "providers/include/webcpp/hash/digest.hpp"] + headers
                install.check_paths(program, paths)
                with self.assertRaises(ValueError):
                    install.check_paths(program, paths[:-1])
                for extra in ("mls/tree.hpp", "bitcoin/taproot.hpp", "mls/fixture.hpp"):
                    with self.assertRaises(ValueError):
                        install.check_paths(program, paths + ["consumer/intrusive/examples/" + extra])

    def test_registration(self):
        parse = install.registrations
        tree = "webcpp.example intrusive/examples/trees/tree.cpp"
        self.assertEqual(parse(tree + " ;"), {"tree": ()})
        with self.assertRaises(ValueError):
            parse(tree + " : <include>. <library>/webcpp/hash//hash ;")
        good = ("webcpp.example intrusive/examples/bitcoin/bitcoin.cpp : "
                "<include>. <library>/webcpp/hash//hash ;")
        self.assertEqual(parse(good), {"bitcoin": ("bitcoin",)})
        for bad in (good + "\n" + good, good.replace("<include>. ", ""),
                    good.replace("bitcoin/", "torrent/"), good.replace("intrusive/examples/", ""),
                    good.replace("hash//hash", "intrusive//extra")):
            with self.subTest(registration=bad), self.assertRaises(ValueError):
                parse(bad)

    def test_local_staging(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            program = "bitcoin"
            install.stage_example(root, program, install.inputs(None))
            prefix = root / "clients" / program / "consumer" / "intrusive/examples"
            self.assertTrue((prefix / "bitcoin/merkle.hpp").is_file())
            self.assertFalse((prefix / "bitcoin/taproot.hpp").exists())
            self.assertFalse((prefix / "mls/tree.hpp").exists())
            copied = {p.relative_to(root / "clients" / program).as_posix()
                      for p in prefix.rglob("*.hpp")}
            self.assertEqual(copied, install.example_headers(program))


class InstallTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        for name in ("results.csv", "manifest.csv", "deps.csv", "check.log"):
            path = REF / "evidence" / ("install-" + name)
            self.assertTrue(path.is_file(), "missing " + path.name)
            shutil.copy(path, self.folder)

    def verify(self, message=None):
        result = subprocess.run([sys.executable, "-B", str(REF / "controls/install_check.py"),
                                 "--verify", "--reports", str(self.folder)],
                                text=True, capture_output=True)
        if message is None:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(message, result.stderr)

    def mutate(self, name, edit):
        dest = self.folder / ("install-" + name + ".csv")
        with dest.open() as f:
            header, *rows = csv.reader(f)
        edit(rows)
        with dest.open("w") as f:
            csv.writer(f, lineterminator="\n").writerows([header] + rows)

    def change_first(self, name, column, value):
        def edit(rows):
            rows[0][COLUMNS[name].index(column)] = value

        self.mutate(name, edit)

    def test_delivered_programs(self):
        self.verify()

    def test_missing(self):
        self.mutate("results", lambda rows: rows.pop())
        self.verify("result matrix")

    def test_duplicate(self):
        self.mutate("results", lambda rows: rows.append(rows[0]))
        self.verify("result matrix")

    def test_failed_program(self):
        self.change_first("results", "status", "fail")
        self.verify("invalid result")

    def test_wrong_output(self):
        self.change_first("results", "output_sha256", "a" * 64)
        self.verify("output mismatch")

    def test_source_drift(self):
        self.change_first("manifest", "sha256", "a" * 64)
        self.verify("input manifest")

    def test_ambient_dependency(self):
        for path in ("/checkout/include/webcpp/intrusive.hpp",
                     "include/webcpp/hash.hpp"):
            with self.subTest(path=path):
                self.change_first("deps", "paths", path)
                self.verify("dependency")

    def test_visibility_control(self):
        dest = self.folder / "install-check.log"
        dest.write_text(dest.read_text().replace("visible=bitcoin ", "visible=ct "))
        self.verify("isolation")

    def test_exception_control(self):
        dest = self.folder / "install-check.log"
        dest.write_text(dest.read_text().replace("exceptions=off", "exceptions=on"))
        self.verify("isolation")

    def test_duplicate_log(self):
        dest = self.folder / "install-check.log"
        dest.write_text(dest.read_text() * 2)
        self.verify("isolation")

    def test_missing_control(self):
        dest = self.folder / "install-check.log"
        dest.write_text("")
        self.verify("isolation")

    def test_dependency_drift(self):
        self.mutate("deps", lambda rows: rows.pop())
        self.verify("dependency")


if __name__ == "__main__":
    unittest.main()
