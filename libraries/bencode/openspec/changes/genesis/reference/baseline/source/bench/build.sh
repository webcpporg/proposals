#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
out=${1:?pass an output directory}
mkdir -p "$out"
flags=(-std=c++23 -O2 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections)
build_pair() {
    local name=$1
    shift
    g++ "${flags[@]}" "$@" -o "$out/$name"
    g++ "${flags[@]}" "$@" -DCOUNT_HEAP heap.cpp -o "$out/$name-heap"
}
if [[ -n ${REFS:-} ]]; then
    cd "$REFS"
    for item in lt:87b77c039e98200e0e7625ddc5bdc55b44c7f2c1 temme:8dea2346b88ae7f64bdb8a5b22fb6d83487d1e67 fmt:b6f4ceaed0a0a24ccf575fab6c56dd50ccf6f1a9 expected:95b9cb015fa17baa749c2b396b335906e1596a9e gsl:d6c8af99a1d95b3db36f26b4f22dc3bad89952de; do
        [[ $(git -C "${item%:*}" rev-parse HEAD) == "${item#*:}" ]]
    done
    cd - >/dev/null
    for name in bdecode entry error_code; do
        g++ "${flags[@]}" -DTORRENT_USE_RTC=0 -I"${BOOST_INCLUDE:?}" -I"$REFS/lt/include" \
            -c "$REFS/lt/src/$name.cpp" -o "$out/$name.o"
    done
    build_pair libtorrent -DTORRENT_USE_RTC=0 -I"${BOOST_INCLUDE:?}" -I"$REFS/lt/include" \
        peers.cpp "$out"/{bdecode,entry,error_code}.o
    build_pair fbdtemme -DUSE_TEMME -Dgsl_CONFIG_DEFAULTS_VERSION=1 \
        -Dnsel_CONFIG_SELECT_EXPECTED=nsel_EXPECTED_NONSTD -Dgsl_CONFIG_CONTRACT_CHECKING_OFF -DFMT_HEADER_ONLY \
        -DBENCODE_FROM_CHARS_INTEGER_IMPL=swar -DBENCODE_FROM_CHARS_STRING_IMPL=serial \
        -I"$REFS/temme/include" -I"$REFS/gsl/include" -I"$REFS/expected/include" -I"$REFS/fmt/include" peers.cpp
fi
build_pair webcpp -I../include -I"${CONFIG_INCLUDE:?}" -I"${BOOST_INCLUDE:?}" webcpp.cpp
if [[ -n ${WORKLOADS:-} ]]; then
    build_pair workloads -I../include -I"$CONFIG_INCLUDE" -I"$BOOST_INCLUDE" workloads.cpp
fi
