#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build the native benchmark in release mode (-O3 -DNDEBUG), verify every
# operation, then time them. Usage: run.sh OUTPUT_DIRECTORY [--check]
set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${WIRE:?Set WIRE to the include directory of the Wire library}"
: "${CXX:=clang++}"
out=${1:?Pass an output directory}
mode=${2:-run}
[[ "$mode" == run || "$mode" == --check ]] || { echo "Expected run or --check" >&2; exit 2; }
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")"
grep -q '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
flags=(-std=c++23 -O3 -DNDEBUG -I../include -I"$WIRE" -I"$WEBCPP/libs/config/include"
       -isystem "$BOOST")
{
    "$CXX" --version
    uname -srm
    printf 'Boost 1.93.0\nFlags'
    printf ' %q' "${flags[@]}"
    printf '\n'
    shasum -a 256 native.cpp run.sh
    find ../include -name '*.hpp' -print0 | sort -z | xargs -0 shasum -a 256
} >"$out/environment.txt"
"$CXX" "${flags[@]}" native.cpp -o "$out/native"
"$out/native" --check
if [[ "$mode" == --check ]]; then exit 0; fi
"$out/native" >"$out/timing.csv"
