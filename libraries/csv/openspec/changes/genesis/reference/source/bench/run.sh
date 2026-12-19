#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build the benchmark in release mode (-O3, NDEBUG) and run it.
# Usage: WEBCPP=<superproject> WIRE=<wire source tree> BOOST=<boost_1_93_0> bash run.sh <out> [--check]
set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${WIRE:?Set WIRE to the Wire source tree, the one with include/webcpp/wire.hpp}"
: "${CXX:=clang++}"
out=${1:?Pass an output directory}
mode=${2:-run}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")"
flags=(-std=c++23 -O3 -DNDEBUG -I../include -I"$WIRE/include" -I"$WEBCPP/libs/config/include"
       -I"$WEBCPP/libs/codecs/include" -I"$WEBCPP/libs/secure/include" -isystem "$BOOST")
objects=()
for src in "$BOOST"/libs/charconv/src/*.cpp; do
    obj="$out/$(basename "$src" .cpp).o"
    "$CXX" "${flags[@]}" -DBOOST_CHARCONV_SOURCE -c "$src" -o "$obj"
    objects+=("$obj")
done
{
    "$CXX" --version | head -1
    uname -srm
    printf 'Flags'
    printf ' %q' "${flags[@]}"
    printf '\n'
} >"$out/environment.txt"
"$CXX" "${flags[@]}" native.cpp "${objects[@]}" -o "$out/native"
"$out/native" --check
if [[ "$mode" == --check ]]; then
    exit 0
fi
"$out/native" >"$out/timing.csv"
cat "$out/timing.csv"
