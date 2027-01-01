#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Compare the pre-separation include directory to the candidate and a reversed external table.
set -euo pipefail
project=$(realpath "$1")
boost_include=$(realpath "$2")
old_include=$(realpath "$3")
clang_cpp=$(realpath "$4")
mkdir -p "$5"
output=$(realpath "$5")
cd "$(dirname "$0")/.."
old="$old_include/webcpp/intrusive/frontier.hpp"
test -f "$old"
test ! -e "$old_include/webcpp/intrusive/algorithm/append.hpp"
sha256sum "$old" source/include/webcpp/intrusive/frontier.hpp controls/carry.cpp | awk '{print $1}'
args=(-std=c++23 -O3 -DNDEBUG -Wall -Wextra -Werror -isystem "$boost_include"
      -I"$project/libs/config/include" -I"$project/libs/hash/include"
      -I"$project/libs/secure/include" -Isource/example)
for compiler in gcc clang; do
    cmd=(g++)
    if [[ $compiler = clang ]]; then
        cmd=("$clang_cpp" --driver-mode=g++ --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr --ld-path=/usr/bin/ld)
    fi
    "${cmd[@]}" --version | head -1
    for layout in before separated selected reversed; do
        flags=(-Isource/include)
        if [[ $layout = before ]]; then flags=(-I"$old_include"); fi
        if [[ $layout = selected ]]; then flags+=(-DREVIEW_SELECTED); fi
        if [[ $layout = reversed ]]; then flags+=(-DREVIEW_EXTERNAL); fi
        exe="$output/$compiler-$layout"
        "${cmd[@]}" "${flags[@]}" "${args[@]}" controls/carry.cpp -o "$exe"
        "$exe" > "$exe.csv"
        test "$(wc -l < "$exe.csv")" -eq 22
        /usr/bin/objdump -Cd "$exe" > "$exe.asm"
        objcopy -O binary --only-section=.text "$exe" "$exe.text"
        echo "$compiler" "$layout" ".text bytes" "$(wc -c < "$exe.text")" "sha256" "$(sha256sum "$exe.text" | cut -d' ' -f1)"
        if grep -E '\b(call|jmp)[^<]*<webcpp::intrusive::frontier_access<[^>]*.*>::access\(' "$exe.asm"; then
            echo 'Out-of-line access detected'
        else
            echo 'No direct call or jump to a frontier_access selector'
        fi
    done
done
