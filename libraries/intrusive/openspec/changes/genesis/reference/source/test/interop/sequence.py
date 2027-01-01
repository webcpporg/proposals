# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Feed authenticated, independent offline fixtures to the compiled sequence driver."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import tempfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(paths, expected):
    digest = hashlib.sha256()
    for path in paths:
        digest.update(path.read_bytes())
    require(digest.hexdigest() == expected, f"incorrect source checksum for {paths[0]}")


def hash256(data):
    return hashlib.sha256(hashlib.sha256(data).digest()).digest()


def merkle(values):
    while len(values) > 1:
        values = [hash256(values[i] + values[min(i + 1, len(values) - 1)])
                  for i in range(0, len(values), 2)]
    return values[0]


def bitcoin(root):
    path = root / "bitcoin/src/test/data/blockfilters.json"
    check([path], "d9049756f744e561b882a8eff507582fb7cd74ed9cf5542bdac58257449ee2a2")
    rows = json.loads(path.read_bytes())[1:]
    require(len(rows) == 10, "expected ten testnet blocks")
    for row in rows:
        height = row[0]
        block = bytes.fromhex(row[2])
        pos = 80

        def take(length):
            nonlocal pos
            start = pos
            pos += length
            require(pos <= len(block), "truncated transaction")
            return block[start:pos]

        def number():
            first = take(1)[0]
            return first if first < 253 else int.from_bytes(take(2 << (first-253)), "little")

        def field():
            return take(number())

        count = number()
        transactions, ids, witness_ids = [], [], []
        reserved = commitment = None
        for index in range(count):
            begin = pos
            version = take(4)
            witness = block[pos:pos+2] == b"\x00\x01"
            if witness:
                take(2)
            vin_begin = pos
            inputs = number()
            for _ in range(inputs):
                take(36)
                field()
                take(4)
            for _ in range(number()):
                take(8)
                script = field()
                if not index and len(script) >= 38 and script[:6] == bytes.fromhex("6a24aa21a9ed"):
                    commitment = script[6:38]
            body = block[vin_begin:pos]
            if witness:
                for _ in range(inputs):
                    stack = [field() for _ in range(number())]
                    if not index:
                        require(len(stack) == 1 and len(stack[0]) == 32, "bad witness reserve")
                        reserved = stack[0]
            stripped = version + body + take(4)
            wire = block[begin:pos]
            ids.append(hash256(stripped))
            witness_ids.append(hash256(wire) if index else bytes(32))
            transactions.extend((stripped.hex(), wire.hex()))
        require(pos == len(block) and merkle(ids) == block[36:68], f"bad block {height}")
        if height in (926485, 1263442):
            root_hash = merkle(witness_ids)
            require(hash256(root_hash + reserved) == commitment, f"bad witness {height}")
            tail = [root_hash.hex(), reserved.hex(), commitment.hex()]
        else:
            tail = ["-"]
        yield ["block", str(height), str(count), block[36:68].hex(), *transactions, *tail]


def bittorrent(root):
    path = root / "bep/beps/bep_0052_torrent_creator.py"
    check([path], "d28ede84d078ad214558f23d2381efbc1465bd3c9ad175b4839477910ba6546e")
    file_hasher = runpy.run_path(str(path))["FileHasher"]
    with tempfile.TemporaryDirectory() as temp:
        source = Path(temp) / "data"
        for length in [0, 1, 16383, 16384, 16385, 32768, 32769, 65537, 131073]:
            source.write_bytes(bytes(i % 251 for i in range(length)))
            for piece in [16384, 32768, 65536, 131072]:
                value = file_hasher(str(source), piece)
                hashes = value.piecesv2.hex() if length > piece else "-"
                yield ["file", str(length), str(piece), value.root.hex() if length else "-", hashes]


def transparency(root):
    for mode, total, checksum in [
        ("consistency", 98, "ebfb13ee3792619a02edea9900f3f611dbc6d725265005e1d1bf73878e14f4b9"),
        ("inclusion", 98, "4bac25d56bb2d347cea42be95f5b9facdd7f88e009cd152b93ee81dde5e81f6b"),
        ("subtreeconsistency", 285,
         "9b46e649bdef17009243a548b45f3f01a52f10ed188f0c196a2292eeb0502983"),
        ("subtreeinclusion", 204,
         "b8ac7ea90c53261be7204ce0a926b95f6ebc9ff198096ecaea15ae87a9da853e"),
    ]:
        paths = sorted((root / "ct/testdata" / mode).rglob("*.json"))
        require(len(paths) == total, f"expected {total} cases in {mode}")
        check(paths, checksum)
        for path in paths:
            case = json.loads(path.read_bytes())
            proof = case["proof"] or []
            if mode.endswith("inclusion"):
                bounds = [case["leafIdx"], case.get("start", 0),
                          case.get("end", case.get("treeSize"))]
                anchors = [case.get("leafHash"), case.get("root")]
            else:
                if mode == "consistency":
                    bounds = [0, case["size1"], case["size2"]]
                else:
                    bounds = [case["start"], case["end"], case["size"]]
                anchors = [case.get("root1"), case.get("root2")]
            values = [base64.b64decode(v or "", validate=True).hex() or "-"
                      for v in anchors + proof]
            yield [mode, *map(str, bounds), str(int(not case["wantErr"])), str(len(proof)), *values]


