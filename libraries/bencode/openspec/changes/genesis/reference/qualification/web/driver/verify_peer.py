#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Verify installed codec files against the published WebTorrent browser source map."""

import argparse
import hashlib
import json
from pathlib import Path
import tarfile

WEBTORRENT = "0d4457087237cd9fed0bd5b6db9c0b85e91b4fe037d4c5b007f4066bee595950"
PARSE_TORRENT = "3cef6dbbd455fc25f2074a3753bde938e2104ca2d84300e8e11c9de338fd3016"
BROWSER_MAP = "package/dist/webtorrent.min.js.map"
ROOT = Path(__file__).resolve().parent


def read_member(path, digest, name):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Archive checksum mismatch for {path}")
    with tarfile.open(path) as archive:
        return archive.extractfile(name).read()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("webtorrent", type=Path, help="webtorrent-3.0.21.tgz")
    parser.add_argument("parse_torrent", type=Path, help="parse-torrent-11.0.24.tgz")
    args = parser.parse_args()
    mapping = json.loads(read_member(args.webtorrent, WEBTORRENT, BROWSER_MAP))
    expected = {"parse-torrent/index.js": read_member(args.parse_torrent, PARSE_TORRENT,
                                                     "package/index.js")}
    for package in ("bencode", "uint8-util"):
        folder = ROOT / "node_modules" / package
        for name in mapping["sources"]:
            marker = f"/node_modules/{package}/"
            if marker in name:
                subpath = name.split(marker)[1]
                expected[f"{package}/{subpath}"] = (folder / subpath).read_bytes()

    if len(expected) != 8:
        raise ValueError("Expected the torrent parser, five codec files and two byte utilities")
    entries = dict(zip(mapping["sources"], mapping["sourcesContent"], strict=True))
    for name, source in sorted(expected.items()):
        if entries["webpack://webtorrent/./node_modules/" + name].encode() != source:
            raise ValueError(f"WebTorrent source mismatch for {name}")
        print(hashlib.sha256(source).hexdigest(), name)


if __name__ == "__main__":
    main()
