#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

source config.sh gcc-o2
mkdir -p "$S/verify"
for op in base automatic hint natural; do
    echo "VARIANT($op)" >>"$S/verify/verify.inc"
    extra=()
    if [[ $op == hint ]]; then extra+=(-DRESERVE_HINT); fi
    "$CXX" "${flags[@]}" "${extra[@]}" -I"$S/$op/include" "-Dbencode=bc_$op" \
        "-DDESCRIBE=describe_$op" -c describe.cpp -o "$S/verify/$op.o"
done
"$CXX" -std=c++23 -O2 -I"$S/verify" verify.cpp "$S"/verify/*.o -o "$S/verify/check"
"$S/verify/check" "$LT"/test/test_torrents/*.torrent > "$D/data/verify.txt"
"$CXX" "${flags[@]}" -UNDEBUG -I"$S/automatic/include" edge.cpp -o "$S/edge-automatic"
"$S/edge-automatic" > "$D/data/edge-automatic.txt"
"$CXX" "${flags[@]}" -no-pie -Wl,--gc-sections cross.cpp \
    "$S"/{base,automatic,hint,natural,peer,bdecode,error_code}.o -o "$S/cross"
"$S/cross" "$LT"/test/test_torrents/*.torrent > "$D/data/cross.txt"
cat "$D/data"/{verify,edge-automatic,cross}.txt
