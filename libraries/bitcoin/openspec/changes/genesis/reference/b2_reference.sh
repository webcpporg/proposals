#!/usr/bin/env bash
# SPDX-License-Identifier: BSL-1.0
# An isolated b2 harness. No project root is installed inside the library.
set -euo pipefail
cd "$(dirname "$0")"
: "${WORK:?absolute build root}" "${WEBCPP:?webcpp root}" "${BOOST_INCLUDE:?Boost headers}"
k="$WORK/bitcoin-32.1/src/kernel"
lib="$WORK/build/lib"
python3 check_pin.py verify "$k/bitcoinkernel.h" "$lib/libbitcoinkernel.so" "$WORK/build/kernel.json"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r source "$tmp/bitcoin"
mkdir "$tmp/config" "$tmp/boost"
echo "alias config : : : : <include>\"$WEBCPP/libs/config/include\" ;" >"$tmp/config/Jamfile"
echo "alias headers : : : : <include>\"$BOOST_INCLUDE\" ;" >"$tmp/boost/Jamfile"
cd "$tmp"
cat >Jamroot <<JAM
import testing ;
project : requirements <cxxstd>20 <threading>multi ;
use-project /boost : boost ;
use-project /webcpp/config : config ;
use-project /webcpp/bitcoin : bitcoin ;
lib bitcoinkernel : : <name>bitcoinkernel <search>"$lib" : : <include>"$k" ;
run bitcoin/test/unit.cpp /webcpp/bitcoin//bitcoin ;
run bitcoin/test/contracts.cpp /webcpp/bitcoin//bitcoin bitcoinkernel ;
run bitcoin/test/acceptance.cpp /webcpp/bitcoin//bitcoin bitcoinkernel ;
JAM
export LD_LIBRARY_PATH="$lib:${LD_LIBRARY_PATH:-}"
b2 -j3 toolset=gcc
