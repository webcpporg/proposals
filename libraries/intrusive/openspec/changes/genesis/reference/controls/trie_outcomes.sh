#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
# Run with Clang and matching llvm-cov and llvm-profdata on PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${WEBROOT:?Set WEBROOT to the superproject}"
: "${BOOST_INCLUDE:?Set BOOST_INCLUDE to the Boost headers directory}"
: "${PROFILE_RT:?Set PROFILE_RT to libclang_rt.profile-x86_64.a}"
out=${1:?Supply a fresh output directory}
mkdir "$out"
cc=(clang++ --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr)
flags=(-std=c++23 -O0 -fno-exceptions -Wall -Wextra -Werror -isystem "$BOOST_INCLUDE"
       -Isource/include -Isource/example -I"$WEBROOT/libs/config/include"
       -I"$WEBROOT/libs/secure/include" -I"$WEBROOT/libs/hash/include")
files=()
"${cc[@]}" "${flags[@]}" -c "$WEBROOT/tools/throw_exception.cpp" -o "$out/shim.o"
for src in source/test/{radix_test,radix_tree,prefix,compressed_sparse,bit_vector,bucket_tree,bucket_allocation,succinct,succinct_allocation}.cpp \
           controls/{trie_edges,bucket_extremes,trie_height,succinct_images,dictionary_outcomes,compressed_outcomes}.cpp; do
    file="$out/$(basename "$src" .cpp)"
    echo "$src"
    "${cc[@]}" "${flags[@]}" -fprofile-instr-generate -fcoverage-mapping -c "$src" -o "$file.o"
    "${cc[@]}" --ld-path=/usr/bin/ld "$file.o" "$out/shim.o" -Wl,-u,__llvm_profile_runtime "$PROFILE_RT" -ldl -lpthread -o "$file"
    LLVM_PROFILE_FILE="$file.profraw" "$file"
    test -s "$file.profraw"
    files+=("$file")
done
for file in "${files[@]}"; do
    llvm-profdata merge -sparse "$file.profraw" -o "$file.profdata"
    llvm-cov export --skip-functions -instr-profile="$file.profdata" "$file" \
        "$PWD"/source/include/webcpp/intrusive/{algorithm/prefix,bit_vector,bucket_tree,compressed_sparse,radix,succinct}.hpp > "$file.json"
done
python3 -B controls/trie_outcomes.py "$out/report.csv" "${files[@]/%/.json}"
