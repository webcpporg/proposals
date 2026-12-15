#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# One temporary build root for all three configurations. No upstream edits.
set -euo pipefail
: "${WEBCPP_ROOT:?Absolute path to a WebCpp source checkout}"
: "${CORE_SOURCE:?Absolute path to the Bitcoin Core source tree}"
: "${CORE_CRYPTO_ARCHIVE:?Absolute path to libbitcoin_crypto.a}"
: "${KERNEL_ARCHIVE:?Absolute path to libbitcoinkernel.a}"
export BOOST_INCLUDE="${BOOST_INCLUDE:-/opt/homebrew/opt/boost/include}"
cd "$(dirname "$0")"
export LINK_ROOT
LINK_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/webcpp-link.XXXXXXXX")"
cp -R Jamroot third_party include bridge.cpp muhash3072.cpp muhash3072_test.cpp test.cpp keyed_test.cpp guard_test.cpp single.cpp macos.exports "$LINK_ROOT/"
cd "$LINK_ROOT"
echo "Build and link maps in $LINK_ROOT"
# B2 5.5.3 adds a retired ld flag to its Darwin speed and space presets.
# Pass optimization and dead stripping explicitly for this toolset.
b2 -a --ignore-site-config --user-config= toolset=darwin cxxstd=20 variant=checked \
    optimization=off cxxflags=-O2 linkflags=-Wl,-dead_strip -j6 -d2 > b2.log 2>&1 || {
    tail -24 b2.log
    exit 1
}
dir="$(dirname "$(find bin -name combined_shared -type f -print -quit)")"
static_dir="$(dirname "$(find bin -name hash_only -type f -print -quit)")"
"$static_dir/hash_only" | tee hash_only.log
"$static_dir/accumulator"
grep -qF 'libbitcoin_crypto.a(muhash.cpp.o)' accumulator.map
if grep -qF 'libbitcoin_crypto.a(muhash.cpp.o)' hash_only.map; then exit 1; fi
echo "PASS MuHash3072 known answers, snapshots, partition arithmetic and selective linkage"
"$static_dir/combined_static" | tee combined_static.log
DYLD_LIBRARY_PATH="$PWD/$dir" "$dir/combined_shared" | tee combined_shared.log
for mode in hash_only combined_static combined_shared; do
    test "$(grep -c '3 known answers' "$mode.log")" = 5
    grep -q '^PASS HMAC' "$mode.log"
    if [[ "$mode" = hash_only ]]; then
        owner=libbitcoin_crypto
        if grep -q 'libbitcoinkernel.a(' "$mode.map"; then exit 1; fi
    else
        owner=libbitcoinkernel
        grep -q '^PASS kernel context' "$mode.log"
        grep -q -F 'libbitcoinkernel.a(context.cpp.o)' "$mode.map"
        if grep -q 'libbitcoin_crypto.a(' "$mode.map"; then exit 1; fi
    fi
    for obj in sha1.cpp.o sha256.cpp.o sha256_arm_shani.cpp.o sha512.cpp.o sha3.cpp.o \
               ripemd160.cpp.o hmac_sha256.cpp.o hmac_sha512.cpp.o siphash.cpp.o; do
        test "$(grep -Fc "($obj)" "$mode.map")" = 1
        grep -q -F "$owner.a($obj)" "$mode.map"
    done
    test "$(grep -c ' __ZN7CSHA2565WriteEPKhm$' "$mode.map")" = 1
    test "$(grep -c ' __Z16SHA256AutoDetectN21sha256_implementation17UseImplementationE$' "$mode.map")" = 1
    if grep -q -F "(aes.cpp.o)" "$mode.map"; then exit 1; fi
    echo "PASS $mode one copy of each primitive from $owner"
