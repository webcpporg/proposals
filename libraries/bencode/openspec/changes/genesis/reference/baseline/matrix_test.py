# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""B18. Observing one build never qualifies another target or exception mode."""

from types import SimpleNamespace
import unittest

import matrix


class QualificationTest(unittest.TestCase):
    def test_native_only(self):
        passed = {name: "pass" for name in matrix.expected("native")}
        rows = matrix.summarize({("native", "on"): passed})
        self.assertEqual(len(rows), 8)
        self.assertEqual(rows["native", "on"], ("pass", 83, 83))
        for pair, (outcome, count, _) in rows.items():
            if pair != ("native", "on"):
                self.assertEqual((outcome, count), ("unverified", 0))

    def test_partial_and_failing_builds(self):
        passed = {name: "pass" for name in matrix.expected("wasip2")}
        self.assertNotIn("bencode/unit_allocation", passed)
        key = "wasip2", "off"
        self.assertEqual(matrix.summarize({key: passed})[key], ("pass", 82, 82))
        del passed["bencode/contract"]
        self.assertEqual(matrix.summarize({key: passed})[key], ("unverified", 81, 82))
        passed["bencode/interop"] = "failed to run"
        self.assertEqual(matrix.summarize({key: passed})[key], ("fail", 80, 82))

    def test_separate_builds(self):
        def inputs(target, file):
            builds = [SimpleNamespace(directory="debug", kind="pass"),
                      SimpleNamespace(directory="debug/exception-handling-off", kind="fail")]
            row = SimpleNamespace(library="bencode", id="bencode/contract", builds=builds)
            return SimpleNamespace(toolset="gcc-14", rows={row.id: row}, outside=[])

        lanes = SimpleNamespace(read_lane=inputs, target_of=lambda name: "native")
        files = [("native", "native.xml")]
        observed = matrix.collect(lanes, files)
        self.assertEqual(observed["native", "on"], {"bencode/contract": "pass"})
        self.assertEqual(observed["native", "off"], {"bencode/contract": "fail"})
        with self.assertRaises(ValueError):
            matrix.collect(lanes, files * 2)
        with self.assertRaises(ValueError):
            matrix.collect(lanes, [("wasip3", "native.xml")])

    def test_unrecognized_identity(self):
        with self.assertRaises(ValueError):
            matrix.summarize({("browser", "on"): {}})
        with self.assertRaises(ValueError):
            matrix.summarize({("emscripten", "on"): {"bencode/other": "pass"}})


if __name__ == "__main__":
    unittest.main()
