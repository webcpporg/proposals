# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Produce checked V0 input for the compact-path measurement executable."""

from hashlib import sha256
import json
from pathlib import Path
import sys


def integer_key(text):
    return int.from_bytes(bytes.fromhex(text), "little")


def main(path):
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != "2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb":
        raise ValueError("unexpected Taproot Assets fixture")
    source = json.loads(raw)
    case, = source["valid_test_cases"]
    entries = {item["key"]: item["node"] for item in source["all_tree_leaves"]}
    order = case["inserted_leaves"]
    if len(order) != 10000 or len(set(order)) != 10000 or len(entries) != 10000:
        raise ValueError("unexpected key set")
    print(len(order), case["root_hash"], int(case["root_sum"]))
    for address in order:
        node = entries[address]
        print(address, node["value"] or "-", int(node["sum"]))
    for proof in case["inclusion_proofs"]:
        print(proof["proof_key"], proof["compressed_proof"])
    # Count independently how many keys share the longest matching prefix.
    # A unique match puts the divergence in a terminal edge.
    numbers = [integer_key(k) for k in order]
    for proof in case["exclusion_proofs"]:
        address = integer_key(proof["proof_key"])
        common = [((address ^ item) & -(address ^ item)).bit_length() - 1 for item in numbers]
        if min(common) < 0:
            raise ValueError("exclusion key is present")
        longest = max(common)
        print(proof["proof_key"], proof["compressed_proof"],
              255 - longest if common.count(longest) == 1 else 0)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
