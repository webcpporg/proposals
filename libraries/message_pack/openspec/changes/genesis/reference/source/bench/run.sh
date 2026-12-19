#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build the benchmark in release mode (-O3) and run it once as a check, then
# timed. WEBCPP is a superproject whose libs/ holds config, wire and
# message_pack; BOOST is an extracted Boost 1.93.0 release.
set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${CXX:=c++}"
# CXX may hold arguments, such as "xcrun clang++".
read -r -a cxx <<<"$CXX"
out=${1:?Pass an output directory}
mode=${2:-run}
[[ "$mode" == run || "$mode" == --check ]] || { echo "Expected run or --check" >&2; exit 2; }
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")"
grep -q '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
flags=(-std=c++23 -O3 -DNDEBUG -I../include -I"$WEBCPP/libs/config/include"
       -I"$WEBCPP/libs/wire/include" -isystem "$BOOST")
{
    "${cxx[@]}" --version
    uname -srm
    printf 'Boost 1.93.0\nFlags'
    printf ' %q' "${flags[@]}"
    printf '\n'
} >"$out/environment.txt"
"${cxx[@]}" "${flags[@]}" native.cpp -o "$out/native"
"$out/native" --check
if [[ "$mode" == --check ]]; then exit 0; fi
"$out/native" >"$out/timing.csv"
cat "$out/timing.csv"
