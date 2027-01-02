# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build independent Linux C17 and C++23 executables and compare their observable results."""

import argparse
import csv
from itertools import zip_longest
import os
from pathlib import Path
import platform
import re
import subprocess as sp

import check

HERE = Path(__file__).resolve().parent
FLAGS = ("-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Werror", "-ffunction-sections",
         "-fdata-sections", "-fno-lto")
AUDIT = ("-DWEBCPP_TEST_TREE_AUDIT", "-DWEBCPP_SECURE_TEST_WIPE_RECORD")
BACKEND = ("br_sha256_init", "br_sha224_update", "br_sha256_out")
CANARY = "webcpp_hash_bearssl_f8a2f3d_getentropy__add_third_party_bearssl_to_your_link"


def write(folder, name, fields, records):
    with (folder / (name + ".csv")).open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(records)


def output(*args):
    return sp.check_output(args, text=True, cwd=HERE).strip()


def compile_clients(options, name):
    work, project = options.work, options.webcpp
    cc, cxx = ["gcc"], ["g++"]
    linker = ["-Wl,--gc-sections", "-fno-lto"]
    if name == "clang":
        target = ["--target=x86_64-linux-gnu", "--sysroot=/", "--gcc-toolchain=/usr"]
        cc, cxx = [options.clang / "clang", *target], [options.clang / "clang++", *target]
        linker += ["--ld-path=/usr/bin/ld"]
    info = [output(*command, "--version").splitlines()[0] for command in [cc, cxx]]
    flags = [*FLAGS, "-isystem", project / "third_party/libs/bearssl/inc"]
    inc = ["-I", check.ROOT / "source/include", "-I", check.ROOT / "source/example",
           "-I", project / "libs/hash/include", "-I", project / "libs/config/include",
           "-I", project / "libs/secure/include", "-isystem", options.boost,
           "-DWEBCPP_HASH_HAS_BEARSSL=1"]

    def run(*args):
        sp.run(args, cwd=HERE, check=True)

    driver = work / (name + "-driver.o")
    clock = work / (name + "-clock.o")
    events = work / (name + "-events.o")
    run(*cc, "-std=c17", *flags, "-c", "driver.c", "-o", driver)
    run(*cc, "-std=c17", *flags, "-DWEBCPP_TEST_TREE_TIMING=" + str(check.REPEAT),
        "-c", "driver.c", "-o", clock)
    run(*cc, "-std=c17", *flags, *AUDIT, "-c", "audit.c", "-o", events)
    for model in check.CLIENTS + check.AUDITS:
        print("Building", name, model, flush=True)
        base = work / f"{name}-{model}"
        obj = base.with_suffix(".o")
        wraps, extra = [], []
        if model in check.AUDITS:
            extra.extend(AUDIT)
            wraps = [events, *["-Wl,--wrap=" + symbol for symbol in BACKEND]]
        if model in ("c", "c_audit"):
            compiler = cc
            run(*cc, "-std=c17", *flags, *extra, "-c", "tree.c", "-o", obj)
        else:
            compiler = cxx
            choice = model if model in check.TYPES else "example_tree"
            if model == "no_exceptions":
                extra.append("-fno-exceptions")
                handler = work / (name + "-handler.o")
                run(*cxx, "-std=c++23", *flags, *inc, *extra, "-c",
                    project / "tools/throw_exception.cpp", "-o", handler)
                wraps.append(handler)
            run(*cxx, "-std=c++23", *flags, *inc, *extra, "-DWEBCPP_TEST_TREE_TYPE=" + choice,
                "-c", "tree.cpp", "-o", obj)
        run(*compiler, *linker, driver, obj, *wraps, options.bearssl, "-o", base)
        if (name, model) in check.TIMED:
            run(*compiler, *linker, clock, obj, *wraps, options.bearssl,
                "-o", base.with_suffix(".timed"))
    return info


def assembly(work, folder, compiler):
    """Compare the entry points and manually written client helpers, excluding backend code."""
    listings = []
    for name in ("c", "example_tree"):
        exe = work / f"{compiler}-{name}"
        body = output("/usr/bin/objdump", "-d", "-Mintel", "--no-show-raw-insn", exe)
        listings.append([])
        active = False
        for line in body.splitlines():
            match = re.match(r"^([0-9a-f]+) <(.+)>:$", line)
            if match:
                function = match[2]
                label = next((s for s in ("growth_traits", "carry_leaf", "final_root", "combine", "hash_provider")
                              if s in function), function)
                active = label in {"evaluate", "join", "append", "root", "digest", "hash_provider",
                                   "combine", "growth_traits", "carry_leaf", "final_root"}
                if active:
                    listings[-1].append(f"[{label}]")
                continue
            if active and line.strip():
                code = line.strip().split("#")[0].strip().replace("\t", "  ")
                if " <" in code and not any(f"<{symbol}>" in code for symbol in BACKEND):
                    code = code.split(" <")[0]
                listings[-1].append(code)
    lines = ["Intel syntax, left C17, right C++23. Rows line up by ordinal only.",
             "Addresses and targets are hexadecimal. Client helpers use shortened names."]
    for left, right in zip_longest(*listings, fillvalue=""):
        lines.append(f"{left:<55} | {right}".rstrip())
    (folder / (compiler + ".log")).write_bytes(check.encode(lines))


