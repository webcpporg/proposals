# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Negative and positive controls for the Intrusive acceptance projection."""
from collections import Counter
import copy
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch
import unittest

import acceptance_review as audit


class AcceptanceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cases = audit.read("inherited.csv")
        cls.scope = audit.read("scope.csv")
        cls.original = audit.read("acceptance.csv")
        cls.lanes = audit.read("evidence/lanes.csv")

    def test_structural_targets(self):
        tests, _ = audit.verify.targets()
        count = len(list((audit.verify.SRC / "include").rglob("*.hpp")))
        self.assertEqual(Counter(tests.values()), {"compile": count, "run": 106, "example": 31})
        for name in ("tree", "basic_tree", "incremental_tree", "dense_tree",
                     "sparse_tree", "mmr_tree", "trees-make_tree", "trees-traits",
                     "trees-options", "trees-concepts", "trees-operations", "trees-slots",
                     "algorithm-prefix", "trees-concepts-key", "bit_vector", "radix_tree",
                     "bucket_tree", "compressed_sparse", "compressed_sparse_tree", "succinct"):
            self.assertEqual(tests["alone-intrusive-" + name], "compile")
        for name in ("tree_test", "structural_state", "individual_algorithms", "individual_traits"):
            with self.subTest(program=name):
                self.assertEqual(tests[name], "run")
                self.assertEqual(tests[name + "_no_exceptions"], "run")
        self.assertEqual(tests["example/tree"], "example")

    def test_registered_headers(self):
        with tempfile.TemporaryDirectory() as temp:
            stage = Path(temp) / "src"
            shutil.copytree(audit.verify.SRC, stage)
            with patch.object(audit.verify, "SRC", stage):
                jam = stage / "test/Jamfile"
                clean = jam.read_text()
                audit.verify.targets()
                for pattern in ("intrusive/algorithm/*.hpp", "intrusive/trees/concepts/*.hpp"):
                    self.assertIn(pattern, clean)
                    for replacement in ("", pattern + " " + pattern, pattern + " missing/*.hpp"):
                        with self.subTest(pattern=pattern, replacement=replacement):
                            jam.write_text(clean.replace(pattern, replacement))
                            with self.assertRaisesRegex(ValueError, "header"):
                                audit.verify.targets()

    def test_web_inventory(self):
        tests, _ = audit.verify.targets()
        expected = {name: kind for name, kind in tests.items() if kind != "compile"}
        self.assertEqual(audit.verify.executables(), expected)
        self.assertIn("example/consistency", expected)
        self.assertIn("consistency", expected)
        for corrupt in ([], list(expected)[:-1], [*expected, "consistency"],
                        [*expected, "unrelated"]):
            with self.assertRaises(ValueError):
                audit.verify.check_executables(corrupt)

    def test_supplemental_matrix(self):
        from controls import results
        results.checks()
        read = results.read
        for table, field, value in (("browser.csv", "exit", "1"),
                                    ("release.csv", "toolset", "unsupported")):
            with self.subTest(table=table):
                data = read(table)
                data[0][field] = value
                with patch.object(results, "read", lambda key: data if key == table else read(key)):
                    with self.assertRaises(ValueError):
                        results.checks()

    def test_lane_import(self):
        with tempfile.TemporaryDirectory() as temp:
            files = {}
            for compiler in ("gcc-14", "clang-linux-24"):
                path = Path(temp) / (compiler + ".xml")
                path.write_text(f'<build><command>"b2" "-a" "--dump-tests" "variant=release" '
                                f'"toolset={compiler}"</command></build>')
                files[compiler] = path
            good = [f"{name}={path}" for name, path in files.items()]
            parse = audit.verify.lane_files
            self.assertEqual(parse(good, "release"), files)
            for bad in ([], good[:1], good + good[:1], good + ["native=file"]):
                with self.assertRaises(ValueError):
                    parse(bad, "release")
            with self.assertRaises(ValueError):
                parse(good, "debug")
            gcc, clang = files.values()
            clang.write_bytes(gcc.read_bytes())
            with self.assertRaisesRegex(ValueError, "Duplicate XML"):
                parse(good, "release")
            clang.write_text(gcc.read_text().replace("variant=release", "variant=debug"))
            with self.assertRaisesRegex(ValueError, "variant"):
                parse(good, "release")
            debug = {}
            for target in audit.verify.TARGETS:
                path = Path(temp) / (target + ".xml")
                path.write_text(f'<build><command>"b2" "-a" "--dump-tests" '
                                f'"toolset={target}"</command></build>')
                debug[target] = path
            implicit = [f"{target}={path}" for target, path in debug.items()]
            self.assertEqual(parse(implicit, "debug"), debug)
            native = debug["native"]
            clean = native.read_text()
            for option in ("-a", "--dump-tests"):
                with self.subTest(missing=option):
                    native.write_text(clean.replace(f'"{option}"', '""'))
                    with self.assertRaisesRegex(ValueError, "clean"):
                        parse(implicit, "debug")

    def test_operation_headers(self):
        from controls import install_check
        for name in ("operations", "slots"):
            for mode in (True, False):
                self.assertIn((mode, f"webcpp/intrusive/trees/{name}.hpp", mode),
                              install_check.PROBES)

    def test_operation_clients(self):
        expected = {f"TRE-{i:03}" for i in range(1, 16)}
        self.assertEqual({key for key in audit.verify.EXPECTED if key.startswith("TRE-")},
                         expected)
        for name in ("dense", "level"):
            test = f"test_{name}_operations"
            include = f'#include "support/{name}_operations.hpp"'
            definition = f"inline void {test}() {{}}"
            invocation = f"{test}();"
            body = (f"{include}\nvoid run_tests() {{ {invocation} }}\n"
                    "int main() {\n#ifdef WEBCPP_HAS_EXCEPTIONS\n    run_tests();\n"
                    "#else\n    run_tests();\n#endif\n}")
            check = audit.verify.support_test
            check(body, name, definition)
            for client, header in ((body.replace(invocation, ""), definition),
                                   (body.replace(include, ""), definition),
                                   (body.replace("run_tests();", ""), definition),
                                   (body.replace("run_tests();", "", 1), definition),
                                   (body.replace("#else\n    run_tests();", "#else"), definition),
                                   (body.replace(invocation, "// " + invocation), definition),
                                   (body, f"void {test}();")):
                with self.assertRaises(ValueError):
                    check(client, name, header)

    def test_unreachable_tree_header(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp) / "webcpp"
            nested = base / "intrusive/trees"
            nested.mkdir(parents=True)
            entry = base / "intrusive.hpp"
            entry.write_text("#include <webcpp/intrusive/trees/concepts.hpp>\n")
            concepts = nested / "concepts.hpp"
            concepts.write_text("#include <webcpp/intrusive/trees/options.hpp>\n")
            options = nested / "options.hpp"
            options.write_text("#pragma once\n")
            headers = [entry, concepts, options]
            audit.verify.umbrella(base, headers)
            concepts.write_text("#pragma once\n")
            with self.assertRaises(ValueError):
                audit.verify.umbrella(base, headers)

    def test_coverage_inventory(self):
        for table, root in (("gcov.csv", "include/webcpp"), ("gcov-examples.csv", "example")):
            base = audit.verify.SRC / root
            good = audit.read("evidence/" + table)
            audit.verify.check_coverage(good, base)
            impossible = copy.deepcopy(good)
            impossible[0]["hit"] = str(1 + int(impossible[0]["lines"]))
            for rows in ([], good[1:], [good[0], *good], good[:-1], impossible):
                with self.subTest(table=table, size=len(rows)):
                    with self.assertRaises(ValueError):
                        audit.verify.check_coverage(rows, base)

    def test_installed_boundary(self):
        with tempfile.TemporaryDirectory() as temp:
            stage = Path(temp) / "src"
            shutil.copytree(audit.verify.SRC, stage)
            with patch.object(audit.verify, "SRC", stage):
                audit.verify.targets()
                header = stage / "include/webcpp/intrusive/geometry.hpp"
                clean = header.read_text()
                for line in ('#include "merkle_bitcoin.hpp"', '# include <webcpp/hash/digest.hpp>',
                             '#include <webcpp/device/config.hpp>', '#include "../example/demo.hpp"',
                             'using bittorrent_client = int;', 'using local = client::bitcoin;'):
                    with self.subTest(line=line):
                        header.write_text(clean + "\n" + line + "\n")
                        with self.assertRaises(ValueError):
                            audit.verify.targets()
                header.write_text(clean)
                example = stage / "example/intrusive/examples/bitcoin/merkle.hpp"
                public = header.parent / "merkle" / "bitcoin.hpp"
                example.rename(public)
                with self.assertRaises(ValueError):
                    audit.verify.targets()

    def test_example_dependencies(self):
        with tempfile.TemporaryDirectory() as temp:
            stage = Path(temp) / "src"
            shutil.copytree(audit.verify.SRC, stage)
            with patch.object(audit.verify, "SRC", stage):
                jam = stage / "example/Jamfile"
                clean = jam.read_text()
                for broken in (clean.replace("linked_mls.cpp ;",
                                             "linked_mls.cpp : <library>/webcpp/hash//hash ;"),
                               clean.replace("bitcoin.cpp : <include>. <library>/webcpp/hash//hash", "bitcoin.cpp")):
                    jam.write_text(broken)
                    with self.assertRaises(ValueError):
                        audit.verify.targets()
                jam.write_text(clean)
                test = stage / "test/contract_test.cpp"
                test.write_text(test.read_text() + "#include <webcpp/hash.hpp>\n")
                with self.assertRaises(ValueError):
                    audit.verify.targets()

    def test_profile_client_evidence(self):
        log = audit.text("evidence/profile-clients.log")
        source = audit.text("controls/profile_clients.cpp")
        audit.profile_clients(log, source)
        for broken in (log.replace("30/30", "29/30", 1), log.replace("ASan", "skipped"),
                       log.replace("exceptions=on", "exceptions=off", 1),
                       log.replace("13/13", "12/13", 1),
                       log + "No errors detected.\n"):
            with self.assertRaises(ValueError):
                audit.profile_clients(broken, source)
        with self.assertRaises(ValueError):
            audit.profile_clients(log, source.replace("bitcoin/taproot.hpp", "bitcoin/merkle.hpp"))

    def test_profile_isolation(self):
        with tempfile.TemporaryDirectory() as temp:
            stage = Path(temp) / "src"
            shutil.copytree(audit.verify.SRC, stage)
            with patch.object(audit.verify, "SRC", stage):
                profile = stage / "example/intrusive/examples/torrent/merkle.hpp"
                original = profile.read_text()
                for edit in ('#include <intrusive/examples/bitcoin/frontier.hpp>',
                             '#include "../fixture.hpp"', '#include <webcpp/crypto.hpp>'):
                    with self.subTest(edit=edit):
                        profile.write_text(original + "\n" + edit + "\n")
                        with self.assertRaises(ValueError):
                            audit.verify.targets()
                profile.write_text(original.replace("namespace webcpp::intrusive::examples::torrent",
                                                    "namespace webcpp::intrusive::other"))
                with self.assertRaises(ValueError):
                    audit.verify.targets()
                profile.write_text(original)
                core = stage / "include/webcpp/intrusive/geometry.hpp"
                core.write_text(core.read_text() + "#include <intrusive/examples/mls/tree.hpp>\n")
                with self.assertRaises(ValueError):
                    audit.verify.targets()

    def test_distinct_programs(self):
        with tempfile.TemporaryDirectory() as temp:
            stage = Path(temp) / "src"
            shutil.copytree(audit.verify.SRC, stage)
            with patch.object(audit.verify, "SRC", stage):
                program = stage / "example/intrusive/examples/bitcoin/bitcoin.cpp"
                program.with_suffix(".expected").unlink()
                with self.assertRaises(ValueError):
                    audit.verify.targets()

    def test_annex(self):
        actual = audit.review_sources(self.cases)
        self.assertEqual(len(actual), 270)
        self.assertEqual(sum(bool(r["old_test"]) for r in actual.values()), 150)

    def test_missing_and_duplicate(self):
        for broken in [self.cases[:-1], self.cases + [self.cases[0]],
                       self.cases[:-1] + [self.cases[0]]]:
            with self.assertRaises(ValueError):
                audit.review_sources(broken)

    def test_stale_and_unreviewed(self):
        for key, value in [("criterion_sha256", "1" * 64), ("criterion", ""),
                           ("old_test", "invented"), ("change", "same"), ("source_line", "0")]:
            cases = copy.deepcopy(self.cases)
            next(row for row in cases if row["scenario_id"] == "GEN-002")[key] = value
            with self.assertRaises(ValueError):
                audit.review_sources(cases)

    def test_no_historical_pass(self):
        reviewed = audit.review_sources(self.cases)
        self.assertEqual(reviewed["GEN-020"]["old_status"], "pass")
        with self.assertRaises(ValueError):
            audit.reconcile(reviewed, {})

    def test_scope(self):
        mapping = audit.scopes(self.scope, self.original)
        self.assertEqual(len(mapping), 43)
        self.assertEqual(mapping["OWN-001"]["scope"], "owner")
        self.assertEqual(mapping["CUT-009"]["scope"], "complete")
        for broken in (self.scope[:-1], self.scope + self.scope[:1]):
            with self.assertRaises(ValueError):
                audit.scopes(broken, self.original)

    def test_wrong_scope(self):
        for case, key, value in [("OWN-001", "scope", "complete"),
                                 ("TOP-MIG-006", "outstanding", ""),
                                 ("SHR-009", "test", ""),
                                 ("CUT-009", "scope", "retirement")]:
            rows = copy.deepcopy(self.scope)
            next(row for row in rows if row["scenario_id"] == case)[key] = value
            with self.assertRaises(ValueError):
                audit.scopes(rows, self.original)

    def test_missing_lane_duplicate_and_bad_exit(self):
        audit.lane_matrix(self.lanes)
        for invalid in ([], self.lanes[:-1], self.lanes + self.lanes[:1],
                        [dict(self.lanes[0], result="fail")] + self.lanes[1:]):
            with self.assertRaises(ValueError):
                audit.lane_matrix(invalid)

    def test_missing_program_and_missing_function(self):
        with self.assertRaises(ValueError):
            audit.check_symbol("test/frontier.cpp::nonexistent_case")
        with self.assertRaises(ValueError):
            audit.check_symbol("test/missing_file.cpp::main")
        audit.check_symbol("test/frontier.cpp::capacity_and_failure")

    def test_borrowed(self):
        log = audit.text("evidence/borrowed.log")
        audit.borrowed(log)
        for bad in (log.replace("RUN gcc exceptions=off", "RUN gcc exceptions=on"),
                    log.replace("PASS SHR-003", "", 1), log.replace("GEN-021", "", 1),
                    log.replace("dense=48", "dense=64", 1), log.replace("dense=32", "dense=40", 1),
                    log.replace("No errors detected.", "1 error detected.", 1), ""):
            with self.assertRaises(ValueError):
                audit.borrowed(bad)

    def test_reject_toolset_substitution(self):
        with self.assertRaises(ValueError):
            audit.lane_matrix([dict(row, toolset="gcc-14") for row in self.lanes])

    def test_each_delegation_once(self):
        log = audit.text("evidence/shared-host.log")
        for bad in (log.replace("frontier.append -> intrusive::append", "frontier.root -> intrusive::root"),
                    log.replace("PASS SHR-003", "FAIL SHR-003\nPASS SHR-003", 1)):
            with self.assertRaises(ValueError):
                audit.shared(bad)

    def test_clang_evidence(self):
        modes = ["exceptions", "no-exceptions"]
        audit.suites(audit.text("evidence/shared-clang.log"), modes, audit.SHARED_PASS)
        truncated = audit.text("evidence/shared-host.log").split("MODE sanitizers")[0]
        with self.assertRaises(ValueError):
            audit.suites(truncated, modes, audit.SHARED_PASS)

    def test_standalone_modes(self):
        for name in ("shared-gen", "shared-top"):
            log = audit.text(f"evidence/{name}.log")
            markers = [line for line in log.split("MODE no-exceptions")[0].splitlines()
                       if line.startswith("PASS ")]
            modes = ["exceptions", "no-exceptions", "sanitizers", "exceptions", "no-exceptions"]
            audit.suites(log, modes, markers)
            with self.assertRaises(ValueError):
                audit.suites(log.replace("No errors detected.", "1 error detected.", 1), modes, markers)

    def test_shared_fingerprints(self):
        log = audit.text("evidence/shared-inputs.sha256")
        audit.shared_inputs(log)
        for bad in (log.split("\n", 1)[1], log + log, log.replace("shared.cpp", "dummy.cpp", 1)):
            with self.assertRaises(ValueError):
                audit.shared_inputs(bad)

    def test_shared(self):
        log = audit.text("evidence/shared-host.log")
        audit.shared(log)
        for bad in (log.replace("PASS SHR-005", "PASS SHR-004", 1),
                    log.replace("PASS wrong publication", "", 1), ""):
            with self.assertRaises(ValueError):
                audit.shared(bad)


if __name__ == "__main__":
    unittest.main()
