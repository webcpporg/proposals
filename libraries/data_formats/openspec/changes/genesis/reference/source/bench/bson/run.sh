#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build the native benchmark in release mode and run it.
# Usage: bash run.sh OUTPUT_DIRECTORY [run|--check]
set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${WIRE:?Set WIRE to the Wire source tree (its include directory is used)}"
: "${CXX:=clang++}"
out=${1:?Pass an output directory}
mode=${2:-run}
[[ "$mode" == run || "$mode" == --check ]] || { echo "Expected run or --check" >&2; exit 2; }
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")"
grep -q '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
flags=(-std=c++23 -O3 -DNDEBUG -I../include -I"$WIRE/include" -I"$WEBCPP/libs/config/include"
       -isystem "$BOOST")
{
    "$CXX" --version
    uname -srm
    if command -v sysctl >/dev/null; then sysctl -n machdep.cpu.brand_string 2>/dev/null || true; fi
    printf 'Boost 1.93.0\nFlags'
    printf ' %q' "${flags[@]}"
    printf '\n'
} >"$out/environment.txt"
"$CXX" "${flags[@]}" native.cpp -o "$out/native"
"$out/native" --check
if [[ "$mode" == --check ]]; then exit 0; fi
"$out/native" >"$out/results.csv"
cat "$out/results.csv"
