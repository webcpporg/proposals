# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check BranchV1 with an independent logical map and the pinned Taproot Assets inputs."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import shlex
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parents[1] / "source"
SNAPSHOT = "3472f9e31d2b5d3c3007b8580582fa7a805c9075"
CORPUS = "testdata/mssmt_tree_proofs.json"
DIGESTS = {
    "node.go": "44b4c0d6292115e27d99e194fcf5cf696d59d16b81fc50697c8b63af4700baf7",
    "tree.go": "4d1a78b296656d8cfd894fe040afc60243021ce0b72827a3773741ca247cb0c7",
    "proof.go": "b4430a473a1dc9afe34fd53d6b336e21822174c08ead285e4c3f822d2ec69e12",
    "encoding.go": "0e5700571221bd726d50d3a17234353e2d25053cfea4531ce3747b9031d9d7dd",
    "branch_v1_test.go": "606f65b43adbbcdddeed99362deee19408d521f6e9a8283aea7d8d8fc70a8d0f",
    "branch_v1_tree_test.go": "8e7608d3eedcf16d1e5f05e9b7b25b3ca96e18ea85c2e9ad91a8a8803debac3b",
    CORPUS: "2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb",
}
MAX = (1 << 64) - 1
FLAGS = ("-std=c++23", "-O2", "-DNDEBUG", "-fno-exceptions", "-Wall", "-Wextra", "-Werror")


def corpus(directory):
    for name, expected in DIGESTS.items():
        data = (directory / "mssmt" / name).read_bytes()
        if sha256(data).hexdigest() != expected:
            raise ValueError(f"Unexpected Taproot Assets file: {name}")
    obj = json.loads((directory / "mssmt" / CORPUS).read_bytes())
    case, = obj["valid_test_cases"]
    leaves = {item["key"]: item["node"] for item in obj["all_tree_leaves"]}
    keys = case["inserted_leaves"]
    if len(leaves) != 10000 or len(keys) != 10000 or set(keys) != leaves.keys():
        raise ValueError("Unexpected fixture population")
    entries = [(bytes.fromhex(k), bytes.fromhex(leaves[k]["value"]), int(leaves[k]["sum"]))
               for k in keys[:128]]
    missing = [bytes.fromhex(item["proof_key"]) for item in case["exclusion_proofs"]]
    if len(set(missing)) != 10 or any(k.hex() in leaves for k in missing):
        raise ValueError("Unexpected absent fixture addresses")
    return entries, missing


def leaf(payload, amount):
    return sha256(payload + amount.to_bytes(8, "big")).digest(), amount


def fields(value):
    return value[0] + value[1].to_bytes(8, "big")


def text(value):
    return f"{value[0].hex()} {value[1]}"


EMPTY = [leaf(b"", 0)]
for _ in range(256):
    EMPTY.append(leaf(EMPTY[-1][0] * 2, 0))
# Go's map excludes EmptyTree[0], the empty root.
NEXT = dict(zip(EMPTY[:-1], EMPTY[1:]))


def parent(left, right, v1=True):
    total = left[1] + right[1]
    if total > MAX:
        raise OverflowError("Branch amount overflow")
    if not v1:
        return leaf(left[0] + right[0], total)
    if left == right and left in NEXT:
        return NEXT[left]
    return sha256(fields(left) + fields(right)).digest(), total


