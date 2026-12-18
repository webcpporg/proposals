#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

source config.sh "$1"
python3 -B matched.py
"$CXX" "${flags[@]}" -c "$S/matched/bdecode.cpp" -o "$S/bdecode.o"
"$CXX" "${flags[@]}" -c "$LT/src/error_code.cpp" -o "$S/error_code.o"

"$CXX" "${flags[@]}" -c libtorrent.cpp -o "$S/peer.o"
"$CXX" "${flags[@]}" -DCOUNT_HEAP -c "$L/bench/heap.cpp" -o "$S/heap.o"

extra=()
if [[ -n ${VG_INCLUDE:-} ]]; then extra+=(-isystem "$VG_INCLUDE"); fi
objs=("$S"/{base,automatic,hint,natural,peer,bdecode,error_code}.o)
args=("${flags[@]}" -no-pie -Wl,--gc-sections driver.cpp "${objs[@]}")
"$CXX" "${extra[@]}" "${args[@]}" -o "$S/study"
"$CXX" -DCOUNT_HEAP "${args[@]}" "$S/heap.o" -o "$S/heap"
mkdir -p "$D/data/$build"
"$S/study" "$LT/test/test_torrents" policy > "$D/data/$build/acceptance.csv"
"$S/heap" "$LT/test/test_torrents" heap > "$D/data/$build/memory.csv"
echo "$build validated"
