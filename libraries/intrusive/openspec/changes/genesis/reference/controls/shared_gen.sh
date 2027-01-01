#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Run the supplemental generic controls with native GCC and Clang.
set -euo pipefail
W=$(realpath "$1")
BOOST=$(realpath "$2")
mkdir -p "$3"
work=$(mktemp -d "$(realpath "$3")/generic.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$(dirname "$0")/.."
flags=(-std=c++23 -Wall -Wextra -Werror -I./source/include -I"$W/libs/config/include"
       -isystem "$BOOST")
printf 'PASS %s\n' GEN-004 GEN-009 GEN-013 GEN-014 GEN-016 GEN-017 GEN-023 GEN-024 GEN-030 \
    > "$work/expected"
run_mode() {
    local mode=$1
    shift
    echo "MODE $mode"
    "$compiler" "${flags[@]}" "$@" controls/shared_gen.cpp -o "$work/test"
    "$work/test" > "$work/output"
    cat "$work/output"
    diff -u "$work/expected" "$work/output"
}
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1
compiler=${CXX:-g++}
"$compiler" --version | head -1
run_mode exceptions -O2
run_mode no-exceptions -O2 -fno-exceptions "$W/tools/throw_exception.cpp"
run_mode sanitizers -O0 -fno-omit-frame-pointer -no-pie -fsanitize=address,undefined
compiler=${CLANGXX:-clang++}
"$compiler" --version | head -1
run_mode exceptions -O2
run_mode no-exceptions -O2 -fno-exceptions "$W/tools/throw_exception.cpp"
