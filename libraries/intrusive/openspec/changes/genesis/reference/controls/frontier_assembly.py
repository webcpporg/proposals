# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Extract actual x86-64 bytes, branches and call sites in each timed ELF entry."""

import argparse
import csv
from hashlib import sha256
from itertools import zip_longest
from pathlib import Path
import re

from frontier_build import ALL, output
from frontier_measure import OPS, COMPILERS

BRANCH = re.compile(r"^j(?!mp)[a-z]+\b")
STACK = re.compile(r"^(?:v?mov\w*|stos\w*)\s+[^,]*\[rsp")
SYMBOL = re.compile(r"^\s*([0-9a-f]+):\s+(.+)$")
TARGET = re.compile(r"^(?:call|jmp)\s+([a-f0-9]+)\s+<([^>]*)>")


def rows(prefix):
    elf = prefix.with_suffix(".so")
    size_map = {}
    for row in output("/usr/bin/nm", "-S", elf).splitlines():
        fields = row.split()
        if len(fields) == 4 and fields[2] in ("t", "T"):
            address, size, _, name = fields
            size_map[name] = (int(address, 16), int(size, 16))
    base = int(next(line for line in output("/usr/bin/readelf", "-WS", elf).splitlines()
                    if " .text " in line).split("PROGBITS")[1].split()[0], 16)
    text = elf.read_bytes()
    offset = int(next(line for line in output("/usr/bin/readelf", "-WS", elf).splitlines()
                      if " .text " in line).split("PROGBITS")[1].split()[1], 16)
    dis = output("/usr/bin/objdump", "-d", "-Mintel", "--no-show-raw-insn", elf)
    instructions = {}
    for line in dis.splitlines():
        match = SYMBOL.match(line)
        if match:
            instructions[int(match[1], 16)] = match[2]
    frames = {}
    for row in prefix.with_suffix(".su").read_text().splitlines():
        match = re.search(r"\b(probe_\w+)\b[^\t]*\t(\d+)\t", row)
        if match:
            frames[match[1]] = int(match[2])
    for op in OPS:
        function = "probe_" + op
        address, length = size_map[function]
        raw = text[address-base+offset:address-base+offset+length]
        body = [(k, v) for k, v in instructions.items() if address <= k < address+length]
        if len(raw) != length or not body or body[0][0] != address:
            raise ValueError(function)
        assembly = [v for _, v in body]
        calls = [v for v in assembly if v.startswith("call")]
        targets = []
        for line in assembly:
            target = TARGET.match(line)
            if target and target[2].split("+")[0] != function:
                targets.append(target[2])
        counts = [length, len(body), sum(bool(BRANCH.match(v)) for v in assembly),
                  len(calls), sum(not TARGET.match(v) for v in calls),
                  sum(bool(STACK.match(v)) for v in assembly),
                  sum("XMMWORD PTR [rsp" in v and bool(STACK.match(v)) for v in assembly),
                  frames[function], sha256(raw).hexdigest()]
        yield op, counts, targets, body


def abridge(line):
    # Show exact opcodes and addresses. Omit long relocation comments and template spellings.
    address, asm = line
    asm = asm.split("#")[0].rstrip()
    if " <" in asm:
        asm = asm.split(" <")[0]
    return f"{address:05x}  {asm}"


def compare(out, bodies, op, a, b):
    out.write(f"\n{op}   {a} (left)    {b} (right)\n")
    for x, y in zip_longest(bodies[a, op], bodies[b, op]):
        left = abridge(x) if x else ""
        right = abridge(y) if y else ""
        out.write(f"{left:<55} | {right}".rstrip() + "\n")


def provider_calls(stream, elf):
    lines = output("/usr/bin/objdump", "-d", "-Mintel", "--no-show-raw-insn", elf)
    heading = ""
    printed = ""
    for line in lines.splitlines():
        if re.match(r"^[0-9a-f]+ <", line):
            heading = line
        if re.search(r"\b(call|jmp)\s+\w+ <br_sha(256_init|224_update|256_out)>$", line):
            if heading != printed:
                stream.write(heading + "\n")
                printed = heading
            stream.write(line + "\n")
    if not printed:
        raise ValueError("No direct calls to the expected provider in " + elf.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--all", action="store_true", help="Print full symbolic listings")
    args = parser.parse_args()
    with (args.evidence / "frontier-code.csv").open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["compiler", "model", "op", "bytes", "instructions", "conditional",
                         "calls", "indirect_calls", "rsp_mov_stores", "rsp_xmm_stores",
                         "own_frame_bytes", "instruction_sha256"])
        for compiler in COMPILERS:
            bodies = {}
            effects = {}
            for model in ALL:
                prefix = args.work / f"{compiler}-{model}"
                for op, counts, targets, body in rows(prefix):
                    writer.writerow([compiler, model, op, *counts])
                    bodies[model, op] = body
                    effects[model, op] = targets
                    if args.all:
                        print(compiler, model, op)
                        for address, asm in body:
                            print(hex(address), asm)
            for op in OPS:
                if not (bodies["canonical", op] == bodies["alias", op] ==
                        bodies["options", op]):
                    raise ValueError(f"Different code or placement in {compiler} {op}")
            name = args.evidence / f"frontier-{compiler}.log"
            with name.open("w") as stream:
                stream.write("Intel syntax, instruction addresses in each linked shared object.\n"
                             "Lines are aligned by ordinal only. Targets remain numeric.\n")
                compare(stream, bodies, "leaf", "alias", "direct")
                compare(stream, bodies, "reduce", "alias", "member")
                compare(stream, bodies, "walk", "alias", "member")
                compare(stream, bodies, "reverse", "alias", "member")
                compare(stream, bodies, "pair", "bear", "bear_direct")
                stream.write("\nBearSSL SHA-256 call sites across the whole image.\n")
                for model in ("bear", "bear_direct"):
                    stream.write("\n" + model + "\n")
                    provider_calls(stream, args.work / f"{compiler}-{model}.so")
                stream.write("\nDirect calls and tail jumps in the entry, in address order.\n")
                for model in ("alias", "member", "direct", "bear", "bear_direct"):
                    for op in ("pair", "reduce"):
                        stream.write(f"\n{model} {op}\n")
                        for symbol in effects[model, op]:
                            stream.write(symbol+"\n")


if __name__ == "__main__":
    main()
