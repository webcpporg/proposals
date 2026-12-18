# WebTorrent browser codec

The comparison uses the published JavaScript codec behind WebTorrent's
torrent parser. The timing boundary excludes magnet handling, metadata
validation, network activity, hashing and the WebTorrent client.

| Package | Version | Evidence |
|---|---|---|
| [WebTorrent](https://github.com/webtorrent/webtorrent/blob/e75f75c7ac6b755c2eb36842c51806da8ff560ff/lib/torrent.js#L568) | 3.0.21 | The client calls parse-torrent on metadata. |
| [parse-torrent](https://github.com/webtorrent/parse-torrent/blob/201d579c8e022d1d7c1f3be0bb6bb44b2111e810/index.js#L117-L139) | 11.0.24 | The parser calls bencode.decode and re-encodes the info dictionary. |
| [bencode](https://github.com/webtorrent/node-bencode/tree/41336c98902a1ac2646373f8906c7559648c1969) | 4.0.1 | The benchmark exposes its public encode and decode functions unchanged. |
| [uint8-util](https://www.npmjs.com/package/uint8-util/v/2.3.2) | 2.3.2 | The browser export supplies byte-string utilities. |

These packages use the MIT license. The lock file pins the codec, byte
utilities and esbuild 0.28.2. The bundler checks that it selected the
browser implementation and preserves the upstream bencode license.
The emitted JavaScript is a standalone minified bundle. Its minification
and surrounding application code differ from the full WebTorrent client.

## Rebuild and compare upstream sources

Run from this directory with Node.js, npm and Python 3.10 or newer.
The two npm archives are optional and used only for the source audit.
Keep the output outside the checkout.

```sh
out=$(mktemp -d)
npm ci --ignore-scripts --no-audit --no-fund
npm run build -- "$out/bencode.js"
npm pack --ignore-scripts --pack-destination "$out" webtorrent@3.0.21 parse-torrent@11.0.24
python3 -B verify_peer.py "$out/webtorrent-3.0.21.tgz" "$out/parse-torrent-11.0.24.tgz" > "$out/peer-sources.txt"
cmp "$out/peer-sources.txt" peer-sources.txt
```

The audit validates the two archive hashes. All five codec files, both
browser helper files and the parse-torrent entry matched the original
source contents in WebTorrent's published `dist/webtorrent.min.js.map`,
byte for byte. The eight digests appear in [peer-sources.txt](peer-sources.txt).
The standalone bundle reproduced with Node.js 24.22.3 and npm 11.19.1
was 5,971 bytes with SHA-256
`3a83e55a7855a4acb1d7c8ae61cb2ac677e6a6a830fb99c6d6b2ef9da1f71402`.

## Shared input domain

The record benchmarks use one complete canonical document, ordinary ASCII
dictionary keys, safe JavaScript integers and arbitrary binary byte-string
values. The v2 torrent fixtures can have binary keys. Their checks cover only
the requested field and complete input consumption. Confirm full
consumption with `decode.position === input.length`. The decoder can
return a valid prefix while `decode.bytes` describes the entire input.
It also accepts negative zero and leading zeros, replaces duplicate keys,
accepts unordered keys and loses precision for some large integers.
A throughput comparison on the shared domain does not establish equivalent
malformed-input handling.

With a browser `Uint8Array`, [decode](https://github.com/webtorrent/node-bencode/blob/41336c98902a1ac2646373f8906c7559648c1969/lib/decode.js)
copies the input, retains the latest decoder buffer and slices byte-string
payloads into independent arrays. Encode assembles a new byte array.
A borrowed index has different ownership. Keep the cost of transferring
input to Wasm and returning output visible when comparing operations.