def txids(root):
    source = root / "bitcoin/src/bench/merkle_root.cpp"
    check([source], "678ddcee5cc0da0323e54a06a0bd5c0a7df7fc22d48d476ff1e833a75301ec0d")
    # Deterministic FastRandomContext consumes successive 32-byte slices.
    key, iv = bytes(32).hex(), bytes(16).hex()
    raw = subprocess.run(["openssl", "enc", "-chacha20", "-K", key, "-iv", iv],
                         input=bytes(9001*32), stdout=subprocess.PIPE, check=True).stdout
    anchor = "d8d4dfd014a533bc3941b8663fa6e7f3a8707af124f713164d75b0c3179ecb08"
    yield ["txids", bytes.fromhex(anchor)[::-1].hex(), "0", raw.hex()]

    js = root / "js/test/merkle.spec.ts"
    check([js], "90d1ee9a965332121b7fffa11df19be81742d2e0d77c420c9ecbb77d9677e2b1")

    def cases(values, expect):
        data = [bytes([n])*32 for n in values]
        return ["txids", merkle(data).hex(), str(expect), b"".join(data).hex()]

    for power in [1, 2, 4]:
        values = list(range(3*power))
        base = cases(values, 0)
        changed = cases(values + values[-power:], 1)
        require(base[1] == changed[1], "duplicate must preserve root")
        yield base
        yield changed
    yield cases([0, 0, 1, 2], 1)
    yield cases([0, 1, 1, 2], 0)
    yield cases([1], 0)
    values = list(range(9))
    base = cases(values, 0)
    yield base
    for power in [1, 2, 4]:
        values += values[-power:]
        changed = cases(values, 1)
        require(base[1] == changed[1], "successive duplicates must preserve root")
        yield changed


def metadata(root):
    source = root / "bep/beps/bep_0052_torrent_creator.py"
    check([source], "d28ede84d078ad214558f23d2381efbc1465bd3c9ad175b4839477910ba6546e")
    decode = runpy.run_path(str(source))["decode"]
    import csv
    manifest = Path(__file__).resolve().parents[3] / "sequence-sources.csv"
    with manifest.open() as handle:
        entries = [row for row in csv.DictReader(handle) if row["source_path"].endswith(".torrent")]

    def leaves(records):
        for name, value in records.items():
            if name:
                yield from leaves(value)
            else:
                yield value

    require(len(entries) == 11, "torrent manifest is incomplete")
    for row in entries:
        path = root / row["project"] / row["source_path"]
        check([path], row["sha256"])
        torrent = decode(path.read_bytes().strip())
        info = torrent[b"info"]
        files = list(leaves(info[b"file tree"]))
        layers = torrent.get(b"piece layers", {})
        output = ["metadata", row["expected"], str(info[b"piece length"]), str(len(files))]
        for f in files:
            anchor = f.get(b"pieces root", b"")
            data = layers.get(anchor)
            layer = "-" if data is None else data.hex() if isinstance(data, bytes) else "!"
            output.extend((str(f[b"length"]), anchor.hex() or "-", layer or "!"))
        yield output


def run(executable: Path, root: Path) -> list[str]:
    rows = [*bitcoin(root), *bittorrent(root), *transparency(root),
            *txids(root), *metadata(root)]
    data = "".join(" ".join(row) + "\n" for row in rows)
    output = subprocess.run([executable.resolve()], input=data, text=True,
                            stdout=subprocess.PIPE, check=True)
    require(output.stdout.splitlines() == ["ok " + row[0] for row in rows],
            "missing or failed case")
    print("PASS 10 Bitcoin Core testnet blocks including 2 witness commitments")
    print("PASS 36 BEP 52 FileHasher comparisons (9 lengths x 4 piece sizes)")
    print("PASS 685 transparency-dev fixtures (98 prefixes, 98 inclusion, 489 subtree)")
    print("PASS Bitcoin Core 9001-leaf benchmark root and 13 bitcoinjs mutation reductions")
    print("PASS 11 libtorrent and anacrolix metadata fixtures")
    return data.splitlines()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="source roots listed in sequence-sources.csv")
    parser.add_argument("driver", type=Path)
    args = parser.parse_args()
    run(args.driver, args.source)
