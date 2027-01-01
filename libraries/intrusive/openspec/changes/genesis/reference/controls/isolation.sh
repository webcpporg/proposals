#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Supply the superproject root, Boost include directory and an empty build directory.
set -euo pipefail
W=$(realpath "$1")
BOOST=$(realpath "$2")
R=$(cd "$(dirname "$0")/.." && pwd)
X="$R/source"
mkdir -p "$3"
cd "$3"
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -fno-exceptions -isystem "$BOOST"
       -I"$W/libs/config/include")
# Repeat every header before including the umbrella and reverse the order in a second TU.
for file in "$X"/include/webcpp/intrusive.hpp "$X"/include/webcpp/intrusive/*.hpp "$X"/include/webcpp/intrusive/algorithm/*.hpp "$X"/include/webcpp/intrusive/merkle/*.hpp \
    "$X"/include/webcpp/intrusive/trees/*.hpp "$X"/include/webcpp/intrusive/trees/concepts/*.hpp; do
    printf '#include <%s>\n#include <%s>\n' "${file#"$X/include/"}" "${file#"$X/include/"}"
done > all-headers.cpp
tac all-headers.cpp > reversed.cpp
echo 'int probe_order() { return 0; }' >> reversed.cpp
echo 'int probe_order(); int main() { return probe_order(); }' >> all-headers.cpp
g++ "${flags[@]}" -I"$X/include" all-headers.cpp reversed.cpp \
    "$W/tools/throw_exception.cpp" -o twice
./twice
echo "PASS double inclusion, reversed input order and ODR"
for target in umbrella_test fold_test geometry_test frontier_container merkle_structures; do
    extra=()
    if test "$target" = umbrella_test; then extra=("$X/test/umbrella_other.cpp"); fi
    g++ "${flags[@]}" -I"$X/include" "$X/test/$target.cpp" "${extra[@]}" \
        "$W/tools/throw_exception.cpp" -o "$target"
    "./$target"
    echo "PASS $target without hash/secure/crypto/container"
done
g++ "${flags[@]}" -I"$W/libs/hash/include" -I"$W/libs/secure/include" \
    "$R/controls/hash-client.cpp" "$W/tools/throw_exception.cpp" -o hash-client
./hash-client
echo 'PASS hash without intrusive/container'
