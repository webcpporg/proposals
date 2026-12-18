#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
g++ -std=c++23 pmu.cpp -o "$S/pmu"
"$S/pmu" > "$D/data/pmu.txt" 2>&1 || true
{
    uname -srmo
    grep -m1 'model name' /proc/cpuinfo
    g++ --version | sed -n '1p'
    "$C" --version | sed -n '1p'
    "${VALGRIND:-valgrind}" --version
    grep '^#define BOOST_VERSION ' "$B/boost/version.hpp"
    echo "CPU $CPU, random seeds 193 311 572 919 2301"
    echo "libtorrent $(git -C "$LT" rev-parse HEAD)"
    (cd "$LT" && sha256sum src/{bdecode,error_code}.cpp include/libtorrent/bdecode.hpp \
        test/test_torrents/{large,v2_hybrid,v2_multiple_files}.torrent)
    echo "WebCPP Config"
    (cd "$X/libs/config" && find include -name '*.hpp' -print0 | sort -z | xargs -0 sha256sum)
    echo "Baseline $BASE_REVISION"
    (cd "$BASE_INCLUDE" && find . -name '*.hpp' -print0 | sort -z | xargs -0 sha256sum)
    echo "Current source in proposals checkout $(git -C "$L" rev-parse HEAD)"
    (cd "$L" && sha256sum bench/{heap.cpp,cases.hpp} &&
        find include -name '*.hpp' -print0 | sort -z | xargs -0 sha256sum)
    echo "Study sources"
    sha256sum *.cpp *.hpp *.py *.sh ../measurements.py
} > "$D/data/environment.txt"
