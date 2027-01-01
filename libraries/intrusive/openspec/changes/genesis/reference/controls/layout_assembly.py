# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""TRE-015. Check and replay the four tree families on x86-64 Linux."""

import argparse
import csv
import hashlib
from io import StringIO
import os
from pathlib import Path
import re
import shlex
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
CLIENT = ROOT / "controls/layout_assembly.cpp"
INCLUDE = ROOT / "source/include"
CASES = ("read_inorder", "read_heap", "first_peak", "leaf_at", "key_at",
         "append_peak", "append_history")
COLUMNS = ("read_inorder_columns", "read_heap_columns")
FLAGS = ("-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions", "-fno-rtti",
         "-ffunction-sections", "-Wall", "-Wextra", "-Werror")
COMPILERS = ("gcc", "clang")
VERSIONS = ("before", "after")
# This experiment compares one exact pre-change header tree and the current candidate.
BASELINE = "262826f3ac381c2f6c25fe0664fede6acd9aa6eb7bf9a840e6e942984845ad50"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inventory(include):
    return "".join(f"{digest(path.read_bytes())}  {path.relative_to(include)}\n"
                   for path in sorted(include.rglob("*.hpp")))


def run(args):
    return subprocess.check_output(args, text=True, stderr=subprocess.STDOUT).strip()


def probes(version):
    return CASES if version == "before" else CASES + COLUMNS


def build(webcpp, boost, baseline, output):
    output.mkdir(parents=True, exist_ok=False)
    dump = os.getenv("OBJDUMP", "objdump")
    require("GNU objdump" in run([dump, "--version"]), "Use GNU objdump")
    lines = [" ".join(FLAGS), run([dump, "--version"]).splitlines()[0]]
    paths = {"before": baseline, "after": INCLUDE}
    for version, headers in paths.items():
        require((headers / "webcpp/intrusive/tree.hpp").is_file(), headers)
        (output / (version + ".sha256")).write_text(inventory(headers))
    require(digest((output / "before.sha256").read_bytes()) == BASELINE,
            "Wrong baseline headers")
    for compiler in COMPILERS:
        cc = shlex.split(os.getenv("GXX", "g++") if compiler == "gcc"
                         else os.getenv("CLANGXX", "clang++"))
        lines.append(f"{compiler} " + run([*cc, "--version"]).splitlines()[0])
        for version, headers in paths.items():
            with TemporaryDirectory() as scratch:
                obj = Path(scratch) / "probes.o"
                exe = Path(scratch) / "checked"
                args = [*cc, *FLAGS, "-I", headers, "-I", webcpp / "libs/config/include",
                        "-isystem", boost]
                if version == "before":
                    args.append("-DWEBCPP_TEST_ORIGINAL")
                subprocess.run([*args, "-c", CLIENT, "-o", obj], check=True)
                subprocess.run([*args, "-DWEBCPP_TEST_DRIVER", CLIENT, obj,
                                webcpp / "tools/throw_exception.cpp", "-o", exe], check=True)
                lines.append(f"{compiler} {version} PASS handle_bytes " + run([exe]))
                full = run([dump, "-drw", "-Mintel", obj])
                require("file format elf64-x86-64" in full, "Unexpected target")
                full = full[full.index("Disassembly of section "):]
                (output / f"{compiler}-{version}.txt").write_text(full + "\n")
                sections = bodies(full)
                for name in probes(version):
                    (output / f"{compiler}-{version}-{name}.asm").write_text(sections[name])
    (output / "runs.log").write_text("\n".join(lines) + "\n")
    (output / "summary.csv").write_text(summarize(output))
    inputs = (CLIENT, Path(__file__))
    (output / "clients.sha256").write_text(
        "".join(f"{digest(path.read_bytes())}  {path.name}\n" for path in inputs))


def bodies(full):
    result = {}
    for section in full.split("Disassembly of section ")[1:]:
        _, _, body = section.partition(":\n")
        if body.strip().startswith("0000000000000000 <"):
            name = body.strip().split(">:", 1)[0].split("<", 1)[1]
            require(name not in result, name)
            result[name] = body.strip() + "\n"
    return result


