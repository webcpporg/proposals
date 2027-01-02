# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Protect the trie experiment against incomplete evidence."""

import tempfile
import unittest
from pathlib import Path

import tries


class Checks(unittest.TestCase):
    def test_cases(self):
        rows = tries.cases()
        tries.check_cases(rows)
        for invalid in (rows[1:], rows + rows[:1], [dict(rows[0], target="unknown"), *rows[1:]]):
            with self.assertRaises(ValueError):
                tries.check_cases(invalid)

    def test_lane(self):
        complete = tries.verify.rows(tries.LOG / "lanes.csv")
        tries.debug(complete)
        for invalid in ([], complete[:-1], complete + complete[:1],
                        [dict(complete[0], result="fail"), *complete[1:]]):
            with self.assertRaises(ValueError):
                tries.debug(invalid)

    def test_measurement(self):
        ref = tries.verify.rows(tries.LOG / "compact-gcc.csv")
        sample = tries.verify.rows(tries.LOG / "compact-wasm-node.csv")
        tries.replay(ref, sample)
        for invalid in (sample[:-1], sample[:-1] + sample[:1],
                        [dict(sample[0], checksum="0"), *sample[1:]],
                        [dict(sample[0], median_ns="nan"), *sample[1:]],
                        [dict(sample[0], p95_ns="inf"), *sample[1:]]):
            with self.assertRaises(ValueError):
                tries.replay(ref, invalid)

    def test_succinct_replay(self):
        for name in ("succinct-bench.csv", "succinct-wasm.csv"):
            original = tries.verify.rows(tries.LOG / name)
            fresh = [dict(row) for row in reversed(original)]
            fresh[0]["median_ns"] = "0.01"
            tries.check_succinct(original, fresh)
            for bad in (fresh[1:], fresh + fresh[:1], fresh[1:] + fresh[1:2]):
                with self.assertRaises(ValueError):
                    tries.check_succinct(original, bad)
            for key, wrong in (("units", "-1"), ("scratch_bytes", "-1"), ("extent", "0"),
                               ("samples", "20"), ("throughput_per_s", "nan"),
                               ("median_ns", "inf"), ("p95_ns", "0")):
                with self.assertRaises(ValueError):
                    tries.check_succinct(original, [dict(fresh[0], **{key: wrong}), *fresh[1:]])

    def test_wasi_dictionary_plan(self):
        source = tries.LOG / "dictionary-node-emscripten.csv"
        lines = source.read_text().splitlines()
        with tempfile.TemporaryDirectory() as folder:
            for target in ("wasip2", "wasip3"):
                candidate = Path(folder) / f"dictionary-{target}.csv"
                candidate.write_bytes(source.read_bytes())
                self.assertEqual(len(tries.dictionary_check.read_rows(candidate, target)), 56)
                for invalid in (lines[:-1], [s.replace("66f02818", "00f02818") for s in lines],
                                [s.replace(",19999,", ",20000,") for s in lines]):
                    candidate.write_text("\n".join(invalid) + "\n")
                    with self.assertRaises(ValueError):
                        tries.dictionary_check.read_rows(candidate, target)

    def test_probes(self):
        data = tries.LOG / "tries-final"
        for compiler in ("gcc", "clang"):
            times = tries.verify.rows(data / f"compact-samples-{compiler}.csv")
            symbols = tries.verify.rows(data / f"compact-codegen-{compiler}.csv")
            tries.check_probes(times, symbols)
            for edited in (times[:-1], times[1:] + times[-1:],
                           [dict(times[0], check="invalid"), *times[1:]]):
                with self.assertRaises(ValueError):
                    tries.check_probes(edited, symbols)
            for key in ("cpu_median_ns", "p95_ns", "bytes"):
                with self.assertRaises(ValueError):
                    tries.check_probes(times, [dict(symbols[0], **{key: "0"}), *symbols[1:]])

    def test_static_budget(self):
        data = tries.verify.rows(tries.LOG / "tries-final/static-budget.csv")
        tries.check_budget(data)
        for change in (data[1:], data[:-1], data[1:] + data[1:2],
                       [data[0], dict(data[1], initializer_sections="1"), *data[2:]]):
            with self.assertRaises(ValueError):
                tries.check_budget(change)

    def test_source(self):
        manifest = (tries.LOG / "tries-build.sha256").read_text()
        tries.snapshot(manifest)
        with self.assertRaises(ValueError):
            tries.snapshot("0" * 64 + manifest[64:])
        with self.assertRaises(ValueError):
            tries.snapshot(manifest + manifest)


if __name__ == "__main__":
    unittest.main()
