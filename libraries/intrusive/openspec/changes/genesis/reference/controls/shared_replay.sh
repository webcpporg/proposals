#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Capture all host contract runs in a new external directory.
set -euo pipefail
project=$(realpath "$1")
boost_include=$(realpath "$2")
mkdir "$3"
out=$(realpath "$3")
cd "$(dirname "$0")/.."
export CLANGXX=${CLANGXX:-clang++}
export LC_ALL=C
inputs=(controls/shared*.{sh,cpp,hpp} source/include/webcpp/intrusive.hpp
        source/include/webcpp/intrusive/*.hpp source/include/webcpp/intrusive/*/*.hpp
        source/include/webcpp/intrusive/trees/concepts/*.hpp)
sha256sum "${inputs[@]}" > "$out/shared-inputs.sha256"
bash controls/shared.sh "$project" "$boost_include" "$out" > "$out/shared-host.log" 2>&1
flags=(-std=c++23 -Wall -Wextra -Werror -O2 -I./source/include
       -I"$project/libs/config/include" -isystem "$boost_include")
{
    "$CLANGXX" --version | sed -n '1,3p'
    echo 'MODE exceptions'
    "$CLANGXX" "${flags[@]}" controls/shared.cpp -o "$out/clang"
    "$out/clang"
    echo 'MODE no-exceptions'
    "$CLANGXX" "${flags[@]}" -fno-exceptions controls/shared.cpp \
        "$project/tools/throw_exception.cpp" -o "$out/clang-no"
    "$out/clang-no"
} > "$out/shared-clang.log" 2>&1
for group in gen top; do
    bash "controls/shared_$group.sh" "$project" "$boost_include" "$out" \
        > "$out/shared-$group.log" 2>&1
done
sha256sum --check --quiet "$out/shared-inputs.sha256"
(cd "$out" && sha256sum shared-*.log >> shared-inputs.sha256)
