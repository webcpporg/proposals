#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
: "${BOOST:?Set BOOST to the extracted Boost 1.93.0 release}"
: "${WEBCPP:?Set WEBCPP to the WebCPP superproject}"
: "${WIRE:?Set WIRE to the Wire source directory with include/}"
: "${CXX:=g++}"
out=${1:?Pass an output directory}
mode=${2:-run}
[[ "$mode" == run || "$mode" == --check ]] || { echo "Expected run or --check" >&2; exit 2; }
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")"
grep -q '^#define BOOST_VERSION 109300$' "$BOOST/boost/version.hpp"
flags=(-std=c++23 -O2 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections
       -I../include -I"$WEBCPP/libs/config/include" -I"$WEBCPP/libs/codecs/include"
       -I"$WEBCPP/libs/secure/include" -I"$WIRE/include" -isystem "$BOOST")
peer=()
version=none
if [[ -n ${LIBTORRENT:-} ]]; then
    version=$(git -C "$LIBTORRENT" rev-parse HEAD)
    [[ $version == 87b77c039e98200e0e7625ddc5bdc55b44c7f2c1 ]] ||
        { echo "Expected libtorrent v2.1.3" >&2; exit 2; }
    flags+=(-DBENCH_LIBTORRENT -DTORRENT_USE_RTC=0 -I"$LIBTORRENT/include")
    for file in bdecode entry error_code; do
        "$CXX" "${flags[@]}" -c "$LIBTORRENT/src/$file.cpp" -o "$out/$file.o"
        peer+=("$out/$file.o")
    done
fi
{
    "$CXX" --version
    uname -srmo
    if command -v lscpu >/dev/null; then LC_ALL=C lscpu | grep -E '^(Model name|CPU\(s\)|Architecture):'; fi
    printf 'Boost 1.93.0\nlibtorrent %s\nFlags' "$version"
    printf ' %q' "${flags[@]}"
    printf '\n'
    sha256sum native.cpp cases.hpp heap.cpp tables.py run.sh
    find ../include -name '*.hpp' -print0 | sort -z | xargs -0 sha256sum
    find "$WIRE/include" -name '*.hpp' -print0 | sort -z | xargs -0 sha256sum
} >"$out/environment.txt"
"$CXX" "${flags[@]}" native.cpp "${peer[@]}" -o "$out/native"
"$CXX" "${flags[@]}" -DCOUNT_HEAP native.cpp heap.cpp "${peer[@]}" -o "$out/heap"
"$out/native" --check
"$out/heap" --check
if [[ "$mode" == --check ]]; then exit 0; fi
"$out/heap" >"$out/allocations.csv"
"$out/native" >"$out/timing.csv"
python3 tables.py "$out"
