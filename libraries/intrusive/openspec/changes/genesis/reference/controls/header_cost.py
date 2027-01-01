# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Measure the same translation unit with granular and umbrella headers."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import csv
import statistics
import resource
import subprocess
import sys

SOURCE = Path(__file__).resolve().parents[1] / "source"
PROGRAM = """
#include <cstddef>
extern "C" std::size_t root_of(std::size_t count) {
    return webcpp::intrusive::perfect_tree(count).root();
}
int main(int argc, char**) {
    return root_of(static_cast<std::size_t>(argc)) == 0 ? 0 : 1;
}
"""
HEADERS = ["intrusive/geometry.hpp", "intrusive.hpp"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("webcpp", type=Path)
    parser.add_argument("boost", type=Path)
    parser.add_argument("--algorithm", action="store_true",
                        help="Compare ordered sizing through four include paths")
    args = parser.parse_args()
    headers = HEADERS
    program = PROGRAM
    if args.algorithm:
        headers = ["intrusive/algorithm/compute_root.hpp", "intrusive/frontier.hpp",
                   "intrusive/algorithm.hpp", "intrusive.hpp"]
        program = PROGRAM.replace("perfect_tree(count).root()", "required_levels(count)")
        program = program.replace("== 0 ?", "== 1 ?")
    samples = {key: [] for key in headers}
    with TemporaryDirectory() as folder:
        work = Path(folder)
        source = work / "client.cpp"
        actual = work / "client"
        flags = ["g++", "-std=c++23", "-O3", "-DNDEBUG", "-fno-exceptions",
                 "-isystem", args.boost, "-I", SOURCE / "include",
                 "-I", args.webcpp / "libs/config/include"]
        output = csv.writer(sys.stdout, lineterminator="\n")
        output.writerow(["header", "samples", "median_cpu_ns", "binary_bytes",
                         "stripped_bytes", "text_bytes", "samples_cpu_ns"])
        sizes = {}
        for step in range(6):
            for header in (headers if step % 2 == 0 else reversed(headers)):

                source.write_text("#include <webcpp/" + header + ">\n" + program)
                begin = resource.getrusage(resource.RUSAGE_CHILDREN)
                subprocess.run([*flags, source, "-o", actual], check=True)
                end = resource.getrusage(resource.RUSAGE_CHILDREN)
                elapsed = (end.ru_utime - begin.ru_utime) + (end.ru_stime - begin.ru_stime)
                subprocess.run([actual], check=True)
                if step:
                    samples[header].append(round(elapsed * 10**9))
                file_size = actual.stat().st_size
                text_size = subprocess.check_output(["size", actual], text=True).splitlines()[1]
                subprocess.run(["strip", actual], check=True)
                sizes[header] = file_size, actual.stat().st_size, int(text_size.split()[0])
        for header, data in samples.items():
            output.writerow([header, len(data), statistics.median(data), *sizes[header],
                             " ".join(map(str, data))])


if __name__ == "__main__":
    main()
