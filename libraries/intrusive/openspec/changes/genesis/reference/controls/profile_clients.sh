#!/usr/bin/env bash
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

# Run from a checkout with the WebCPP root, Boost include directory and scratch root.
set -euo pipefail
project=$(realpath "$1")
boost=$(realpath "$2")
mkdir -p "$3"
work=$(mktemp -d "$(realpath "$3")/clients.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$(dirname "$0")/.."
flags=(-std=c++23 -Wall -Wextra -Werror -Isource/include -isystem "$boost"
       -I"$project"/libs/{config,hash,secure}/include
       -Isource/example)

# Each probe includes just one example helper, without the test framework or the umbrella.
mapfile -t helpers < <(sed -n 's|^#include <\(intrusive/examples/.*\.hpp\)>$|\1|p' \
    controls/profile_clients.cpp | LC_ALL=C sort -u)
test "${#helpers[@]}" -eq 13
probe_headers() {
    local mode=$1 option=$2 header
    for header in "${helpers[@]}"; do
        test -f "source/example/$header"
        printf '#include <%s>\nint main() {}\n' "$header" > "$work/alone.cpp"
        "$compiler" "${flags[@]}" "$option" -c "$work/alone.cpp" -o "$work/alone.o"
    done
    echo "ISOLATED $target exceptions=$mode 13/13 example headers compiled separately"
}

# Compute the independent anchors offline, using explicit CompactSize octets and a full tree.
python3 - > "$work/oracle" <<'PY'
import hashlib

def sha(data):
    return hashlib.sha256(data).digest()

def tagged(name, fields):
    return sha(sha(name.encode("ascii")) * 2 + fields)

def emit(label, value):
    print(label, value.hex())

data = bytes((73*i + 19*(i//256) + 37) % 256 for i in range(73, 73 + 65573))
leaves = {}
for size, length in [(0, "00"), (252, "fc"), (253, "fdfd00"), (65535, "fdffff"),
                     (65536, "fe00000100")]:
    leaves[size] = tagged("TapLeaf", b"\xc0" + bytes.fromhex(length) + data[:size])
    emit("TapLeaf", leaves[size])
branch = tagged("TapBranch", b"".join(sorted([leaves[252], leaves[253]])))
emit("TapBranch", branch)
emit("TapBranch", tagged("TapBranch", bytes(31) + b"\x7f" + bytes(31) + b"\x80"))
emit("TapTweak", tagged("TapTweak", data[:32] + branch))
emit("Bitcoin", sha(sha(branch * 2)))

blocks = [sha(data[i:i+16384]) for i in range(0, len(data), 16384)] + [bytes(32)] * 3
pieces = [sha(a+b) for a, b in zip(blocks[::2], blocks[1::2])]
root = sha(sha(pieces[0]+pieces[1]) + sha(pieces[2]+pieces[3]))
for _ in range(4):
    for piece in pieces[:3]:
        emit("Piece", piece)
    emit("File", root)
emit("File", root)
left, right = [sha(b"\x01" + i.to_bytes(4, "big") + b"\x00") for i in (0, 1)]
emit("MLS", sha(b"\x02\x00\x20" + left + b"\x20" + right))
empty = sha(bytes(8))
for _ in range(256):
    empty = sha(empty * 2 + bytes(8))
emit("MS-SMT", empty)
pair = sha(b"\x00") + sha(b"\x01")
emit("Utreexo", hashlib.new("sha512_256", pair).digest())
emit("CT", sha(b"\x01" + pair))
PY

test "$(wc -l < "$work/oracle")" -eq 30
echo 'PRF clients with 13 local helper headers for 6 examples'
echo 'TapLeaf 0 252 253 65535 65536, odd versions, TapBranch order, TapTweak, Bitcoin mutation'
echo 'BEP 52 read failures 0 10007 32768 65536, bounds, capacity, empty and single-piece files'
echo 'MLS blank positions, MS-SMT empty chain, Utreexo and CT ordered pairs'
printf 'Python hashlib oracle SHA-256 %s\n' "$(sha256sum "$work/oracle" | cut -d' ' -f1)"
run() {
    local name=$1
    shift
    "$compiler" "${flags[@]}" "$@" controls/profile_clients.cpp -o "$work/client"
    "$work/client" > "$work/actual"
    diff -u --label oracle --label client "$work/oracle" "$work/actual"
    echo "PASS $name 30/30 digest comparisons and client assertions"
}
for target in gcc clang; do
    compiler=${CXX:-g++}
    if [[ $target == clang ]]; then
        compiler=${CLANGXX:-"$project/.local/emsdk/upstream/bin/clang++"}
    fi
    echo "$target $("$compiler" -dumpfullversion -dumpversion)"
    probe_headers on -fexceptions
    run "$target exceptions=on" -O2 -DEXPECT_EXCEPTIONS=1 -fexceptions
    probe_headers off -fno-exceptions
    run "$target exceptions=off" -O2 -DEXPECT_EXCEPTIONS=0 -fno-exceptions "$project/tools/throw_exception.cpp"
done
compiler=${CXX:-g++}
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
run "gcc ASan UBSan leak detection" -O0 -DEXPECT_EXCEPTIONS=1 -fexceptions \
    -fno-omit-frame-pointer -no-pie -fsanitize=address,undefined
