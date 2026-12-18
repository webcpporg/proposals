#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
build=$1
raw="$S/$build/dumps"
out="$D/data/$build"
mkdir -p "$raw"
"${VALGRIND:-valgrind}" --tool=callgrind --collect-atstart=no --callgrind-out-file="$raw/callgrind.%p" \
    "$S/$build/study" "$LT/test/test_torrents" count >"$raw/labels.csv" 2>"$raw/driver.log"
python3 -B counts.py "$raw" "$out"
