#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
: "${X:?WebCPP root}" "${B:?Boost 1.93.0 source root}"
: "${CHROME:?Chrome for Testing}" "${FIREFOX:?Playwright Firefox}"
out=$(realpath "$1")
test -s "$out/native.trace"
src=../views/experiments
flags=(-std=c++23 -O3 -DNDEBUG -fwasm-exceptions -I"$src" -I../../source/include
       -I"$X/libs/config/include" -isystem "$B")
em++ "${flags[@]}" -DFACTORY=make_automatic '-DLABEL="automatic"' -c "$src/web.cpp" -o "$out/web.o"
em++ "${flags[@]}" -DFACTORY=make_hint '-DLABEL="hint"' -DRESERVE_HINT -c "$src/web.cpp" -o "$out/hint.o"
fixtures=()
for file in large v2_hybrid v2_multiple_files; do
    fixtures+=(--embed-file "$out/fixtures/$file.torrent@/fixtures/$file.torrent")
done
em++ "${flags[@]}" replay.cpp "$out/web.o" "$out/hint.o" -sENVIRONMENT=node,web \
    -sEXIT_RUNTIME=1 "${fixtures[@]}" -o "$out/replay.js"
node "$out/replay.js" /fixtures > "$out/node.trace"
cmp "$out/native.trace" "$out/node.trace"
python3 -B compare.py "$out"
