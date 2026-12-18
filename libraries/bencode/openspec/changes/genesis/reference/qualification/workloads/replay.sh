#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
: "${X:?WebCPP root}" "${B:?Boost root}" "${LT:?libtorrent checkout}" "${WASI_SDK:?wasi-sdk root}"
q=${Q:-$(realpath ..)}
src="$q/views/experiments"
out=${1:?Fresh absolute output directory}
test "$(git -C "$LT" rev-parse HEAD)" = 87b77c039e98200e0e7625ddc5bdc55b44c7f2c1
mkdir -p "$out/fixtures"
cp "$LT/test/test_torrents/"{large,v2_multiple_files,v2_hybrid}.torrent "$out/fixtures/"
flags=(-std=c++23 -O3 -DNDEBUG -I"$q/../source/include" -I"$X/libs/config/include"
       -isystem "$B" -I"$src")
g++ --version | sed -n '1p'
"$WASI_SDK/bin/clang++" --version | sed -n '1p'
wasmtime --version
for lane in native wasip2 wasip3; do
    link=()
    if [[ $lane == native ]]; then
        compiler=(g++)
        program="$out/native"
    else
        compiler=("$WASI_SDK/bin/clang++" "--target=wasm32-$lane"
                  -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false)
        link=(-lunwind)
        program="$out/$lane.wasm"
    fi
    for mode in automatic hint; do
        opts=("-DFACTORY=make_$mode" "-DLABEL=\"$mode\"")
        if [[ $mode == hint ]]; then opts+=(-DRESERVE_HINT); fi
        "${compiler[@]}" "${flags[@]}" "${opts[@]}" -c "$src/web.cpp" -o "$out/$lane-$mode.o"
    done
    "${compiler[@]}" "${flags[@]}" replay.cpp "$out/$lane-automatic.o" "$out/$lane-hint.o" "${link[@]}" -o "$program"
    if [[ $lane == native ]]; then
        "$program" "$out/fixtures" >"$out/$lane.trace"
        awk -F, '$1=="gcc-o3" && $3=="build" && $4=="automatic" {print $2 "," $5 "," $6}' \
            "$q/views/summary.csv" >"$out/expected.csv"
        awk -F, 'NF != 3 + 6*$3 {exit 1} {print $1 "," $2 "," $3}' \
            "$out/native.trace" >"$out/observed.csv"
        cmp "$out/expected.csv" "$out/observed.csv"
    else
        opts=()
        if [[ $lane == wasip3 ]]; then
            opts=(-S p3 -W component-model-async=y -W component-model-threading=y)
        fi
        wasmtime run "${opts[@]}" --dir "$out/fixtures::fixtures" "$program" fixtures >"$out/$lane.trace"
        cmp "$out/native.trace" "$out/$lane.trace"
    fi
    awk -F, -v lane="$lane" '{bytes+=$2; nodes+=$3}
        END {printf "%s passed, %d inputs, %d bytes, %d nodes per growth policy\n",lane,NR,bytes,nodes}' \
        "$out/$lane.trace"
done
