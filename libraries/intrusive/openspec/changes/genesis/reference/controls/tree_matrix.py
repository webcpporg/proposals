# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Cross-check the guide, capability probes and actual configured traits."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ALIASES = {"stream": "basic_incremental_tree", "fixed": "basic_dense_tree",
           "history": "basic_mmr", "trie": "basic_sparse_tree"}
TEST = ROOT / "source/test/tree_test.cpp"
PROBE = ROOT / "controls/tree_matrix.cpp"
GUIDE = ROOT / "source/doc/trees.adoc"


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def matrix(guide, test):
    section = guide.split("[#intrusive-tree-matrix]", 1)[1].split("|===", 2)[1]
    cells = [[item.strip().strip("`") for item in line.split("|")[1:]]
             for line in section.strip().splitlines()]
    require(cells[0] == ["Binding", "Append", "Nodes and leaves", "Update ordinal",
                         "Key access", "Single root"], "Unexpected capability columns")
    assertions = re.findall(r"static_assert\(row<(\w+),\s*([a-z,\s]+)>\);", test)
    require(len(cells) == 5 and len(assertions) == 4, "Incomplete matrix")
    output = []
    for (symbol, name), documented, (checked, flags) in zip(
            ALIASES.items(), cells[1:], assertions, strict=True):
        require(name == documented[0] and symbol == checked, f"Wrong row {name}")
        expected = [{"true": "yes", "false": "no"}[flag.strip()] for flag in flags.split(",")]
        require(len(expected) == 5 and expected == documented[1:], f"Wrong methods for {name}")
        output.append(" ".join([name] + [str(int(x == "yes")) for x in expected]))
    return "\n".join(output) + "\n"


def inputs():
    entries = [TEST, PROBE, GUIDE, Path(__file__).resolve()]
    entries.extend(sorted((ROOT / "source/test/support").glob("*_operations.hpp")))
    entries.extend(sorted((ROOT / "source/include").rglob("*.hpp")))
    digest = hashlib.sha256()
    for path in entries:
        digest.update(path.relative_to(ROOT).as_posix().encode() + b"\0")
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def replay(workspace, boost, scratch, expected):
    flags = ["-std=c++23", "-Wall", "-Wextra", "-Werror", "-O0", "-fno-omit-frame-pointer",
             "-fsanitize=address,undefined", "-no-pie", "-I", ROOT / "source/include",
             "-I", workspace / "libs/config/include", "-isystem", boost]
    env = dict(os.environ, ASAN_OPTIONS="halt_on_error=1:detect_leaks=1",
               UBSAN_OPTIONS="halt_on_error=1")
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as work:
        binary = Path(work) / "probe"
        lines = []
        for mode in ("on", "off"):
            extra = (["-fexceptions"] if mode == "on" else
                     ["-fno-exceptions", workspace / "tools/throw_exception.cpp"])
            for path in (TEST, PROBE):
                subprocess.run(["g++", *flags, path, *extra, "-o", binary], check=True)
                run = subprocess.run([binary], env=env, text=True, capture_output=True)
                require(run.returncode == 0 and run.stderr.strip() == "No errors detected.",
                        run.stderr)
                require(run.stdout == (expected if path == PROBE else ""), "Wrong trait output")
                lines.append(f"PASS {path.name} exceptions={mode} ASan UBSan LSan\n")
    return "".join(lines)


def check():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--replay", type=Path, nargs=3, metavar=("PROJECT", "BOOST", "BUILD"))
    args = parser.parse_args()
    expected = matrix(GUIDE.read_text(), TEST.read_text())
    prefix = f"Inputs {inputs()}\n" + expected
    if args.replay:
        scratch = args.replay[2]
        lines = replay(*args.replay, expected)
        version = subprocess.check_output(["g++", "-dumpfullversion"], text=True).strip()
        path = scratch / "tree-matrix.log"
        path.write_text(f"GCC {version}\n" + prefix + lines)
    else:
        path = ROOT / "evidence/tree-matrix.log"
    first, content = path.read_text().split("\n", 1)
    require(re.fullmatch(r"GCC \d+\.\d+(?:\.\d+)?", first), "Missing compiler")
    checks = "".join(f"PASS {path.name} exceptions={mode} ASan UBSan LSan\n"
                     for mode in ("on", "off") for path in (TEST, PROBE))
    require(content == prefix + checks, "Stale or incomplete tree capability evidence")
    print("PASS TRE-003, 4 aliases, 20 method cells, 4 sanitized runs")


if __name__ == "__main__":
    check()
