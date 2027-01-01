#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Run the borrowed-only controls. The shared suite gets no provider include path.
set -euo pipefail
project=$(realpath "$1")
boost_include=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
cd "$(dirname "$0")/.."
common=(-std=c++23 -Wall -Wextra -Werror -Isource/include -I"$project/libs/config/include" -isystem "$boost_include")
digest_include=$(realpath "$4")
provider=(-Isource/example -I"$digest_include" -I"$project/libs/secure/include")
inputs=(controls/borrowed.cpp controls/borrowed_other.cpp)
# The public umbrella must come from the clean dependency export.
if grep -Eh '^#include <webcpp/hash/' "$digest_include/webcpp/hash.hpp" |
   grep -Ev '^#include <webcpp/hash/(backends/)?(algorithms|argon2|hash2|bcrypt|blake2b_subkey|byte_pieces|checksums|config|digest|error|hkdf|hmac|kdf|kdf_standards|mac|pbkdf2|xkcp|keccak|blake3|bearssl|sodium|openssl|botan|scrypt)\.hpp>$'; then
    exit 1
fi
echo 'PASS pinned public digest dependencies in the client'
sha256sum "${inputs[@]}" source/example/intrusive/examples/{bitcoin,support}/*.hpp controls/borrowed.sh
for target in gcc clang wasip2 wasip3 emscripten; do
    exe="$out/$target"
    run=()
    flags=(-O2)
    case "$target" in
        gcc) compiler=g++ ;;
        clang) compiler="$project/.local/emsdk/upstream/bin/clang++"
               flags+=(--target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr --ld-path=/usr/bin/ld) ;;
        wasip*) compiler="$project/.local/wasi-sdk/bin/clang++"
                flags+=("--target=wasm32-$target")
                exe+=.wasm
                run=("$project/tools/boost/asio-$target/run.sh") ;;
        emscripten) compiler="$project/.local/emsdk/upstream/emscripten/em++"
                    flags+=(-sENVIRONMENT=node)
                    exe+=.js
                    run=("$project/.local/emscripten/node") ;;
    esac
    "$compiler" --version | head -1
    for mode in on off; do
        args=()
        if [[ $mode = off ]]; then
            args=(-DEXPECT_EXCEPTIONS=0 -fno-exceptions "$project/tools/throw_exception.cpp")
        elif [[ $target = emscripten ]]; then
            args=(-DEXPECT_EXCEPTIONS=1 -fwasm-exceptions)
        elif [[ $target = wasip* ]]; then
            args=(-DEXPECT_EXCEPTIONS=1 -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false -lunwind)
        else
            args=(-DEXPECT_EXCEPTIONS=1 -fexceptions)
        fi
        echo "RUN $target exceptions=$mode"
        "$compiler" "${common[@]}" "${flags[@]}" "${args[@]}" "${provider[@]}" "${inputs[@]}" -o "$exe"
        "${run[@]}" "$exe"
        if [[ $target = wasip* || $target = emscripten ]]; then
            "$compiler" "${common[@]}" "${flags[@]}" "${args[@]}" controls/shared.cpp -o "$exe"
            "${run[@]}" "$exe"
        fi
    done
done
g++ "${common[@]}" "${provider[@]}" -O0 -fno-omit-frame-pointer -no-pie -fsanitize=address,undefined \
    "${inputs[@]}" -o "$out/sanitizers"
echo 'CHECK gcc sanitizers'
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 "$out/sanitizers"
echo 'PASS all borrowed configurations'