def packet(path):
    if len(path) != 256:
        raise ValueError("Invalid proof depth")
    mask = sum(1 << h for h, node in enumerate(path) if node == EMPTY[h])
    body = b"".join(fields(node) for h, node in enumerate(path) if node != EMPTY[h])
    return ((len(body) // 40).to_bytes(2, "big") + body + mask.to_bytes(32, "little")).hex()


def fold(key, current, path, v1=True):
    for h, sibling in enumerate(path):
        axis = 255 - h
        right = (key[axis // 8] >> (axis % 8)) & 1
        current = parent(sibling, current, v1) if right else parent(current, sibling, v1)
    return current


def branch_cases():
    lines = [text(item) for item in EMPTY]
    # Translate Go's root-first EmptyTree[10] to height above the leaves.
    special = EMPTY[246]
    for height, a, b in [(1, leaf(b"left", 3), leaf(b"right", 5)),
                         (247, (special[0], 1), special), (256, EMPTY[256], EMPTY[256])]:
        lines.append(f"{height} {text(a)} {text(b)} {text(parent(a, b))}")
    # Deterministic analog of TestVersionedRootSumEquivalence, including an empty path.
    for case in range(16):
        key = sha256(f"emptyable/{case}".encode()).digest()
        start = leaf(key, case) if case % 2 else EMPTY[0]
        path = EMPTY[:-1]
        for h in range((256, 0, 1, 128, 239, 255, 17, 63)[case % 8], 256):
            digest = sha256(key + bytes([h])).digest()
            if digest[0] & 1:
                path[h] = (digest, int.from_bytes(digest[1:5], "big"))
        roots = [fold(key, start, path, version) for version in (False, True)]
        lines.append(f"{key.hex()} {text(start)} {packet(path)} {text(roots[0])} {text(roots[1])}")
    return lines


class Reference:
    """One dict per logical depth. A position retains the lowest d key bits."""

    def __init__(self):
        self.rows = [{} for _ in range(257)]
        self.events = []

    def root(self):
        return self.rows[0].get(0, EMPTY[256])

    def path(self, key):
        position = int.from_bytes(key, "little")
        path = []
        for depth in range(256, 0, -1):
            bit = 1 << (depth - 1)
            path.append(self.rows[depth].get(position ^ bit, EMPTY[256 - depth]))
            position &= bit - 1
        return path

    def update(self, key, value):
        position = int.from_bytes(key, "little")
        for depth in range(256, -1, -1):
            row = self.rows[depth]
            default = EMPTY[256 - depth]
            if value == default:
                row.pop(position, None)
            else:
                row[position] = value
            if depth:
                bit = 1 << (depth - 1)
                position &= bit - 1
                value = parent(row.get(position, default), row.get(position | bit, default))

    def event(self, kind, key, payload=b"", amount=0):
        present = int.from_bytes(key, "little") in self.rows[256]
        if present != (kind in ("R", "D", "M", "X")):
            raise ValueError(f"Unexpected prior state for {kind}")
        path = self.path(key)
        if kind in ("I", "R", "D"):
            value = leaf(payload, amount)
            self.update(key, value)
            if fold(key, value, path) != self.root():
                raise ValueError("Inconsistent reference update")
        elif kind in ("O", "X"):
            try:
                fold(key, leaf(payload, amount), path)
            except OverflowError:
                pass
            else:
                raise ValueError("Expected overflow")
        self.events.append(f"{kind} {key.hex()} {payload.hex() or '-'} {amount} "
                           f"{text(self.root())} {len(self.rows[256])} {packet(path)}")

    def pair(self):
        keys = [bytes(32), bytes([1]) + bytes(31)]
        values = [b"leaf1", b"leaf2"]
        for key, value in zip(keys, values):
            self.event("I", key, value, 100)
        roots = []
        for key, value in zip(keys, values):
            path = [(digest, 0) for digest, _ in self.path(key)]
            roots.append(fold(key, leaf(value, 100), path))
        if roots[0] == roots[1] or [a[1] for a in roots] != [100, 100]:
            raise ValueError("Unexpected sibling amounts")
        for i, key in enumerate(keys):
            self.events.append(f"Z {key.hex()} {text(roots[i])} {text(roots[1 - i])}")
        for key in keys:
            self.event("D", key)


def vectors(directory):
    entries, missing = corpus(directory)
    ref = Reference()
    ref.pair()
    for entry in entries:
        ref.event("I", *entry)
    full_root = ref.root()
    if full_root[1] != sum(amount for _, _, amount in entries):
        raise ValueError("Unexpected reference aggregate")
    for key, _, _ in entries:
        ref.event("M", key)
    for key in missing:
        ref.event("A", key)
    first = entries[0][0]
    for bit in range(256):
        key = bytearray(first)
        key[bit // 8] ^= 1 << (bit % 8)
        ref.event("A", bytes(key))
    ref.event("O", missing[0], b"excess", MAX)
    ref.event("X", first, b"excess", MAX)
    for i, (key, _, _) in enumerate(entries[::8]):
        ref.event("R", key, b"replacement" + bytes([i]), 0x0102030405060708 + i)
    changed_root = ref.root()
    for key, _, _ in entries[::8]:
        ref.event("M", key)
    for key, _, _ in reversed(entries):
        ref.event("D", key)
    if any(ref.rows) or ref.root() != EMPTY[256]:
        raise ValueError("Reference did not empty")
    counts = Counter(line[0] for line in ref.events)
    if counts != dict(I=130, R=16, D=130, A=266, M=144, O=1, X=1, Z=2):
        raise ValueError(counts)
    lines = branch_cases() + [str(len(ref.events))] + ref.events
    return "\n".join(lines) + "\n", full_root, changed_root


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--taproot-assets", type=Path, required=True)
    parser.add_argument("--webcpp", type=Path, required=True)
    parser.add_argument("--boost", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    stream, before, after = vectors(args.taproot_assets)
    log = [f"lightninglabs/taproot-assets {SNAPSHOT}"]
    log.extend(f"{digest}  mssmt/{name}" for name, digest in DIGESTS.items())
    log.extend([f"Oracle Python {platform.python_version()} hashlib.sha256",
                f"Event stream SHA256 {sha256(stream.encode()).hexdigest()}",
                f"128 keys {text(before)}", f"16 replacements {text(after)}",
                "Options " + " ".join(FLAGS)])
    with tempfile.TemporaryDirectory() as temporary:
        for compiler, default in (("GXX", "g++"), ("CLANGXX", "clang++")):
            command = shlex.split(os.environ.get(compiler, default))
            version = subprocess.check_output([*command, "--version"], text=True).splitlines()[0]
            target = subprocess.check_output([*command, "-dumpmachine"], text=True).strip()
            if ("g++" if compiler == "GXX" else "clang") not in version.lower():
                raise ValueError(f"Expected {default}: {version}")
            print(version, target, flush=True)
            exe = Path(temporary) / "branch_v1"
            args_cc = [*command, *FLAGS, "-I", SOURCE / "include", "-I", SOURCE / "example"]
            for library in ("hash", "secure", "config"):
                args_cc.extend(["-I", args.webcpp / "libs" / library / "include"])
            subprocess.run([*args_cc, "-isystem", args.boost, Path(__file__).with_suffix(".cpp"),
                            args.webcpp / "tools/throw_exception.cpp", "-o", exe], check=True)
            trial = subprocess.run([exe], input=stream, text=True,
                                   stdout=subprocess.PIPE, timeout=300)
            if trial.returncode:
                print(trial.stdout, flush=True)
                trial.check_returncode()
            result = trial.stdout.splitlines()
            if len(result) != 6 or len(set(result)) != 6 or any(
                    not row.startswith("PASS ") for row in result):
                raise ValueError(result)
            log.extend([version, target, *result])
            print("\n".join(result), flush=True)
    args.output.write_text("\n".join(log) + "\n")


if __name__ == "__main__":
    main()
