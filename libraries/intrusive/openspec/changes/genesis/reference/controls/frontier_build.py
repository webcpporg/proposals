# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build independent, local-only ELF probes and measure includes on Linux x86-64."""

import argparse
import csv
from hashlib import sha256
from pathlib import Path
import resource
import subprocess

ROOT = Path(__file__).resolve().parents[1]
HASH2 = ("canonical", "options", "alias", "member", "append", "static", "observed", "direct")
BEAR = ("bear", "bear_direct")
ALL = HASH2 + BEAR
FLAGS = ["-std=c++23", "-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Werror", "-fPIC",
         "-fvisibility=hidden", "-fvisibility-inlines-hidden", "-ffunction-sections",
         "-fdata-sections", "-fstack-usage"]


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def run(*args):
    subprocess.run(args, check=True, cwd=ROOT)


def output(*args):
    return subprocess.check_output(args, text=True, cwd=ROOT).strip()


def cpu():
    child = resource.getrusage(resource.RUSAGE_CHILDREN)
    return child.ru_utime + child.ru_stime


def text_hash(exe):
    raw = exe.with_suffix(".text")
    run("objcopy", "-O", "binary", "--only-section=.text", exe, raw)
    return raw.stat().st_size, digest(raw)


def commands(args):
    yield "gcc", ["g++"]
    yield "clang", [args.clang, "--target=x86_64-linux-gnu", "--sysroot=/",
                    "--gcc-toolchain=/usr"]


def release(args, name, command):
    libs = args.webcpp / "libs"
    flags = FLAGS + ["-I", libs / "hash/include", "-I", libs / "config/include",
                     "-I", libs / "secure/include", "-isystem", args.boost]
    link = ["-Wl,--gc-sections", "-Wl,-z,defs", "-Wl,--exclude-libs,ALL"]
    if name == "clang":
        link.append("--ld-path=/usr/bin/ld")
    if args.mode == "headers":
        include_cost(args, name, command, flags, link)
        return
    if args.mode == "audit":
        # Clang would overwrite the measured object's .su while linking the control.
        flags.remove("-fstack-usage")
    loops = args.work / (name + "-loops.o")
    main = args.work / (name + "-main.o")
    if args.mode != "audit":
        run(*command, *flags, "-c", "controls/frontier_loops.cpp", "-o", loops)
        run(*command, *flags, "-c", "controls/frontier_client.cpp", "-o", main)
    symbols = args.work / "exports.map"
    symbols.write_text("{ global: measure; dimensions; make_corpus; local: *; };\n")
    for model in ALL:
        if args.only and model not in args.only:
            continue
        print(name, model, flush=True)
        prefix = args.work / f"{name}-{model}"
        source = ROOT / "source"
        inc = ["-I", source / "include", "-I", source / "example"]
        archive = []
        if model in BEAR:
            archive = [args.bearssl]
            inc += ["-DWEBCPP_HASH_HAS_BEARSSL=1", "-isystem",
                    args.webcpp / "third_party/libs/bearssl/inc"]
        if args.mode == "audit":
            inspector = prefix.with_suffix(".audit")
            wrap = []
            if model in BEAR:
                wrap = ["-Wl,--wrap=" + method for method in
                        ("br_sha256_init", "br_sha224_update", "br_sha256_out")]
            run(*command, *flags, *inc, "-I", libs / "hash/test", "-DCASE_" + model.upper(),
                "-DWEBCPP_SECURE_TEST_WIPE_RECORD", "controls/frontier_probe.cpp",
                "controls/frontier_audit.cpp", *link, *wrap, *archive, "-o", inspector)
            prefix.with_suffix(".checks").write_text(output(inspector) + "\n")
            continue
        obj = prefix.with_suffix(".o")
        shared = prefix.with_suffix(".so")
        client = prefix.with_suffix(".exe")
        begin = cpu()
        run(*command, *flags, *inc, "-DCASE_" + model.upper(), "-c",
            "controls/frontier_probe.cpp", "-o", obj)
        elapsed = round((cpu() - begin) * 1e9)
        run(*command, *link, "-Wl,--version-script=" + str(symbols), "-shared",
            obj, loops, *archive, "-o", shared)
        run(*command, *link, obj, main, *archive, "-o", client)
        exports = output("nm", "-D", "--defined-only", shared)
        entries = {row.split()[-1] for row in exports.splitlines()}
        if entries != {"dimensions", "measure", "make_corpus"}:
            raise ValueError(exports)
        if output(client) != "2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7":
            raise ValueError(model)
        stripped = prefix.with_suffix(".stripped")
        run("strip", "-o", stripped, client)
        with prefix.with_suffix(".size").open("w") as handle:
            writer = csv.writer(handle, lineterminator="\n")
            writer.writerow([name, model, elapsed, obj.stat().st_size, client.stat().st_size,
                             stripped.stat().st_size, *text_hash(client), *text_hash(shared)])


def include_cost(args, name, command, flags, link):
    headers = ["intrusive/frontier_traits.hpp", "intrusive/algorithm/compute_root.hpp",
               "intrusive/frontier.hpp", "intrusive/basic_tree.hpp",
               "intrusive/incremental_tree.hpp", "intrusive/algorithm.hpp", "intrusive.hpp"]
    client = args.work / "include.cpp"
    exe = args.work / "include.exe"
    with (args.work / (name + "-includes.csv")).open("w") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        for step in range(4):
            for path in headers if step % 2 == 0 else reversed(headers):
                if not (ROOT / "source/include/webcpp" / path).is_file():
                    raise FileNotFoundError(path)
                client.write_text("#include <webcpp/" + path + ">\n"
                                  "int main(int argc,char**) {\n"
                                  "    return webcpp::intrusive::required_levels(argc) != 1;\n"
                                  "}\n")
                begin = cpu()
                run(*command, *flags, "-I", "source/include", client, *link, "-o", exe)
                elapsed = round((cpu() - begin) * 1e9)
                run(exe)
                print(name, path, step, elapsed, flush=True)
                if step:
                    writer.writerow([name, path, step, elapsed, exe.stat().st_size,
                                     *text_hash(exe)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ["work", "webcpp", "boost", "clang", "bearssl"]:
        parser.add_argument(flag, type=Path)
    modes = ["headers", "all", "audit"]
    parser.add_argument("--mode", choices=modes, default="all")
    parser.add_argument("--only", nargs="+", choices=ALL)
    args = parser.parse_args()
    for key in ["work", "webcpp", "boost", "clang", "bearssl"]:
        path = getattr(args, key).absolute()
        setattr(args, key, path)
    args.work.mkdir(parents=True, exist_ok=True)
    for name, command in commands(args):
        print(output(*command, "--version").splitlines()[0], flush=True)
        release(args, name, command)


if __name__ == "__main__":
    main()
