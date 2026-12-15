#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

set -euo pipefail
: "${WEBCPP_ROOT:?WebCpp checkout with crypto, config, hash and secure}"
: "${CORE_SOURCE:?Bitcoin Core checkout}"
: "${CORE_CRYPTO_ARCHIVE:?Path to libbitcoin_crypto.a}"
: "${KERNEL_ARCHIVE:?Path to libbitcoinkernel.a}"
: "${CORE_PIN:?Short checkout id or archive checksum for this fixture}"
export CORE_PIN
export BOOST_INCLUDE="${BOOST_INCLUDE:-/opt/homebrew/opt/boost/include}"
cd "$(dirname "$0")"
hash="${HASH_REFERENCE:-../../../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/reference/source}"
export LINK_ROOT
LINK_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/webcpp-provider.XXXXXXXX")"
echo "Build and link maps in $LINK_ROOT"
cp -R Jamroot macos.exports include bitcoin cbc bridge.cpp integration.cpp test.cpp differential.cpp "$LINK_ROOT/"
mkdir "$LINK_ROOT/hash"
cp -R "$hash/third_party" "$LINK_ROOT/"
cp -R "$hash/include" "$LINK_ROOT/hash/"
cp "$hash"/muhash3072*.cpp "$LINK_ROOT/hash/"
cp "$hash/bridge.cpp" "$LINK_ROOT/hash/adapter.cpp"
cp "$WEBCPP_ROOT/libs/crypto/src/canary_ctaes.c" "$LINK_ROOT/"
cd "$LINK_ROOT"
# Pass optimization and dead stripping explicitly on this Darwin toolset.
b2 -a --ignore-site-config --user-config= toolset=darwin cxxstd=20 variant=checked \
    optimization=off cxxflags=-O2 cflags=-O2 linkflags=-Wl,-dead_strip -j6 -d2 > b2.log 2>&1 || {
    grep -E 'error:|undefined|duplicate symbol|failed |Undefined symbols' b2.log | head -20 || true
    tail -12 b2.log
    exit 1
}
for mode in crypto_only with_hash with_kernel with_shared; do
    binary=$(find bin -name "$mode" -type f -print -quit)
    test -n "$binary"
    DYLD_LIBRARY_PATH="$PWD/$(dirname "$binary")" "$binary" | tee "$mode.log"
    grep -q '^PASS AES-128' "$mode.log"
    grep -q '^PASS AES-256-CBC' "$mode.log"
    if [[ $mode != crypto_only ]]; then grep -q '^PASS Hash' "$mode.log"; fi
    case "$mode" in
        crypto_only|with_hash) owner=libbitcoin_crypto; other=libbitcoinkernel ;;
        with_kernel|with_shared) owner=libbitcoinkernel; other=libbitcoin_crypto
            grep -qF 'libbitcoinkernel.a(context.cpp.o)' "$mode.map" ;;
    esac
    if grep -qF "$other.a(" "$mode.map"; then exit 1; fi
    if grep -Eq '([[:space:]]|/)ctaes\.o$' "$mode.map"; then exit 1; fi
    for unit in aes chacha20 chacha20poly1305 poly1305; do
        test "$(grep -Fc "$owner.a($unit.cpp.o)" "$mode.map")" = 1
    done
    for width in 128 192 256; do
        test "$(grep -c " _AES${width}_init$" "$mode.map")" = 1
    done
    if [[ "$mode" != crypto_only ]]; then
        test "$(grep -Fc "$owner.a(sha256.cpp.o)" "$mode.map")" = 1
        test "$(grep -Fc "$owner.a(muhash.cpp.o)" "$mode.map")" = 1
        test "$(grep -c ' __ZN6webcpp4hash6detail3btc14prepare_sha256Ev$' "$mode.map")" = 1
    fi
    echo "PASS $mode single provider from $owner"
done

