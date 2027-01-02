# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Compile the forest test and reject two changes to its conversion semantics."""

import argparse
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

SOURCE = Path(__file__).resolve().parents[1] / "source"
TEST = SOURCE / "test/algorithm_forest.cpp"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", nargs=argparse.REMAINDER, help="compiler and target options")
    args = parser.parse_args()
    if not args.compiler:
        parser.error("supply a C++ compiler")
    base = TEST.read_text()
    options = ["-std=c++23", "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fsyntax-only",
               "-I" + str(TEST.parent), "-I" + str(SOURCE / "include"),
               "-I" + str(Path(os.environ["WEBROOT"]) / "libs/config/include"),
               "-isystem", os.environ["BOOST_INCLUDE"]]
    subprocess.run([*args.compiler, *options, TEST], check=True)
    print(args.compiler[0], "original compiled")
    with TemporaryDirectory() as temp:
        unit = Path(temp) / TEST.name
        for qualifier in ("const&", "&&"):
            line = "explicit(false) constexpr operator std::optional<commitment>() " + qualifier
            if base.count(line) != 1:
                raise ValueError(f"Review conversion declaration {line}")
            unit.write_text(base.replace(line, line.replace("explicit(false)", "explicit")))
            trial = subprocess.run([*args.compiler, *options, unit], text=True,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   env={**os.environ, "LC_ALL": "C"})
            errors = [s for s in trial.stdout.splitlines() if "error:" in s]
            if (trial.returncode != 1 or len(errors) != 1
                    or "static assertion failed" not in errors[0] or TEST.name not in errors[0]):
                raise RuntimeError(f"Expected one failed assertion for {qualifier}\n{trial.stdout}")
            print(args.compiler[0], qualifier, "mutation rejected by static assertion")


if __name__ == "__main__":
    main()
