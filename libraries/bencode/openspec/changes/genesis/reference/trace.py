# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Verify the Bencode reference's acceptance bindings."""
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
LINKS = {
    "B01": "numeric profile contract",
    "B02": "numeric allocation borrowing events",
    "B03": "codecs borrowing interop wire_events",
    "B04": "profile differential output",
    "B05": "pmr views contracts",
    "B06": "profile events cursor",
    "B07": "profile differential output",
    "B08": "profile events",
    "B09": "profile preserve interop",
    "B10": "pmr views",
    "B11": "profile contracts views",
    "B12": "profile events",
    "B13": "profile differential output names",
    "B14": "codecs",
    "B15": "all contracts adapters wire_mapping names",
    "B16": "numeric",
    "B17": "codecs",
    "B18": "matrix_test.py",
    "B19": "mapping wire_mapping",
    "B20": "mapping names odr_units",
    "B21": "mapping wire_mapping",
}
spec = (HERE.parent / "specs/bencode/spec.md").read_text()
feature = (HERE / "source/test/bencode.feature").read_text()
test_root = HERE / "source/test"
jam = (test_root / "Jamfile").read_text()
bindings = dict(re.findall(r"^webcpp\.(?:compile-fail|compile|run) (\w+) : ([^:;]+)", jam, re.M))
if any(not (test_root / f).is_file() for files in bindings.values() for f in files.split()):
    sys.exit("A registered test source is missing.")
for file in test_root.rglob("*.cpp"):
    if file.relative_to(test_root).as_posix() not in jam:
        sys.exit(f"Test missing from Jamfile: {file.name}")
examples = HERE / "source/example"
for file in examples.glob("*.cpp"):
    if file.name not in (examples / "Jamfile").read_text() or not file.with_suffix(".expected").is_file():
        sys.exit(f"Example missing a transcript or B2 target: {file.name}")
cases = re.findall(
    r"^#### Scenario: (B\d+) (.+)\n\n- \*\*GIVEN\*\* (.+)\n- \*\*WHEN\*\* (.+)\n- \*\*THEN\*\* (.+)",
    spec, re.M)
if [case[0] for case in cases] != list(LINKS) or feature.count("Scenario:") != len(LINKS):
    sys.exit("Refresh reference scenario identifiers.")
for code, title, given, when, then in cases:
    steps = f"  @{code}\n  Scenario: {title}\n    Given {given}\n    When {when}\n    Then {then}\n"
    if steps not in feature:
        sys.exit(f"Different wording for {code}")
    for test in LINKS[code].split():
        if test == "matrix_test.py":
            subprocess.run([sys.executable, "-B", str(HERE / test)], check=True)
        elif test not in bindings:
            sys.exit(f"Missing test binding for {code} in {test}")
    print(code, title, "->", LINKS[code])
