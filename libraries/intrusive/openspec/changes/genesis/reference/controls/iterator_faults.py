# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)


"""Check that real unit tests notice four local regressions. No source edits."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "source/include"
# Test name, header stem, change, required failure text.
CASES = (
    ("linked", "linked_tree", "order_ == other_pos.order_;", "true;",
     "tree.begin() != tree.walk(inorder).begin()"),
    ("graph", "graph", "    using iterator_interface::operator->;",
     "    std::size_t operator[](difference_type distance) const {"
     "return *(*this + distance) + static_cast<std::size_t>(distance < 0);}"
     "    using iterator_interface::operator->;",
     "cursor[-1] == 2"),
    ("cursor", "cursor", "if (!pending_parent()) {\n            return error::invalid_state;",
     "if (!pending_parent()) {\n            return error::stale;", "walk.resume(3, 7, 0)"),
    ("geometry", "geometry", "if (!common_id) {\n            return {};",
     "if (!common_id) {\n            return 0;", "!invalid.distance(0, 0)"),
)


def run(test, overlay):
    web = Path(os.environ["WEBROOT"])
    program = overlay / "check"
    args = ["g++", "-std=c++23", "-O0", "-Wall", "-Wextra", "-Werror",
            "-fno-exceptions", "-fno-rtti", "-I", overlay, "-I", INCLUDE,
            "-isystem", os.environ["BOOST_INCLUDE"], "-I", web / "libs/config/include",
            ROOT / f"source/test/{test}_test.cpp", web / "tools/throw_exception.cpp",
            "-o", program]
    subprocess.run(args, check=True)
    return subprocess.run([program], timeout=30, capture_output=True, text=True)


def main():
    for test, header, old, new, assertion in CASES:
        with TemporaryDirectory() as directory:
            work = Path(directory)
            path = Path(f"webcpp/intrusive/{header}.hpp")
            source = (INCLUDE / path).read_text()
            if source.count(old) != 1:
                raise ValueError(f"Review fault location in {path}")
            run(test, work).check_returncode()
            (work / path).parent.mkdir(parents=True)
            (work / path).write_text(source.replace(old, new))
            result = run(test, work)
            if result.returncode <= 0 or assertion not in result.stderr:
                raise ValueError(f"Fault not detected by the intended assertion in {test}")
            print(test, "control passed, detected", assertion, "exit", result.returncode, flush=True)


if __name__ == "__main__":
    main()
