#!/usr/bin/env python3
# SPDX-License-Identifier: BSL-1.0
# Distributed under the Boost Software License, Version 1.0.
# See LICENSE_1_0.txt or https://www.boost.org/LICENSE_1_0.txt.

"""Run GCC C++20 syntax checks; never compile a consensus implementation.

Every negative test must fail AND contain the intended constraint/diagnostic.
An unrelated compiler failure is therefore a failed test, not a successful one.
"""

import argparse
import json
import os
import pathlib
import subprocess
import sys


NEGATIVE_CASES = [
    ("01_txid_as_block_hash.cpp", ["constraints not satisfied", "block_hash_type"]),
    ("02_backend_mismatch.cpp", ["constraints not satisfied", "same_backend_family"]),
    ("03_parsed_as_checked.cpp", ["constraints not satisfied", "structure_checked_transaction_type"]),
    ("04_private_evidence_constructor.cpp", ["is private within this context", "structure_checked_transaction"]),
    ("05_network_mismatch.cpp", ["constraints not satisfied", "same_network"]),
    ("06_money_out_of_range.cpp", ["static assertion failed", "[bitcoin.money.lower_bound]", "[bitcoin.money.upper_bound]"]),
    ("07_wrong_header_extent.cpp", ["constraints not satisfied", "header_extent_80"]),
    ("08_denied_script_capability.cpp", ["constraints not satisfied", "script_verification_backend"]),
    ("09_script_sig_as_script_pubkey.cpp", ["constraints not satisfied", "script_pubkey_type"]),
    ("10_integer_as_money.cpp", ["constraints not satisfied", "money_type"]),
    ("11_unknown_backend.cpp", ["static assertion failed", "[bitcoin.backend.recognized]"]),
    ("12_forged_structural_evidence.cpp", ["constraints not satisfied", "structure_checked_transaction_type"]),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++", help="GCC C++ compiler executable")
    args = parser.parse_args()
    root = pathlib.Path(__file__).resolve().parent
    diagnostic_directory = root / "diagnostics"
    diagnostic_directory.mkdir(exist_ok=True)
    compiler_environment = dict(os.environ)
    compiler_environment["LC_ALL"] = "C"

    version = subprocess.run(
        [args.compiler, "--version"], capture_output=True, text=True,
        timeout=10, check=True, env=compiler_environment,
    ).stdout.splitlines()[0]
    flags = [
        "-std=c++20", "-fsyntax-only", "-Wall", "-Wextra", "-pedantic-errors",
        "-fconcepts-diagnostics-depth=3", "-fdiagnostics-color=never", "-I", str(root),
    ]
    cases = [(root / "compile_positive.cpp", [], True)]
    cases.extend((root / "negative" / name, required, False)
                 for name, required in NEGATIVE_CASES)
    results = []

    for path, required, should_compile in cases:
        command = [args.compiler, *flags, str(path)]
        execution = subprocess.run(
            command, capture_output=True, text=True, timeout=30, check=False,
            env=compiler_environment,
        )
        diagnostic = (execution.stdout + execution.stderr).replace(str(root), ".")
        missing = [token for token in required if token not in diagnostic]
        passed = ((execution.returncode == 0) if should_compile
                  else (execution.returncode != 0 and not missing))
        log_path = diagnostic_directory / (path.stem + ".txt")
        log_path.write_text(diagnostic, encoding="utf-8")
        result = {
            "file": str(path.relative_to(root)),
            "expected": "accept" if should_compile else "reject",
            "exit_code": execution.returncode,
            "required_diagnostic_tokens": required,
            "missing_diagnostic_tokens": missing,
            "diagnostic_file": str(log_path.relative_to(root)),
            "passed": passed,
        }
        results.append(result)
        print(f"{'PASS' if passed else 'FAIL'} {result['file']}")
        if not passed:
            print(diagnostic)

    report = {
        "scope": "C++20 syntax-only type-contract prototype; no linking or runtime validation",
        "compiler": version,
        "diagnostic_locale": "C",
        "flags": [x.replace(str(root), ".") for x in flags],
        "positive_cases": 1,
        "negative_cases": len(NEGATIVE_CASES),
        "all_passed": all(result["passed"] for result in results),
        "results": results,
    }
    (root / "verification_report.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8",
    )
    print(f"Compiler: {version}")
    print(f"Passed: {sum(result['passed'] for result in results)}/{len(results)}")
    return 0 if report["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
