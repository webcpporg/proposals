#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Arguments are superproject root, Boost headers, native BearSSL archive and output directory.
set -euo pipefail
project=$(realpath "$1")
boost_include=$(realpath "$2")
archive=$(realpath "$3")
mkdir -p "$4"
build=$(realpath "$4")
cd "$(dirname "$0")/.."
args=(-std=c++23 -Wall -Wextra -Wpedantic -Werror -O1 -Isource/include -Isource/example
      -I"$project/libs/config/include" -I"$project/libs/hash/include"
      -I"$project/libs/secure/include" -isystem "$boost_include")
for mode in -fexceptions -fno-exceptions; do
    support=()
    if test "$mode" = -fno-exceptions; then
        support=("$project/tools/throw_exception.cpp")
    fi
    g++ "${args[@]}" "$mode" controls/extra.cpp "${support[@]}" -o "$build/extra"
    "$build/extra"
    echo "PASS extra $mode"
    g++ "${args[@]}" "$mode" -DWEBCPP_HASH_HAS_BEARSSL=1 -DWEBCPP_HASH_HAS_OPENSSL=1 \
        -isystem "$project/third_party/libs/bearssl/inc" controls/comparison.cpp \
        "${support[@]}" "$archive" -lcrypto -o "$build/comparison"
    "$build/comparison"
    echo "PASS comparison $mode"
done
