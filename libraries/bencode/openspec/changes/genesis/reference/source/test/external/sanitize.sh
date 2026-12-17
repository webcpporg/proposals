#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
SOURCE="$(cd "$(dirname "$0")/../.." && pwd)"
: "${BOOST_INCLUDE:?absolute path to Boost 1.92.0 headers}"
: "${WEBCPP_ROOT:?absolute path to WebCPP with config, codecs and secure initialized}"
out=$(mktemp -d "$PWD/bencode-check.XXXXXXXX")
echo "Results directory $out"
flags=(-std=c++20 -Wall -Wextra -Wpedantic -fno-omit-frame-pointer
       -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie
       -I"$SOURCE/include" -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_INCLUDE"
       -I"$WEBCPP_ROOT/libs/codecs/include" -I"$WEBCPP_ROOT/libs/secure/include")
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
for file in "$(dirname "$0")/parity.cpp" "$SOURCE"/test/unit/*.cpp "$SOURCE/test/property.cpp"; do
    target="$out/$(basename "$file" .cpp)"
    echo "$target"
    g++ "${flags[@]}" "$file" -o "$target"
    "$target"
done
