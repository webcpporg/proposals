#!/usr/bin/env bash
# Run from this directory. Either set BOOST_ROOT (the directory above boost/)
# to unpacked 1.93.0 headers, or supply -I.../include flags for modular Boost.
# Pick an allowed logical CPU with CPU=... to request affinity.
set -euo pipefail
flags=(-std=c++23 -O3 -DNDEBUG -Wall -Wextra)
if [[ -n ${BOOST_ROOT:-} ]]; then flags+=("-I$BOOST_ROOT"); fi
build_dir=$(mktemp -d ../map-run.XXXXXXXX)
"${CXX:-g++}" "${flags[@]}" "$@" bench.cpp -o "$build_dir/bench"
if [[ -n ${CPU:-} ]]; then
    taskset -c "$CPU" "$build_dir/bench" > "$build_dir/samples.csv"
else
    "$build_dir/bench" > "$build_dir/samples.csv"
fi
python3 summarize.py < "$build_dir/samples.csv" > "$build_dir/summary.csv"
printf 'Measurements and summary in %s\n' "$build_dir"
cat "$build_dir/summary.csv"
