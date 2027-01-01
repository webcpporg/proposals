# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare only the instructions of the same no-hash function, independently of ELF layout."""
import argparse
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from header_cost import HEADERS, PROGRAM, SOURCE


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("webcpp", type=Path)
    parser.add_argument("boost", type=Path)
    parser.add_argument("--clang", type=Path)
    args = parser.parse_args()
    compilers = [["g++"]]
    if args.clang:
        compilers.append([args.clang, "--target=x86_64-linux-gnu", "--sysroot=/",
                          "--gcc-toolchain=/usr", "--ld-path=/usr/bin/ld"])
    for compiler in compilers:
        print(subprocess.check_output([compiler[0], "--version"], text=True).splitlines()[0])
        with TemporaryDirectory() as folder:
            work = Path(folder)
            source = work / "client.cpp"
            binary = work / "program"
            flags = [*compiler, "-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions",
                     "-isystem", args.boost, "-I", SOURCE / "include",
                     "-I", args.webcpp / "libs/config/include"]
            bodies = []
            for header in HEADERS:
                source.write_text("#include <webcpp/" + header + ">\n" + PROGRAM)
                subprocess.run([*flags, source, "-o", binary], check=True)
                subprocess.run([binary], check=True)
                text = subprocess.check_output(
                    ["/usr/bin/objdump", "-d", "-Mintel", "--disassemble=root_of", binary], text=True)
                lines = [line.split(":", 1)[1].strip() for line in text.splitlines()
                         if re.match(r"^\s*[0-9a-f]+:\s+", line)]
                if not lines:
                    raise ValueError("No disassembly")
                bodies.append([line.split("\t")[0].strip() for line in lines])
                print(header, "binary bytes", binary.stat().st_size)
                for line in lines:
                    print(line)
            print("Same instruction bytes:", bodies[0] == bodies[1])


if __name__ == "__main__":
    main()
