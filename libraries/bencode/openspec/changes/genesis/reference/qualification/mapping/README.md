# Automatic application mapping

The [summary](summary.csv) separates full configurations from runs of just
the new mapping test and example. Each browser runs the portable programs
and example transcripts. See the [verification plan](../../plan.md) for B2,
browser and sanitizer commands. Verify the [source list](sources.sha256)
from the reference source directory with
`sha256sum -c ../qualification/mapping/sources.sha256`.

## Compare with WebTorrent's JavaScript codec

Use the version of [bencode used by WebTorrent](../web/driver/PEER.md).
The generator invokes the published encoder in Node.js. The C++ check reads
each independent message into a record containing an unordered map of
arrays of records. One nested field has a different wire name. The check
compares direct input with projection of the parsed view, then requires
the re-encoded bytes to match the JavaScript message exactly.

The generator uses the common subset of the two codecs. Keys are empty,
ASCII, embedded-zero or UTF-8 strings. The payloads include arbitrary bytes
and the signed integers are exactly representable in JavaScript. The C++
[mapping test](../../source/test/mapping.cpp) separately covers non-UTF-8
keys and both 64-bit integer limits. Each four-byte little-endian length
frames a single test input and is excluded from the byte count.

Run from this directory with absolute paths to WebCPP and Boost 1.93.0.
Use an empty build directory. The package lock pins the test dependencies.

```bash
set -euo pipefail
out=$(mktemp -d)
cp ../web/driver/package{,-lock}.json "$out/"
npm ci --prefix "$out" --ignore-scripts
g++ -std=c++23 -I../../source/include -I"$WEBCPP/libs/config/include" \
    -isystem "$BOOST" peer.cpp -o "$out/peer"
node generate.mjs "$out/node_modules/bencode/index.js" | "$out/peer"
```

The [recorded outcome](webtorrent.log) is a correctness check. The
[performance measurements](../web/README.md) have a different scope.
