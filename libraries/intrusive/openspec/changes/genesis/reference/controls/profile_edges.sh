#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build one consumer, then compare its ordered output with an independent oracle.
set -euo pipefail
project=$(realpath "$1")
boost_include=$(realpath "$2")
mkdir -p "$3"
output=$(realpath "$3")
cd "$(dirname "$0")/.."
sha256sum controls/profile_edges.cpp controls/profile_edges.sh
compiler=${CXX:-g++}
"$compiler" --version | sed -n '1p'

python3 -B - > "$output/expected" <<'PY'
import hashlib
import runpy

nodes = runpy.run_path("source/test/interop/mls.py")["nodes"]
for reason, samples in [
        ("incomplete extension", ["00", "0100"]),
        ("optional or node discriminant", ["0102", "020102"]),
        ("noncanonical length", ["400100"]),
        ("reserved length", ["c0"]),
        ("truncated field", ["020101", "0400"])]:
    for wire in samples:
        try:
            nodes(wire)
        except ValueError as error:
            if str(error) == reason:
                continue
        raise SystemExit("wrong reader outcome for " + wire)


def sha(data):
    return hashlib.sha256(data).digest()


# Check siblings by copying the padded row before reducing it.
def reduce_row(values, target=None):
    changed = False
    while len(values) > 1:
        changed |= any(a == b for a, b in zip(values[::2], values[1::2]))
        if len(values) % 2:
            values = [*values, values[-1]]
        if target is not None:
            print("sibling", values[target ^ 1].hex())
            target //= 2
        values = [sha(sha(a + b)) for a, b in zip(values[::2], values[1::2])]
    return values[0].hex(), int(changed)


for repeat in (False, True):
    ids = []
    for count in range(1, 66):
        number = count - 1 if repeat and count % 6 == 0 else count
        ids.append(number.to_bytes(32, "little"))
        print("prefix", *reduce_row(ids))
for target in range(5):
    reduce_row(ids[:5], target)

data = bytes(i % 251 for i in range(32769))
level = [sha(data[i:i + 16384]) for i in range(0, len(data), 16384)] + [bytes(32)]
for digest in level:
    print("block", digest.hex())
print("file", sha(sha(level[0] + level[1]) + sha(level[2] + level[3])).hex())


def pair(left, right):
    return hashlib.new("sha512_256", left + right).digest()


leaves = [sha(bytes([i])) for i in range(6)]
pairs = [pair(*leaves[i:i + 2]) for i in range(0, 6, 2)]
for root in (pair(*pairs[:2]), pairs[2]):
    print("peak", root.hex())
# Targets 5, 1 and 0 consume leaf 4, then the parent of leaves 2 and 3.
for digest in (leaves[4], pairs[1]):
    print("auxiliary", digest.hex())


def amount(total):
    return total.to_bytes(8, "big")


def branch(left, right, version):
    a, x = left
    b, y = right
    raw = a + amount(x) + b + amount(y) if version else a + b + amount(x + y)
    return sha(raw), x + y


empty = [(sha(amount(0)), 0)]
for height in range(256):
    empty.append(branch(empty[-1], empty[-1], False))
left = sha(b"left" + amount(3)), 3
right = sha(b"right" + amount(5)), 5
for version in (0, 1, 0):
    for bit in (0, 7, 8, 255):
        # An integer key at depth d uses bit d from the low end.
        entries = {0: left, 1 << bit: right}
        for depth in range(255, -1, -1):
            parents = {i % (1 << depth) for i in entries}
            zero = empty[255 - depth]
            entries = {i: branch(entries.get(i, zero), entries.get(i + (1 << depth), zero),
                                  version) for i in parents}
        print("both", entries[0][0].hex())
        survivor = left
        for zero in empty[:256]:
            survivor = branch(survivor, zero, version)
        print("survivor", survivor[0].hex())
PY

echo "Checked eight MLS diagnostics"
test "$(wc -l < "$output/expected")" -eq 178
echo "Oracle records 178"
sha256sum "$output/expected" | awk '{print "Expected transcript SHA-256", $1}'
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -isystem "$boost_include"
       -Isource/include -Isource/example -I"$project/libs/hash/include"
       -I"$project/libs/secure/include" -I"$project/libs/config/include")
for mode in -fexceptions -fno-exceptions; do
    support=()
    if [[ $mode == -fno-exceptions ]]; then
        support=("$project/tools/throw_exception.cpp")
    fi
    "$compiler" "${flags[@]}" "$mode" controls/profile_edges.cpp "${support[@]}" -o "$output/edges"
    "$output/edges" > "$output/actual"
    diff -u "$output/expected" "$output/actual"
    sha256sum "$output/actual" | awk '{print "Observed transcript SHA-256", $1}'
    echo "PASS profile_edges $mode"
done