shared="$(find bin -name with_shared -type f -print -quit)"
nm -gU "$(dirname "$shared")/libwebcpp_provider.dylib" > exports.txt
if grep -vE ' (_btck_|_AES(128|192|256)_|_webcpp_crypto_ctaes_|_webcpp_hash_btc_v1_|__ZNK?6webcpp)' exports.txt; then exit 1; fi
nm -m "$shared" > client.txt
grep -q ' _AES256_init (from libwebcpp_provider)' client.txt
grep -q ' _btck_context_create (from libwebcpp_provider)' client.txt
if grep -E 'CSHA2565Write|FSChaCha20|SHA256AutoDetect|SHA256D64|MuHash3072' client.txt; then exit 1; fi
echo 'PASS shared consumer imports and provider exports'

flags=(-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude -Ihash/include
       -DWEBCPP_CRYPTO_HAS_BITCOIN_CRYPTO=1 -DWEBCPP_CRYPTO_HAS_CTAES=1
       -DWEBCPP_CRYPTO_CTAES_CANARY_COMMIT="$CORE_PIN"
       -DWEBCPP_HASH_HAS_BITCOIN_CRYPTO=1
       -isystem "$WEBCPP_ROOT/libs/config/include" -isystem "$WEBCPP_ROOT/libs/secure/include"
       -isystem "$WEBCPP_ROOT/libs/crypto/include" -isystem "$WEBCPP_ROOT/libs/crypto/test"
       -isystem "$WEBCPP_ROOT/libs/hash/include" -isystem "$CORE_SOURCE/src/crypto/ctaes"
       -isystem "$BOOST_INCLUDE")
/usr/bin/clang -I"$WEBCPP_ROOT/libs/crypto/include" -DWEBCPP_CRYPTO_CTAES_CANARY_COMMIT="$CORE_PIN" \
    -O2 -c canary_ctaes.c -o canary.o
if /usr/bin/clang++ "${flags[@]}" -UWEBCPP_CRYPTO_HAS_BITCOIN_CRYPTO -fsyntax-only \
    -x c++ include/webcpp/crypto/backends/bitcoin_crypto.hpp > missing.log 2>&1; then exit 1; fi
grep -qF '/webcpp/crypto//bitcoin_crypto' missing.log
echo 'PASS missing-target diagnostic'
if [[ -n "${SODIUM_ROOT:-}" ]]; then
    /usr/bin/clang++ "${flags[@]}" -isystem "$CORE_SOURCE/src" -isystem "$SODIUM_ROOT/include" \
        differential.cpp bridge.cpp canary.o "$CORE_CRYPTO_ARCHIVE" "$SODIUM_ROOT/lib/libsodium.a" -o differential
    ./differential
fi
if [[ "${EXTRA_CHECKS:-0}" == 1 ]]; then
    core=(-isystem "$CORE_SOURCE/src")
    adapters=(bridge.cpp cbc/aes256_cbc_no_padding.cpp bitcoin/transport/bip324.cpp
              bitcoin/commitments/merkle.cpp hash/muhash3072.cpp hash/adapter.cpp)
    client=(test.cpp hash/muhash3072_test.cpp integration.cpp cbc/cbc_test.cpp bitcoin/transport/transport_test.cpp
            bitcoin/commitments/commitments_test.cpp)
    /usr/bin/clang++ "${flags[@]}" "${core[@]}" -DWEBCPP_SECURE_TEST_WIPE_RECORD \
        -include support/timing_seam.hpp test.cpp bridge.cpp cbc/*.cpp canary.o "$CORE_CRYPTO_ARCHIVE" -o guards
    ./guards
    echo 'PASS CBC guard entries and storage erasure'
    /usr/bin/clang++ "${flags[@]}" "${core[@]}" -c "${adapters[@]}"
    /usr/bin/clang++ "${flags[@]}" -DWITH_BITCOIN -fno-exceptions -fno-rtti "${client[@]}" \
        "$WEBCPP_ROOT/tools/throw_exception.cpp" ./*.o "$CORE_CRYPTO_ARCHIVE" -o no_exceptions
    ./no_exceptions
    echo 'PASS consumer without exceptions and RTTI'
    /usr/bin/clang++ "${flags[@]}" "${core[@]}" -DWITH_BITCOIN -O1 -g -fno-omit-frame-pointer \
        -fsanitize=address,undefined -fno-sanitize-recover=all "${adapters[@]}" "${client[@]}" \
        canary.o "$CORE_CRYPTO_ARCHIVE" -o sanitized
    ./sanitized
    echo 'PASS ASan and UBSan on the reference'
fi
