# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check the OpenSpec-to-Gherkin wording and bindings, then test B18 reporting."""

from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
TEST = HERE / "source/test"
LINKS = {
    "B01": "contract unit_dom",
    "B02": "unit_dom contract",
    "B03": "contract unit_conversion_codecs",
    "B04": "unit_events unit_dom contract",
    "B05": "contract unit_views",
    "B06": "contract interop unit_events",
    "B07": "contract unit_events",
    "B08": "unit_events",
    "B09": "unit_views contract negative_views_temporary negative_views_owner",
    "B10": "unit_dom_allocator unit_parse unit_allocation",
    "B11": "unit_events unit_write contract",
    "B12": "compile_dom compile_views unit_dom negative_dom_keys",
    "B13": "property unit_write unit_write_views",
    "B14": "unit_write unit_write_events",
    "B15": "compile_conversion unit_conversion negative_conversion_bool negative_conversion_borrow",
    "B16": "unit_foundation unit_events",
    "B17": "unit_conversion_codecs",
    "B18": "matrix_test.py",
}

spec = (HERE.parent / "specs/bencode/spec.md").read_text()
feature = (TEST / "acceptance/bencode.feature").read_text()
jam = (TEST / "Jamfile").read_text()
bound = dict(re.findall(r"^webcpp\.(?:compile-fail|compile|run) (\w+) : ([^:;]+)", jam, re.M))
scenarios = re.findall(
    r"^#### Scenario: (B\d+) (.+)\n\n- \*\*GIVEN\*\* (.+)\n- \*\*WHEN\*\* (.+)\n- \*\*THEN\*\* (.+)",
    spec, re.M)
if [row[0] for row in scenarios] != list(LINKS) or feature.count("Scenario:") != len(LINKS):
    raise SystemExit("Scenario identifiers changed. Update the bindings.")
for code, title, given, when, then in scenarios:
    expected = f"  @{code}\n  Scenario: {title}\n    Given {given}\n    When {when}\n    Then {then}\n"
    if expected not in feature:
        raise SystemExit(f"{code} has different steps in OpenSpec and Gherkin.")
    if code == "B18":
        subprocess.run([sys.executable, "-B", str(HERE / LINKS[code])], check=True)
        print(code, title, "->", LINKS[code])
        continue
    for name in LINKS[code].split():
        if name not in bound or any(not (TEST / file).is_file() for file in bound[name].split()):
            raise SystemExit(f"{code} has no executable binding for {name}.")
    print(code, title, "->", LINKS[code])
for source in TEST.rglob("*.cpp"):
    if "external" not in source.parts and source.relative_to(TEST).as_posix() not in jam:
        raise SystemExit(f"Missing b2 registration for {source.name}")
for number in range(1, 17):
    files = list((HERE / "source/example").glob(f"{number:02d}_*.cpp"))
    if len(files) != 1 or not files[0].with_suffix(".expected").is_file():
        raise SystemExit(f"Missing example or output for case {number}")
