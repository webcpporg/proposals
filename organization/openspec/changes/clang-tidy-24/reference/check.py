#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Exercise two clang-tidy rules with the superproject's own configuration."""

import argparse
from pathlib import Path
import re
import subprocess


def check(project: Path, analyser: Path) -> None:
    source = Path(__file__).with_name("probe.cpp").resolve()
    config = project.resolve() / ".clang-tidy"
    command = [str(analyser.resolve()), f"--config-file={config}", str(source), "--",
               "-std=c++23", "-Wall", "-Wextra", "-Werror"]
    cases = [("", ""), ("IMPLICIT_CONVERSION", "misc-explicit-constructor"),
             ("EXTRA_PARENTHESES", "readability-redundant-parentheses")]
    for mode in ["-fexceptions", "-fno-exceptions"]:
        for macro, rule in cases:
            flags = [mode] + (["-D" + macro] if macro else [])
            result = subprocess.run(command + flags, text=True, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, check=False)
            found = [line for line in result.stdout.splitlines()
                     if re.search(r"(?:^|: )(?:warning|(?:fatal )?error):", line)]
            if rule:
                valid = (result.returncode == 1 and len(found) == 1 and
                         "probe.cpp:" in found[0] and ": error: " in found[0] and
                         found[0].endswith(f"[{rule},-warnings-as-errors]"))
            else:
                valid = result.returncode == 0 and not found
            if not valid:
                raise SystemExit(f"{mode} expected {rule or 'clean'}\n{result.stdout}")
            print(f"PASS {mode} {rule or 'clean'}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("analyser", type=Path)
    options = parser.parse_args()
    check(options.project, options.analyser)
