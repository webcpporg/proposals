# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Slice pinned public MLS fixtures and independently check the Figure 21 witness."""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

WG = ("mlswg/mls-implementations", "66e31c515528f7e69c4ad440fcedb733f4b0bf33", "test-vectors")
RS = ("awslabs/mls-rs", "20c529bfedb75f8b7b46313a1cd4ab2ad46cd438", "mls-rs/test_data")
PY = ("Aurvandill/mls_stuff", "cf57b37ca13fc71affb372fba3dd52d8010a3070", "test-vectors")

SOURCES = [
    (WG, "tree-math.json", "27f04891f56106593b74b674445f01b845e173953770c084deb2f8cf5592e2fc"),
    (WG, "tree-validation.json",
     "b66a432d93b520623f0640835ed43b9dfc95e116b8be081d81581d7c11e67a37"),
    (WG, "tree-operations.json",
     "9a25f8720714d1256ba2dad8d83a660ba0bae0d33ed15c682b9d74a5d67aad0a"),
    (RS, "tree_hash.json", "b762df54ef8a56f1ecd9f16a46de0face59048c5cecbf01cea73d2c540f554b5"),
    (RS, "tree_modifications_interop.json",
     "ccf006c3f7bd92ea8c062f6c71029411bdd486b0bea771706c7dd4a94c663478"),
    (PY, "tree-operations.json",
     "e35ad205d217dde8fef84e2ee9ff80bb84ce3212f75507eaf6bc806bd3b25164"),
]


class Reader:
    def __init__(self, data):
        self.data, self.pos = data, 0

    def take(self, length):
        if length > len(self.data) - self.pos:
            raise ValueError("truncated field")
        start = self.pos
        self.pos += length
        return self.data[start:self.pos]

    def number(self, width=1):
        return int.from_bytes(self.take(width), "big")

    def field(self):
        first = self.number()
        width = 1 << (first >> 6)
        if width == 8:
            raise ValueError("reserved length")
        length = ((first & 63) << (8 * (width-1))) + self.number(width-1)
        if length < {1: 0, 2: 64, 4: 16384}[width]:
            raise ValueError("noncanonical length")
        return self.take(length)

    def leaf(self):
        start = self.pos
        self.field()
        self.field()
        if self.number(2) not in (1, 2):
            raise ValueError("unknown credential")
        self.field()
        for _ in range(5):
            self.field()
        source = self.number()
        if source == 1:
            self.take(16)
        elif source == 3:
            self.field()
        elif source != 2:
            raise ValueError("unknown source")
        self.field()
        self.field()
        return self.data[start:self.pos]

    def check_end(self):
        if self.pos != len(self.data):
            raise ValueError("trailing data")


def nodes(encoded):
    packet = Reader(bytes.fromhex(encoded))
    stream = Reader(packet.field())
    packet.check_end()
    table = []
    while stream.pos < len(stream.data):
        flag = stream.number()
        if not flag:
            table.append("-")
            continue
        if flag != 1 or stream.number() != 1 + len(table) % 2:
            raise ValueError("optional or node discriminant")
        start = stream.pos
        if len(table) % 2:
            stream.field()
            stream.field()
            if len(stream.field()) % 4:
                raise ValueError("unmerged list")
        else:
            stream.leaf()
        table.append(stream.data[start:stream.pos].hex())
    if not table or table[-1] == "-":
        raise ValueError("incomplete extension")
    table += ["-"] * ((1 << len(table).bit_length()) - 1 - len(table))
    return [len(table), *table]


def witnesses_for_figure(suite, table):
    """Check both orientations. Only Y stores a live link to W in these WG snapshots."""
    def field(value):
        size = len(value)
        if size >= 16384:
            raise ValueError("unexpected Figure 21 field size")
        prefix = bytes([size]) if size < 64 else (size | 0x4000).to_bytes(2, "big")
        return prefix + value

    def digest(value):
        name = "sha256" if suite <= 3 else "sha512" if suite < 7 else "sha384"
        return hashlib.new(name, value).digest()

    # Use fixed Figure 21 geometry as a separate oracle. Tree positions and
    # leaf indices intentionally have different units.
    def body(index):
        return b"" if table[index] == "-" else bytes.fromhex(table[index])

    def leaf(index):
        raw = b"" if index == 5 else body(index * 2)
        return digest(b"\x01" + index.to_bytes(4, "big") + bytes([bool(raw)]) + raw)

    def branch(left, right, raw=b""):
        return digest(b"\x02" + bytes([bool(raw)]) + raw + field(left) + field(right))

    root = Reader(body(7))
    key, upper, excluded = root.field(), root.field(), root.field()
    root.check_end()
    sibling = Reader(body(11))
    sibling_key, stored, inherited = sibling.field(), sibling.field(), sibling.field()
    sibling.check_end()
    if upper or excluded != (5).to_bytes(4, "big") or excluded != inherited:
        raise AssertionError("different parent exclusions")
    if body(9) or body(13) or not body(10):
        raise AssertionError("unexpected public tree shape")
    pruned = field(sibling_key) + field(stored) + field(b"")
    original = branch(branch(leaf(4), leaf(5)), branch(leaf(6), leaf(7)), pruned)
    computed = digest(field(key) + field(upper) + field(original))
    return f"parent {suite} {computed.hex()} {stored.hex()}"


