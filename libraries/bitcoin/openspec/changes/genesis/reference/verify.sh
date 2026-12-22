#!/usr/bin/env bash
# SPDX-License-Identifier: BSL-1.0
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")"
: "${WORK:?absolute directory used by build_kernel.sh}"
: "${WEBCPP:?absolute path to webcpp with libs/config checked out}"
: "${BOOST_INCLUDE:?absolute Boost header root}"
k="$WORK/bitcoin-32.1/src/kernel"
lib="$WORK/build/lib/libbitcoinkernel.so"
test "$(git -C "$WEBCPP/libs/config" rev-parse HEAD)" = 9fb4210bdd9099d0f825732daf9b34afa9f5e6e8
python3 check_pin.py verify "$k/bitcoinkernel.h" "$lib" "$WORK/build/kernel.json"
PYTHONDONTWRITEBYTECODE=1 python3 reference_tests.py
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r contracts "$tmp/"
python3 "$tmp/contracts/run_contract_checks.py"
cp source/test/vectors.py "$tmp"
python3 "$tmp/vectors.py"
cmp "$tmp/vectors.hpp" source/test/vectors.hpp
flags=(-std=c++20 -Wall -Wextra -Werror -pedantic -pthread -Isource/include -I"$WEBCPP/libs/config/include" -isystem "$BOOST_INCLUDE")
link=("$lib" "-Wl,-rpath,$WORK/build/lib")
for h in source/include/webcpp/bitcoin.hpp source/include/webcpp/bitcoin/*.hpp; do
  extra=()
  case "$h" in */values.hpp|*/config.hpp|*/bitcoin.hpp) ;; *) extra=(-I"$k");; esac
  echo "#include <${h#source/include/}>" | g++ "${flags[@]}" "${extra[@]}" -x c++ -fsyntax-only -
  echo "PASS isolated $h"
done
for mode in normal noexceptions; do
  extra=()
  if [ "$mode" = noexceptions ]; then extra=(-fno-exceptions -fno-rtti "$WEBCPP/tools/throw_exception.cpp"); fi
  for t in unit contracts acceptance; do
    native=()
    if [ "$t" != unit ]; then native=(-I"$k" "${link[@]}"); fi
    g++ "${flags[@]}" "${extra[@]}" "source/test/$t.cpp" "${native[@]}" -o "$tmp/$t.exe"
    timeout 60 "$tmp/$t.exe"
    echo "PASS $mode $t"
  done
done
g++ "${flags[@]}" source/example/inspect.cpp -o "$tmp/example"
"$tmp/example" | diff -u source/example/inspect.expected -
echo "PASS example"
if [ "${SANITIZE:-0}" = 1 ]; then
  g++ "${flags[@]}" -I"$k" -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie source/test/acceptance.cpp "${link[@]}" -o "$tmp/sanitized"
  UBSAN_OPTIONS=halt_on_error=1 "$tmp/sanitized"
  echo "PASS ASan and UBSan on the facade. ASAN_OPTIONS=${ASAN_OPTIONS:-default}"
fi
