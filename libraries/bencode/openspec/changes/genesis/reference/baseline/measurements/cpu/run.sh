#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
set -euo pipefail
src=${SRC:?set SRC to the Bencode source root}
cpu=${CPU:?choose an available logical CPU}
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?choose a fresh output directory}
mkdir -p "$out"
flags=(-std=c++23 -O2 -g -no-pie -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections)
taskset -c "$cpu" g++ "${flags[@]}" -I"$src/include" -I"$src/bench" \
    -I"${CONFIG_INCLUDE:?set CONFIG_INCLUDE to the Config include directory}" \
    -I"${BOOST_INCLUDE:?set BOOST_INCLUDE to the directory containing boost}" \
    "$here/profile.cpp" -ldl -o "$out/profile"
cd "$out"
taskset -c "$cpu" ./profile > raw.csv
taskset -c "$cpu" python3 "$here/summarize.py"
