#!/usr/bin/env bash
# SPDX-License-Identifier: BSL-1.0
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
: "${WORK:?Set WORK to an absolute disposable build directory}"
: "${BOOST_INCLUDE:?Set BOOST_INCLUDE to the Boost header root}"
mkdir -p "$WORK"
cd "$WORK"
if [ ! -f btc.tgz ]; then
  curl --fail --location https://codeload.github.com/bitcoin/bitcoin/tar.gz/refs/tags/v32.1 -o btc.tgz
fi
echo '36324b7529dc37e5026336521dffa730e4ab61663cbe2dac6d1ff4581b244c7e  btc.tgz' | sha256sum -c -
test ! -e bitcoin-32.1 && test ! -e build || { echo 'Use a fresh WORK directory.' >&2; exit 1; }
tar xzf btc.tgz
cmake -S bitcoin-32.1 -B build -G Ninja -DBUILD_KERNEL_LIB=ON -DBUILD_KERNEL_TEST=OFF \
 -DBUILD_CLI=OFF -DBUILD_BITCOIN_BIN=OFF -DBUILD_DAEMON=OFF -DENABLE_IPC=OFF \
 -DBUILD_TESTS=OFF -DENABLE_WALLET=OFF -DCMAKE_BUILD_TYPE=Release \
 -DCMAKE_CXX_FLAGS_RELEASE="-O0 -g0" -DBoost_ROOT="$(dirname "$BOOST_INCLUDE")" \
 -DCMAKE_INCLUDE_PATH="$BOOST_INCLUDE" -DBUILD_SHARED_LIBS=ON
ninja -C build -j"${JOBS:-4}" bitcoinkernel
python3 "$here/check_pin.py" record bitcoin-32.1/src/kernel/bitcoinkernel.h build/lib/libbitcoinkernel.so build/kernel.json
