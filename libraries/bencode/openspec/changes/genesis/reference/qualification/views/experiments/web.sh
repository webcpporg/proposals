#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

source config.sh "$1"
op=$2
dir="$S/$op/include"
src="$L/include"
if [[ $op == base ]]; then src="$BASE_INCLUDE"; fi
mkdir -p "$dir"
cp -a "$src/." "$dir/"
if [[ $op == natural ]]; then
    reader="$dir/webcpp/bencode/detail/reader.hpp"
    grep -q 'BOOST_FORCEINLINE void begin_value(' "$reader"
    sed -i 's/BOOST_FORCEINLINE void begin_value(/void begin_value(/' "$reader"
fi
if [[ $op == hint ]]; then flags+=(-DRESERVE_HINT); fi
"$CXX" "${flags[@]}" -I"$dir" "-Dbencode=bc_$op" "-DFACTORY=make_$op" "-DLABEL=\"$op\"" -c web.cpp -o "$S/$op.o"
