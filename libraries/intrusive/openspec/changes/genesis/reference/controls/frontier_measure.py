# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run equal-corpus native clients in one process and verify every measured sample."""

import argparse
import csv
import ctypes as c
from functools import lru_cache
from hashlib import sha256
from pathlib import Path

from frontier_build import ALL

OPS = ("reduce", "fill", "finish", "leaf", "pair", "walk", "reverse", "roots")
ROUNDS = [
    ("leaf", 1, 500003), ("pair", 2, 2003),
    ("fill", 5, 503), ("finish", 5, 503), ("reduce", 5, 503),
    *((op, n, 100003) for n in (13, 65535, 65537) for op in OPS[5:]),
    ("reduce", 65537, 1), ("reduce", 1000000, 1)]
COMPILERS = ("gcc", "clang")
SIZES = ("object", "storage", "value", "slot", "iterator", "traits", "engine", "hasher")
MASK = (1 << 64) - 1


class Layout(c.Structure):
    _fields_ = [(name, c.c_size_t) for name in SIZES]


class Answer(c.Structure):
    _fields_ = [(name, c.c_uint64) for name in (
        "wall", "cpu", "checksum", "hashes", "updates", "bytes")]
    _fields_ += [("digest", c.c_uint8 * 32), ("mutated", c.c_uint8)]


@lru_cache(None)
def oracle(n, repeated=False):
    if not n:
        return bytes(32), False, (), 0
    row = [j.to_bytes(32, "little") for j in range(1, n+1)]
    if repeated:
        row[-1] = row[-2]
    mutated = False
    peaks = []
    pairs = 0
    width = n
    while True:
        if width & 1:
            peaks.append(row[width-1][0])
        if len(row) == 1:
            return row[0], mutated, tuple(reversed(peaks)), pairs
        width >>= 1
        mutated |= any(row[i] == row[i+1] for i in range(0, len(row)-1, 2))
        if len(row) & 1:
            row.append(row[-1])
        row = [sha256(sha256(row[i] + row[i+1]).digest()).digest()
               for i in range(0, len(row), 2)]
        pairs += len(row)


@lru_cache(None)
def walk(values, repeat):
    seed = 1
    for _ in range(repeat):
        for byte in values:
            seed = (((seed << 7) & MASK) | (seed >> 57)) ^ byte
    return seed


def shared(path):
    handle = c.CDLL(str(path), mode=c.RTLD_LOCAL)
    handle.make_corpus.argtypes = (c.c_size_t, c.c_bool)
    handle.make_corpus.restype = c.c_void_p
    handle.dimensions.argtypes = (c.POINTER(Layout),)
    handle.dimensions.restype = None
    handle.measure.argtypes = (c.c_uint, c.c_void_p, c.c_size_t, c.c_size_t, c.POINTER(Answer))
    handle.measure.restype = c.c_bool
    return handle


def expected(op, n, repeat, repeated=False):
    digest, mutated, peaks, pairs = oracle(n, repeated)
    built = n - bin(n).count("1")
    if op == "fill":
        pairs = built
    elif op == "finish":
        pairs -= built
    elif op in OPS[5:]:
        values = tuple(reversed(peaks)) if op == "reverse" else peaks
        return bytes(32), False, walk(values, repeat), 0
    return digest, mutated, 1, pairs


def invoke(handle, model, data, op, n, repeat, repeated=False):
    digest, mutated, checksum, pairs = expected(op, n, repeat, repeated)
    sample = Answer()
    ok = handle.measure(OPS.index(op), data, n, repeat, c.byref(sample))
    if not ok or bytes(sample.digest) != digest or bool(sample.mutated) != mutated:
        raise ValueError((model, op, n, repeat, bytes(sample.digest).hex(), digest.hex()))
    if sample.checksum != checksum or sample.wall == 0:
        raise ValueError((model, op, n, repeat, sample.checksum, checksum))
    times = pairs * repeat if model == "observed" else 0
    if (sample.hashes, sample.updates, sample.bytes) != (2*times, 3*times, 96*times):
        raise ValueError((model, op, n, sample.hashes, sample.updates, sample.bytes, times))
    return sample


def preflight(clients):
    first = next(iter(clients.values()))
    if oracle(5)[0].hex() != "2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7":
        raise ValueError("Independent row builder failed the five-leaf known answer")
    for n, repeated in [(0, False), (1, False), (3, False), (4, True), (5, False), (13, False)]:
        data = first.make_corpus(n, repeated)
        for (_, model), client in clients.items():
            for op in ("reduce", "fill", "finish", "walk", "reverse", "roots"):
                invoke(client, model, data, op, n, 1, repeated)
    return first.make_corpus(1000000, False)


def rotate(models, step):
    # Start one step later, then traverse the cycle in alternating directions.
    direction = 1 if step % 2 == 0 else -1
    return [models[(step + i * direction) % len(models)] for i in range(len(models))]


def execute(args, models=ALL, workloads=ROUNDS):
    clients = {(name, model): shared(args.work / f"{name}-{model}.so")
               for name in COMPILERS for model in models}
    data = preflight(clients)
    with (args.work / "layout.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", *SIZES])
        for key, client in clients.items():
            layout = Layout()
            client.dimensions(c.byref(layout))
            writer.writerow([*key, *(getattr(layout, k) for k in SIZES)])
    with (args.work / "samples.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "operation", "n", "repeat", "round", "order",
                         "wall_ns", "cpu_ns"])
        prepared = None
        for op, n, repeat in workloads:
            if args.smoke and n == 1000000:
                continue
            if op in ("finish", *OPS[5:]) and prepared != n:
                for (_, model), client in clients.items():
                    invoke(client, model, data, "fill", n, 1)
                prepared = n
            expected(op, n, repeat)
            trials = 1 if args.smoke else (args.large if n == 1000000 else 21)
            print(op, n, repeat, trials, flush=True)
            for step in range(-1, trials):
                compilers = COMPILERS if step % 2 == 0 else reversed(COMPILERS)
                for name in compilers:
                    for order, model in enumerate(rotate(models, step)):
                        sample = invoke(clients[name, model], model, data, op, n, repeat)
                        if step >= 0:
                            writer.writerow([name, model, op, n, repeat, step, order,
                                             sample.wall, sample.cpu])
                handle.flush()
    print("All accepted outputs, mutation flags, peak scans and provider counts agree.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--smoke", action="store_true")
    parser.add_argument("--large", type=int, default=7)
    execute(parser.parse_args())
