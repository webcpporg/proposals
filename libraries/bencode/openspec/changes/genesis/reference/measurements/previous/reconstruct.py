# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Reconstruct and verify the two source trees for the reader comparison."""

import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
TREE = "libraries/bencode/openspec/changes/genesis/reference/source"
REVISION = "34c7d63317c6de93e1f90373719d874d18e9c6a9"
DRIVERS = {
    "bench/build.sh": "a68899319f615d7afd24300618b5a3f735d2b3c5bbb418361741e9f665beb5d1",
    "bench/webcpp.cpp": "27005d6a6b39f28a699c3921012c86c110cdb051b4343949b157e09982b77e62",
    "bench/heap.cpp": "3b6cbc483736481f0885ed4ba27e3110261458bc09457561103e3e09a070643e",
    "bench/compare_versions.py": "767f9b08912ef7af630352461698313d7a457a1880755cad3a665923a11296b9",
}


def original(path, archive):
    if archive is not None:
        return (archive / path).read_bytes()
    try:
        return subprocess.check_output(["git", "show", f"{REVISION}:{TREE}/{path}"], cwd=HERE)
    except subprocess.CalledProcessError:
        raise SystemExit(f"Cannot read {path} at {REVISION}. Supply its source directory with --source.") from None


def verify(root, expected):
    files = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()}
    if files != expected.keys():
        raise SystemExit(f"Unexpected file set in {root}: {files ^ expected.keys()}")
    for path, digest in expected.items():
        if sha256((root / path).read_bytes()).hexdigest() != digest:
            raise SystemExit(f"SHA-256 mismatch for {root / path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="new directory for before/ and after/")
    parser.add_argument("--source", type=Path, help="exported source directory from the pinned commit")
    args = parser.parse_args()
    root = args.directory.absolute()
    before, after = root / "before", root / "after"
    old, new = DRIVERS.copy(), DRIVERS.copy()
    with (HERE.parent / "cpu/sources.csv").open(newline="") as stream:
        for row in csv.DictReader(stream):
            path = row["path"]
            if path in new or Path(path).is_absolute() or ".." in Path(path).parts:
                raise SystemExit(f"Invalid manifest entry: {path}")
            old[path], new[path] = row["before_sha256"], row["after_sha256"]

    root.mkdir(parents=True)
    for path in new:
        target = after / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(original(path, args.source))
    verify(after, new)
    shutil.copytree(after, before)
    # Keep git apply relative to this copy even inside another working tree.
    subprocess.run(["git", "apply", "--whitespace=error", str(HERE / "before.patch")],
                   cwd=before, env=dict(os.environ, GIT_CEILING_DIRECTORIES=str(root.resolve())), check=True)
    verify(before, old)
    print(f"Verified {len(old)} files per tree in {root}")


if __name__ == "__main__":
    main()
