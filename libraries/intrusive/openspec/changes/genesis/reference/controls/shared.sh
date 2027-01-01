#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Run with Bash on Linux, passing the superproject, Boost headers and a work directory.
set -euo pipefail
W=$(realpath "$1")
BOOST=$(realpath "$2")
mkdir -p "$3"
work=$(mktemp -d "$(realpath "$3")/contracts.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$(dirname "$0")/.."

# Complement the observable SHR-008 trace with an audit of the forwarding bodies.
python3 - source/include/webcpp/intrusive/frontier.hpp <<'PY'
from pathlib import Path
import re
import sys

source = re.sub(r"//[^\n]*", "", Path(sys.argv[1]).read_text())
expected = {
    "append": "append", "append_range": "append_range", "assign_range": "assign_range",
    "root": "root", "carry": "append", "finish": "root",
}
for name, algorithm in expected.items():
    pattern = (r"boost::system::result<\w+>\s+" + name + r"\s*\([^{};]*\)[^{};]*\{"
               r"\s*return\s+webcpp::intrusive::" + algorithm + r"\(\*this[^{};]*\);\s*\}")
    # Both explicit-parent and bound append must use the same free algorithm.
    count = 2 if name == "append" else 1
    if len(re.findall(pattern, source)) != count:
        sys.exit(f"Review forwarding for {name} to {algorithm}")
    print(f"PASS frontier.{name} -> intrusive::{algorithm}")
PY

cxx=${CXX:-g++}
flags=(-std=c++23 -Wall -Wextra -Werror -I./source/include -I"$W/libs/config/include"
       -isystem "$BOOST")
"$cxx" --version | head -n 1
"$cxx" "${flags[@]}" -M controls/shared.cpp > "$work/depends"
if grep -Eq '/webcpp/(crypto|hash|secure|container)(\.hpp|/)' "$work/depends"; then
    echo 'Unexpected library dependency' >&2
    exit 1
fi
echo 'PASS independent of hash, secure, crypto and container'

export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1
printf 'PASS SHR-%03d\n' {1..9} > "$work/expected"
run_mode() {
    local mode=$1
    shift
    echo "MODE $mode"
    "$cxx" "${flags[@]}" "$@" controls/shared.cpp -o "$work/$mode"
    "$work/$mode" | tee "$work/results"
    diff -u "$work/expected" "$work/results"
}
run_mode exceptions -O2
run_mode no-exceptions -O2 -fno-exceptions "$W/tools/throw_exception.cpp"
run_mode sanitizers -O0 -fno-omit-frame-pointer -no-pie -fsanitize=address,undefined

# Move each directory publication into the next (guard) slot in a disposable
# model copy. Compilation must succeed, then the test must detect corrupted peaks.
cp controls/shared.cpp controls/shared_contracts.hpp "$work"
sed 's/slots\[6 - 2 \* level\] = value;/slots[7 - 2 * level] = value;/' \
    controls/shared_models.hpp > "$work/shared_models.hpp"
"$cxx" "${flags[@]}" -O0 "$work/shared.cpp" -o "$work/shifted"
if "$work/shifted" > "$work/faults" 2>&1; then
    echo 'Undetected publication into a guard slot' >&2
    exit 1
fi
grep -Fq 'buffer[i] == 0' "$work/faults"
grep -Fq '*ptr == peaks[n][h]' "$work/faults"
echo 'PASS wrong publication detected by guard and peak assertions'