def reachable(sections, entry):
    # Count each emitted body only once. Follow relocations, including tail jumps.
    seen, pending = set(), [entry]
    while pending:
        name = pending.pop()
        if name in seen:
            continue
        seen.add(name)
        for target in re.findall(r"R_X86_64_(?:PLT32|PC32)\s+([A-Za-z_0-9.$]+)", sections[name]):
            resolved = target.removeprefix(".text.")
            if resolved in sections:
                pending.append(resolved)
    return sorted(seen)


def analyze(source, name):
    path = name
    lines = source.splitlines()
    require(lines[0] == f"0000000000000000 <{name}>:", path)
    code = bytearray()
    calls = branches = jumps = 0
    for line in lines[1:]:
        match = re.fullmatch(r"\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)(\S+).*", line)
        require(match and int(match[1], 16) == len(code), line)
        code.extend(bytes.fromhex(match[2]))
        mnemonic = match[3]
        calls += int(mnemonic.startswith("call"))
        jumps += int(mnemonic.startswith("jmp"))
        branches += int(mnemonic.startswith("j") and not mnemonic.startswith("jmp"))
    require(code, path)
    return [len(code), len(lines) - 1, calls, jumps, branches,
            source.count("R_X86_64_"), digest(code), digest(source.encode())]


def summarize(folder):
    result = StringIO()
    writer = csv.writer(result, lineterminator="\n")
    writer.writerow(("compiler", "version", "symbol", "bytes", "instructions",
                     "calls", "jumps", "conditional_jumps", "relocations",
                     "code_sha256", "listing_sha256", "same_listing", "local_bodies", "local_bytes"))
    for compiler in COMPILERS:
        previous = {}
        for version in VERSIONS:
            sections = bodies((folder / f"{compiler}-{version}.txt").read_text())
            for name in probes(version):
                path = folder / f"{compiler}-{version}-{name}.asm"
                require(path.read_text() == sections[name], path)
                stats = analyze(sections[name], name)
                local = reachable(sections, name)
                extent = sum(analyze(sections[n], n)[0] for n in local)
                equal = "n/a" if name not in previous else str(int(previous[name] == stats[-1]))
                previous[name] = stats[-1]
                writer.writerow((compiler, version, name, *stats, equal, len(local), extent))
    return result.getvalue()


def check(folder):
    require((folder / "summary.csv").read_text() == summarize(folder), "Summary mismatch")
    inputs = (CLIENT, Path(__file__))
    require((folder / "clients.sha256").read_text() ==
            "".join(f"{digest(path.read_bytes())}  {path.name}\n" for path in inputs),
            "Probe source changed")
    require((folder / "after.sha256").read_text() == inventory(INCLUDE), "Headers changed")
    require(digest((folder / "before.sha256").read_bytes()) == BASELINE,
            "Unexpected baseline manifest")
    require((folder / "before.sha256").read_text() != inventory(INCLUDE), "No baseline")
    log = (folder / "runs.log").read_text().splitlines()
    require(len(log) == 8 and log[0] == " ".join(FLAGS) and log[1].startswith("GNU objdump"),
            "Check flags or disassembler")
    for start, compiler in zip((2, 5), COMPILERS, strict=True):
        require(log[start].startswith(compiler + " "), "Missing version")
        for i, version in enumerate(VERSIONS):
            require(re.fullmatch(compiler + " " + version + r" PASS handle_bytes" +
                                 r"( [1-9][0-9]*)" * (4 + i), log[start + i + 1]),
                    "Missing checked client")
    print("PASS TRE-015, four checked drivers and 32 complete function sections")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--replay", nargs=4, type=Path, metavar=("WEB", "BOOST", "OLD", "OUTPUT"))
    args = parser.parse_args()
    if args.replay:
        build(*args.replay)
        check(args.replay[-1])
    else:
        check(ROOT / "evidence/layout-assembly")
