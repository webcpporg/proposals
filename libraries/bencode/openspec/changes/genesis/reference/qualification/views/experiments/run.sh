#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
cd "$(dirname "$0")"
export LC_ALL=C PYTHONOPTIMIZE=0
: "${X:?WebCPP superproject}" "${B:?Boost 1.93.0}" "${LT:?libtorrent 2.1.3 checkout}"
: "${S:?Fresh absolute scratch path}" "${D:?Fresh absolute report path}"
export CPU=${CPU:-2} JOBS=${JOBS:-4} C=${C:-clang++}
export L="$(realpath ../../../source)"
export BASE_INCLUDE="$S/before/include"
export BASE_REVISION=474d1727d7c09926747466c8484ba4d8043f920e
builds=(gcc-o2 clang-o3 gcc-o3 clang-o2)
case "${1:-}" in
    --check) builds=(gcc-o2) ;;
    "") ;;
    *) echo "Usage: bash run.sh [--check]" >&2; exit 2 ;;
esac
for path in "$X" "$B" "$LT" "$S" "$D"; do
    [[ "$path" = /* ]] || { echo "Expected absolute path: $path" >&2; exit 2; }
done
[[ ! -e "$S" && ! -e "$D" && "$S" != "$D" ]] ||
    { echo "Choose two new, separate output paths." >&2; exit 2; }
test -f "$X/libs/config/include/webcpp/config.hpp"
grep -q '^#define BOOST_VERSION 109300$' "$B/boost/version.hpp"
test "$(git -C "$LT" rev-parse HEAD)" = 87b77c039e98200e0e7625ddc5bdc55b44c7f2c1
git -C "$LT" diff --quiet HEAD -- src include test/test_torrents
repo=$(git -C "$L" rev-parse --show-toplevel)
mkdir -p "$BASE_INCLUDE" "$D/data"
git -C "$repo" archive "$BASE_REVISION:${L#"$repo"/}/include" | tar -x -C "$BASE_INCLUDE"
if [[ ${1:-} != --check ]]; then bash environment.sh; fi

for b in "${builds[@]}"; do
    for op in base automatic hint natural; do echo "$b $op"; done
done | xargs -P "$JOBS" -n2 bash web.sh
printf '%s\n' "${builds[@]}" | xargs -P "$JOBS" -n1 bash build-peer.sh
for b in "${builds[@]}"; do
    cmp "$D/data/gcc-o2/acceptance.csv" "$D/data/$b/acceptance.csv"
    diff -qr "$S/$b/automatic/include" "$S/$b/hint/include"
done
bash verify.sh
if [[ ${1:-} == --check ]]; then exit 0; fi

bash native.sh
printf '%s\n' "${builds[@]}" | xargs -P "$JOBS" -n1 bash count.sh
python3 -B report.py
python3 -B ../measurements.py collect "$D"
