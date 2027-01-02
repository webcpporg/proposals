# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Verify actual compiler dependencies for each independent algorithm header."""
import argparse
from pathlib import Path
import shlex
import subprocess

INCLUDE = Path(__file__).resolve().parents[1] / "source/include"
ROOT = INCLUDE / "webcpp/intrusive"
SUPPORT = {"config.hpp", "error.hpp", "geometry.hpp", "frontier_buffer.hpp",
           "frontier_traits.hpp", "trees/operations.hpp", "trees/slots.hpp",
           "trees/concepts/mutation.hpp", "trees/concepts/key.hpp", "trees/concepts/traversal.hpp"}


def check(header, args):
    include_name = header.relative_to(INCLUDE).as_posix()
    command = [args.compiler, "-x", "c++", "-std=c++23", "-fno-exceptions",
               "-I", INCLUDE, "-I", args.project / "libs/config/include",
               "-isystem", args.boost, "-M", "-MT", "probe", "-"]
    text = subprocess.check_output(command, input=f"#include <{include_name}>\n", text=True)
    files = shlex.split(text.replace(chr(92) + "\n", " "))[1:]
    families = set()
    for item in files:
        name = Path(item).as_posix()
        if any(part in name for part in ("/boost/intrusive/", "/webcpp/hash/",
                                         "/webcpp/crypto/", "/webcpp/container/",
                                         "/webcpp/hash.hpp", "/webcpp/container.hpp",
                                         "/webcpp/crypto.hpp", "/webcpp/intrusive.hpp")):
            raise ValueError((include_name, name))
        if "/webcpp/intrusive/" in name:
            path = name.rsplit("/webcpp/intrusive/", 1)[1]
            if path.startswith("algorithm/"):
                families.add(path)
            elif path not in SUPPORT and path != "algorithm.hpp":
                raise ValueError((include_name, path))
            elif path == "algorithm.hpp" and path != header.name:
                raise ValueError((include_name, "reverse umbrella dependency"))
    return families


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("boost", type=Path)
    parser.add_argument("--compiler", default="g++")
    args = parser.parse_args()
    paths = sorted((ROOT / "algorithm").glob("*.hpp"))
    names = {path.relative_to(ROOT).as_posix() for path in paths}
    if not names or check(ROOT / "algorithm.hpp", args) != names:
        raise ValueError("Algorithm umbrella is incomplete")
    print("PASS algorithm.hpp includes all", len(names), "algorithm headers")
    for path in paths:
        imports = check(path, args)
        key = path.relative_to(ROOT).as_posix()
        if key not in imports or not imports <= names:
            raise ValueError(key)
        if path.name in ("append.hpp", "root.hpp") and imports != {key}:
            raise ValueError((key, imports))
        print("PASS", key, "other algorithms", sorted(imports - {key}))


if __name__ == "__main__":
    main()
