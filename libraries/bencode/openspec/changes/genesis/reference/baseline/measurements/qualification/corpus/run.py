# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Replay pinned metadata through the local Bencode readers."""

import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
from urllib.request import urlopen


def read_metadata(row, cache, fetch):
    url = row["url"]
    size = int(row["bytes"])
    if not url.startswith("https://") or not url.endswith(".torrent"):
        raise ValueError(f"Expected a public metadata URL for {row['case']}")
    path = cache / (row["sha256"] + ".torrent")
    local = path.is_file()
    if local:
        with path.open("rb") as source:
            data = source.read(size + 1)
    elif fetch:
        with urlopen(url, timeout=45) as source:
            data = source.read(size + 1)
    else:
        raise FileNotFoundError(f"Missing {path}. Supply the pinned metadata or use --fetch")
    if len(data) != size or hashlib.sha256(data).hexdigest() != row["sha256"]:
        raise ValueError(f"Metadata changed for {row['case']}")
    if not local:
        path.write_bytes(data)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reader", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--fetch", action="store_true", help="download missing .torrent files")
    args = parser.parse_args()
    args.cache.mkdir(exist_ok=True, parents=True)
    with Path(__file__).with_name("results.csv").open(encoding="utf-8", newline="") as source:
        rows = csv.DictReader(source)
        seen = set()
        totals = {}
        for row in rows:
            name = row["case"]
            if row["sha256"] in seen:
                raise ValueError(f"Duplicate input for {name}")
            seen.add(row["sha256"])
            data = read_metadata(row, args.cache, args.fetch)
            result = subprocess.run([args.reader.resolve()], input=data, stdout=subprocess.PIPE)
            expected = [row[key] for key in rows.fieldnames[rows.fieldnames.index("status"):]]
            got = result.stdout.decode("ascii").rstrip("\n").split(",")
            if result.returncode or got != expected:
                raise ValueError(f"{name}: exit {result.returncode}, expected {expected}, got {got}")
            key = (row["source"], row["status"])
            totals[key] = totals.get(key, 0) + 1
    if not seen:
        raise ValueError("No inputs in the manifest")
    for (source, status), count in sorted(totals.items()):
        print(source, status, count)


if __name__ == "__main__":
    main()
