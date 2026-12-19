#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
: "${WEBCPP:?WebCPP root}" "${BOOST:?Boost 1.93.0 source root}"
out=$(realpath -m "$1")
mkdir -p "$out"
g++ --version | head -1
flags=(-std=c++23 -I../source/include -I"$WEBCPP/libs/config/include" -isystem "$BOOST"
    -O0 -g0 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
export ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1
for test in contract all fuzz_smoke adapters output events views mapping; do
    files=("../source/test/$test.cpp")
    if [[ $test == fuzz_smoke ]]; then files+=(../source/test/fuzz.cpp); fi
    echo "Running ${files[*]}"
    g++ "${flags[@]}" -I"$WEBCPP/libs/codecs/include" -I"$WEBCPP/libs/secure/include" \
        "${files[@]}" -o "$out/$test"
    "$out/$test"
    echo "$test passed"
done
g++ "${flags[@]}" property.cpp ../source/test/fuzz.cpp -o "$out/property"
"$out/property"