def record(case):
    if "n_leaves" in case:
        rows = zip(*(case[key] for key in ("left", "right", "parent", "sibling")), strict=True)
        return ["math", case["n_leaves"], case["n_nodes"], case["root"],
                *(-1 if n is None else n for row in rows for n in row)]
    suite = case.get("cipher_suite", 1)
    if "tree_hashes" in case:
        values = ["nodes", suite, *nodes(case["tree"])]
        for digest, resolution in zip(case["tree_hashes"], case["resolutions"], strict=True):
            values.extend((digest, len(resolution), *resolution))
        return values
    if "tree_data" in case:
        return ["root", suite, *nodes(case["tree_data"]), case["tree_hash"]]
    proposal = Reader(bytes.fromhex(case["proposal"]))
    tag = proposal.number(2)
    if tag == 1:
        proposal.take(4)
        proposal.field()
    leaf = proposal.leaf().hex() if tag in (1, 2) else "-"
    index = proposal.number(4) if tag == 3 else case["proposal_sender"]
    if tag == 1:
        proposal.field()
        proposal.field()
    proposal.check_end()
    return ["change", suite, *nodes(case["tree_before"]), case.get("tree_hash_before", "-"),
            tag, index, leaf, *nodes(case["tree_after"]), case.get("tree_hash_after", "-")]


def main(binary, directory) -> list[str]:
    for invalid in ("00", "0100", "0102", "400100", "c0", "020102", "020101", "0400"):
        try:
            nodes(invalid)
        except ValueError:
            continue
        raise AssertionError(invalid)
    lines = []
    extensions = []
    wg_changes = []
    witnesses = []
    positions = hashes = blanks = 0
    for (repository, revision, folder), name, checksum in SOURCES:
        data = (Path(directory) / repository.split("/")[-1] / folder / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != checksum:
            raise ValueError(f"{repository} {revision} {name} checksum mismatch")
        cases = json.loads(data)
        for case in cases[2:3] if repository == PY[0] else cases:
            row = record(case)
            if row[0] == "math":
                positions += row[2]
            if row[0] == "nodes":
                hashes += row[2]
                if row[1] in (1, 2, 3):
                    blanks += row[3:3+row[2]:2].count("-")
            if row[0] == "nodes":
                extensions.append(case["tree"])
                # The WG validation set includes Figure 21 of RFC 9420 in each suite.
                resolutions = case["resolutions"]
                if (len(resolutions) == 15 and resolutions[7] == [7, 10]
                        and resolutions[11] == [11, 10]):
                    witnesses.append(witnesses_for_figure(row[1], row[3:3 + row[2]]))
            elif row[0] == "root":
                extensions.append(case["tree_data"])
            elif row[0] == "change":
                extensions.extend([case["tree_before"], case["tree_after"]])
                if repository == WG[0]:
                    wg_changes.append(int(case["proposal"][:4], 16))
            lines.append(" ".join(map(str, row)))
    if (len(lines), positions, hashes, blanks) != (128, 2036, 3178, 219):
        raise ValueError((len(lines), positions, hashes, blanks))
    if len(extensions) != 131 or sorted(wg_changes) != [1, 1, 2, 3, 3]:
        raise ValueError("unexpected extension or operation coverage")
    result = subprocess.run([binary], text=True, input="\n".join([*lines, "end", ""]),
                            stdout=subprocess.PIPE, check=True)
    output = result.stdout.splitlines()
    wires = [line.removeprefix("extension ") for line in output if line.startswith("extension ")]
    if len(wires) != len(extensions):
        raise AssertionError(f"serialized {len(wires)} of {len(extensions)} extensions")
    for ordinal, (actual, expected) in enumerate(zip(wires, extensions, strict=True)):
        if actual != expected:
            raise AssertionError(f"serialized extension mismatch at {ordinal}")
    if len(witnesses) != 7:
        raise AssertionError("missing Figure 21 witness")
    if [line for line in output if line.startswith("parent ")] != witnesses:
        raise AssertionError("original sibling parent hash mismatch")
    for operation in ("parent-edit", "batch"):
        if [line for line in output if line.startswith(operation + " ")] != [
                f"{operation} {suite}" for suite in range(1, 8)]:
            raise AssertionError(f"missing {operation} cache check")
    print(output[-1])
    print("Verified 131 wire encodings including 13 updated trees and 14 parent hashes")
    print("Verified seven occupied parent edits and seven batched cache updates")
    print(f"{positions} positions, {hashes} hashes and resolutions, {blanks} blank SHA-256 leaves")
    return lines


if __name__ == "__main__":
    main(*sys.argv[1:])
