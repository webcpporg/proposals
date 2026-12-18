#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
build=$1
export S="$S/$build" OPT="-O${build: -1}"
export CXX=g++
if [[ $build == clang-* ]]; then export CXX="$C"; fi
mkdir -p "$S"
flags=(-std=c++23 "$OPT" -g -DNDEBUG -ffunction-sections -fdata-sections
       -I"$X/libs/config/include" -isystem "$B" -DTORRENT_USE_RTC=0
       -I"$S/matched" -I"$LT/include")
