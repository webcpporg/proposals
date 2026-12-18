#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
: "${WEBCPP:?Path to WebCPP}" "${BOOST:?Boost 1.93.0 source root}"
out=$(realpath -m "$1")
mkdir -p "$out"
em++ --version > "$out/compiler.txt"
flags=(-std=c++23 -O3 -DNDEBUG -fno-exceptions -Wall -Wextra -Wpedantic -Werror
    -I../../../source/include -I"$WEBCPP/libs/config/include" -isystem "$BOOST"
    -sMODULARIZE=1 -sEXPORT_NAME=createBencode -sENVIRONMENT=web -sFILESYSTEM=0
    -sINITIAL_MEMORY=16777216 -sALLOW_MEMORY_GROWTH=0
    -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sEXPORTED_FUNCTIONS=_malloc,_free --no-entry)
em++ "${flags[@]}" bridge.cpp "$WEBCPP/tools/throw_exception.cpp" -o "$out/bridge.js"
if [[ ${2:-} != --wasm-only ]]; then
    mkdir -p "$out/peer"
    cp package.json package-lock.json bundle.mjs "$out/peer/"
    (cd "$out/peer" && npm ci --ignore-scripts --no-fund --no-audit &&
        npm run build -- "$out/bencode.js")
fi
