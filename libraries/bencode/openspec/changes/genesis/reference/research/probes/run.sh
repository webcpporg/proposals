#!/usr/bin/env bash
set -euo pipefail
sources="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d "$PWD"/codec-run.XXXXXXXX)"
printf 'Working directory %s\n' "$work"
cd "$work"

fetch_source() {
    local directory=$1 repository=$2 tag=$3 sha=$4
    git clone --quiet --depth 1 --branch "$tag" "https://github.com/$repository.git" "$directory"
    if [[ $(git -C "$directory" rev-parse HEAD) != "$sha" ]]; then
        printf 'Unexpected revision of %s\n' "$repository" >&2
        exit 1
    fi
}
fetch_source lt arvidn/libtorrent v2.1.3 87b77c039e98200e0e7625ddc5bdc55b44c7f2c1
fetch_source wt webtorrent/node-bencode v4.0.1 41336c98902a1ac2646373f8906c7559648c1969
fetch_source temme fbdtemme/bencode 1.0.1 8dea2346b88ae7f64bdb8a5b22fb6d83487d1e67
fetch_source fmt fmtlib/fmt 8.1.1 b6f4ceaed0a0a24ccf575fab6c56dd50ccf6f1a9
fetch_source expected martinmoene/expected-lite v0.6.2 95b9cb015fa17baa749c2b396b335906e1596a9e
fetch_source gsl gsl-lite/gsl-lite v0.40.0 d6c8af99a1d95b3db36f26b4f22dc3bad89952de

# Use only the headers from Debian's Boost archive. No system installation.
curl -fsSL https://deb.debian.org/debian/pool/main/b/boost1.83/libboost1.83-dev_1.83.0-4.2_amd64.deb -o boost.deb
echo '1f11fc6fb2ffe9378a0f0ebc8f2fd9223fb958b4a40bb9381c67a8857d947ca3  boost.deb' | sha256sum --check
dpkg-deb --fsys-tarfile boost.deb | tar xf - ./usr/include/boost

cp "$sources"/{package.json,package-lock.json,webtorrent.mjs} .
npm ci --ignore-scripts --no-audit --no-fund
cmp wt/lib/decode.js node_modules/bencode/lib/decode.js
cmp wt/lib/encode.js node_modules/bencode/lib/encode.js
node webtorrent.mjs < "$sources/inputs.txt" > webtorrent.txt

g++ -std=c++20 -DNDEBUG -DTORRENT_USE_RTC=0 -ffunction-sections -fdata-sections \
    -Iusr/include -Ilt/include "$sources/libtorrent.cpp" lt/src/{bdecode,entry,error_code}.cpp \
    -Wl,--gc-sections -o probe-libtorrent
./probe-libtorrent < "$sources/inputs.txt" > libtorrent.txt

g++ -std=c++20 -O1 -DNDEBUG -Dgsl_CONFIG_DEFAULTS_VERSION=1 \
    -Dgsl_CONFIG_CONTRACT_CHECKING_OFF -DFMT_HEADER_ONLY \
    -DBENCODE_FROM_CHARS_INTEGER_IMPL=swar -DBENCODE_FROM_CHARS_STRING_IMPL=serial \
    -Itemme/include -Igsl/include -Iexpected/include -Ifmt/include \
    "$sources/fbdtemme.cpp" -o probe-fbdtemme
python3 "$sources/fbdtemme.py" < "$sources/inputs.txt" > fbdtemme.txt

printf 'New observations in %s/{libtorrent,fbdtemme,webtorrent}.txt\n' "$work"