done
# The shared client has no built-in SHA implementation. Its dylib exports
# the original C API plus the eight adapter entries, hiding all C++ internals.
nm -gU "$dir/libwebcpp_bitcoin.dylib" > exports.txt
grep -q ' _btck_context_create$' exports.txt
test "$(grep -c ' _webcpp_hash_btc_' exports.txt)" = 8
if grep -vE ' (_btck_|_webcpp_hash_btc_)' exports.txt; then exit 1; fi
nm -m "$dir/combined_shared" > client_symbols.txt
if grep -E 'CSHA2565Write|SHA256AutoDetect' client_symbols.txt; then exit 1; fi
otool -L "$dir/combined_shared" > dependencies.txt
grep -q 'libwebcpp_bitcoin.dylib' dependencies.txt
echo "PASS combined shared library exports the two C interfaces only"

# Keep the global wipe recorder out of the concurrent test program.
flags=(-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -DWEBCPP_HASH_HAS_BITCOIN_CRYPTO=1
       -Iinclude -isystem "$WEBCPP_ROOT/libs/hash/include" -isystem "$WEBCPP_ROOT/libs/config/include"
       -isystem "$WEBCPP_ROOT/libs/secure/include" -isystem "$BOOST_INCLUDE")
/usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" -I"$WEBCPP_ROOT/libs/hash/test" \
    -DWEBCPP_SECURE_TEST_WIPE_RECORD -include support/timing_seam.hpp \
    guard_test.cpp bridge.cpp "$CORE_CRYPTO_ARCHIVE" -o guards
./guards
echo "PASS keyed guard entries and zeroed adapter buffers"
/usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" single.cpp bridge.cpp \
    -Wl,-dead_strip "$CORE_CRYPTO_ARCHIVE" -o single
./single
nm -m single > single_symbols.txt
grep -q 'CSHA2565Write' single_symbols.txt
if grep -E 'CSHA512|CHMAC_SHA|CRIPEMD160|CSipHasher|CSHA15Write|SHA3_256' single_symbols.txt; then exit 1; fi
echo "PASS SHA-256 alone discards other engines"
if /usr/bin/clang++ "${flags[@]}" -UWEBCPP_HASH_HAS_BITCOIN_CRYPTO -fsyntax-only single.cpp \
    >missing_target.log 2>&1; then
    echo "The optional header must diagnose a missing target" >&2
    exit 1
fi
grep -q -F '/webcpp/hash//bitcoin_crypto' missing_target.log
echo "PASS missing-target diagnostic"

# Exercise ctaes as a separately compiled consumer dependency. Keep its public
# init symbol live and verify that no second AES definition came from Core.
/usr/bin/clang -O2 -c "$CORE_SOURCE/src/crypto/ctaes/ctaes.c" -o ctaes.o
/usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" -DUSE_KERNEL_DISPATCH \
    -DWITH_KERNEL -DBITCOINKERNEL_STATIC test.cpp keyed_test.cpp bridge.cpp \
    -Wl,-dead_strip,-u,_AES256_init,-map,with_ctaes.map ctaes.o "$KERNEL_ARCHIVE" -o with_ctaes
./with_ctaes > with_ctaes.log
grep -q '^PASS kernel context' with_ctaes.log
test "$(grep -c ' _AES256_init$' with_ctaes.map)" = 1
grep -Eq '([[:space:]]|/)ctaes\.o$' with_ctaes.map
if grep -q -F '(aes.cpp.o)' with_ctaes.map; then exit 1; fi
echo "PASS ctaes symbol coexistence with the static kernel"
if [[ "${EXTRA_CHECKS:-0}" == 1 ]]; then
    /usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" -c bridge.cpp -o adapter.o
    /usr/bin/clang++ "${flags[@]}" -fno-exceptions -fno-rtti test.cpp keyed_test.cpp \
        "$WEBCPP_ROOT/tools/throw_exception.cpp" adapter.o "$CORE_CRYPTO_ARCHIVE" -o no_exceptions
    ./no_exceptions
    /usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" -O1 -g \
        -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
        test.cpp keyed_test.cpp bridge.cpp "$CORE_CRYPTO_ARCHIVE" -o sanitizers
    ./sanitizers
fi