def generated(work, results):
    images, sites, symbols = [], [], []
    for compiler in check.COMPILERS:
        assembly(work, results, compiler)
        baseline = None
        for model in check.CLIENTS:
            exe = work / f"{compiler}-{model}"
            code = sp.check_output(["/usr/bin/objcopy", "-O", "binary", "--only-section=.text",
                                    exe, "/dev/stdout"])
            if model == "example_tree":
                baseline = code
            if model in check.TYPES:
                check.require(code == baseline, f"Code difference for {model}")
            names = output("/usr/bin/nm", "-C", "-S", "--size-sort", exe)
            check.require(CANARY in names, f"Missing BearSSL configuration guard in {model}")
            for row in names.splitlines():
                if row.endswith(" T evaluate") or "error_code::what" in row:
                    symbols.append(compiler + " " + model + " " + row)
            disassembly = output("/usr/bin/objdump", "-d", "-Mintel", "--no-show-raw-insn", exe)
            matches = re.findall(r"([a-f0-9]+):\s+(call|jmp)\s+([a-f0-9]+) "
                                 r"<(br_sha(?:224_update|256_init|256_out))>", disassembly)
            sites += [[compiler, model, *match] for match in matches]
            images.append([compiler, model, exe.stat().st_size, len(code), check.sha(code),
                           1 if model in check.TYPES else ""])
    write(results, "text", "compiler client file_bytes text_bytes text_sha256 verified_same_code",
          images)
    write(results, "calls", "compiler client offset instruction destination symbol", sites)
    (results / "symbols.log").write_bytes(check.encode(symbols))


def validate(work, results):
    runs = []
    for case, (_, _, status) in check.CASES.items():
        trace, outputs, counts = check.reference(case)
        for compiler in check.COMPILERS:
            for client in check.CLIENTS + check.AUDITS:
                process = sp.run([work / f"{compiler}-{client}"], input=check.inputs(case),
                                 capture_output=True, timeout=10)
                expected = (trace if client in check.AUDITS else []) + outputs
                check.require(process.returncode == status and not process.stderr and
                              process.stdout == check.encode(expected), (compiler, client, case))
                runs.append([compiler, client, case, len(outputs), process.returncode,
                             check.sha(process.stdout)])
                if (compiler, client, case) == ("gcc", "c_audit", "ascending"):
                    (results / "ascending.log").write_bytes(check.encode(
                        process.stdout.decode("ascii").splitlines()[:len(trace)]))
                    write(results, "counts", "txids peaks append_pairs root_pairs "
                          "append_calls root_calls wipes", counts)
    write(results, "runs", "compiler client case prefixes exit_code output_sha256", runs)


def measure(work, results):
    payload = check.inputs("ascending")
    expected = check.encode(check.reference("ascending")[1])
    rows = []
    for trial in range(check.TRIALS):
        for position, (compiler, client) in enumerate(check.order(trial), 1):
            process = sp.run([work / f"{compiler}-{client}.timed"], input=payload, check=True,
                             capture_output=True, timeout=10)
            header, _, actual = process.stdout.partition(b"\n")
            check.require(actual == expected and not process.stderr, "timed result mismatch")
            wall, cpu = map(int, header.split())
            rows.append([compiler, client, trial, position, check.REPEAT, wall, cpu,
                         check.sha(actual)])
    write(results, "samples", "compiler client trial position repeat wall_ns cpu_ns result_sha256",
          rows)
    write(results, "summary", "compiler client median_wall_ns p95_wall_ns median_cpu_ns p95_cpu_ns",
          check.summary(check.table(results, "samples")))


def build(options):
    work = options.work
    results = work / "results"
    results.mkdir(parents=True, exist_ok=True)
    initial = check.fingerprints()
    (results / "inputs.log").write_text(initial)
    cpu = next(line for line in Path("/proc/cpuinfo").read_text().splitlines()
               if line.startswith("model name"))
    metadata = [platform.system() + " " + platform.machine(), cpu,
                "CPUs " + str(sorted(os.sched_getaffinity(0))),
                "flags " + " ".join(FLAGS), output("ld", "--version").splitlines()[0],
                "BearSSL archive SHA-256 " + check.sha(options.bearssl.read_bytes())]
    for file in ("tools/throw_exception.cpp", "libs/hash/include/webcpp/hash/digest.hpp",
                 "libs/hash/include/webcpp/hash/backends/bearssl.hpp",
                 "libs/secure/include/webcpp/secure/detail/wipe.hpp",
                 "third_party/libs/bearssl/inc/bearssl_hash.h"):
        metadata.append(check.sha((options.webcpp / file).read_bytes()) + "  " + file)
    for family in check.COMPILERS:
        metadata.extend(compile_clients(options, family))
    (results / "environment.log").write_bytes(check.encode(metadata))
    generated(work, results)
    validate(work, results)
    measure(work, results)
    check.verify(results, guide=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("work", "webcpp", "boost", "bearssl", "clang"):
        parser.add_argument(name, type=lambda path: Path(path).resolve())
    build(parser.parse_args())
