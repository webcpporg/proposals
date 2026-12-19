#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Build the native benchmark of several Bencode source trees with identical
# release flags, then run them one at a time in rotating order.
# Usage: compare.sh OUT LABEL=SOURCE [LABEL=SOURCE ...]
# SOURCE is a reference source directory with include/ and bench/.
# The first label is the baseline of compare.py.
set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${WIRE:?Set WIRE to the Wire source directory with include/}"
: "${RUNS:=5}"
: "${IDLE_LOAD:=4}"
: "${IDLE_WAIT:=600}"
out=${1:?Pass a new output directory}
shift
(($# > 0)) || { echo "Pass at least one LABEL=SOURCE" >&2; exit 2; }
mkdir "$out"
out=$(cd "$out" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
if [[ -z ${CXX:-} ]]; then
    if command -v xcrun >/dev/null; then CXX="xcrun clang++"; else CXX=c++; fi
fi
grep -q '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
if [[ $(uname -s) == Darwin ]]; then strip=(-Wl,-dead_strip); else strip=(-Wl,--gc-sections); fi
flags=(-std=c++23 -O3 -DNDEBUG -ffunction-sections -fdata-sections "${strip[@]}"
       -I"$WEBCPP/libs/config/include" -I"$WEBCPP/libs/codecs/include"
       -I"$WEBCPP/libs/secure/include" -I"$WIRE/include" -isystem "$BOOST")
labels=()
{
    $CXX --version
    uname -srm
    if [[ $(uname -s) == Darwin ]]; then
        sysctl -n machdep.cpu.brand_string hw.ncpu hw.perflevel0.physicalcpu hw.perflevel1.physicalcpu || true
    fi
    printf 'Boost 1.93.0\nFlags'
    printf ' %q' "${flags[@]}"
    printf '\nRuns %s, idle load below %s\n' "$RUNS" "$IDLE_LOAD"
    shasum -a 256 "$here/compare.sh" "$here/compare.py"
} >"$out/environment.txt"
for spec in "$@"; do
    label=${spec%%=*}
    source=$(cd "${spec#*=}" && pwd)
    labels+=("$label")
    mkdir "$out/$label"
    {
        printf '%s %s\n' "$label" "$source"
        (cd "$source/bench" && shasum -a 256 native.cpp cases.hpp heap.cpp)
        find "$source/include" -name '*.hpp' -print0 | sort -z | xargs -0 shasum -a 256
    } >>"$out/environment.txt"
    $CXX "${flags[@]}" -I"$source/include" "$source/bench/native.cpp" -o "$out/$label/native"
    $CXX "${flags[@]}" -I"$source/include" -DCOUNT_HEAP "$source/bench/native.cpp" \
        "$source/bench/heap.cpp" -o "$out/$label/heap"
    "$out/$label/native" --check
    "$out/$label/heap" --check
    "$out/$label/heap" >"$out/$label/allocations.csv"
done
load() { sysctl -n vm.loadavg 2>/dev/null | awk '{print $2}' || cut -d' ' -f1 /proc/loadavg; }
echo "round,label,load_before,load_after,seconds" >"$out/runs.csv"
for ((round = 1; round <= RUNS; ++round)); do
    for ((i = 0; i < ${#labels[@]}; ++i)); do
        label=${labels[(i + round - 1) % ${#labels[@]}]}
        waited=0
        while awk -v l="$(load)" -v t="$IDLE_LOAD" 'BEGIN { exit !(l >= t) }' &&
            ((waited < IDLE_WAIT)); do
            sleep 10
            waited=$((waited + 10))
        done
        before=$(load)
        start=$(date +%s)
        "$out/$label/native" >"$out/$label/timing-$round.csv"
        echo "$round,$label,$before,$(load),$(($(date +%s) - start))" >>"$out/runs.csv"
    done
done
python3 -B "$here/compare.py" "$out" "${labels[@]}"
