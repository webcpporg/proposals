# Bencode examples

Each source is a complete C++20 program with a single `main`. Each reads a fixed in-memory
fixture, returns a nonzero status on failure and writes its successful output to standard
output. The matching `.expected` file gives the exact output. No example contacts a peer or
requires a tracker, a DNS resolver, keys from the host, or files at run time.

| Case | What to look for |
| --- | --- |
| [01 · Build a DOM](01_dom.cpp) | Insert fields in application order and serialize a canonical `info` dictionary. The binary piece digest is SHA-1 of 1,024 zero bytes. |
| [02 · Read a torrent](02_torrent.cpp) | Parse a complete v1 metainfo fixture. Check each type and field before using the display name. |
| [03 · Hash original bytes](03_info_hash.cpp) | Select the encoded `info` subtree in a hybrid torrent and pass its span directly to the two external hash functions. |
| [04 · Mainline DHT](04_krpc.cpp) | Serialize a KRPC ping into a fixed array. Its two-byte transaction ID starts with a zero. Only the returned prefix is the datagram. |
| [05 · BEP 44](05_bep44.cpp) | Encode `v` once. Compute the immutable target and assemble the unsalted mutable signature input in the caller. |
| [06 · Pkarr](06_pkarr.cpp) | Carry a 32-byte key, a 64-byte signature, an integer sequence number and a binary DNS answer. Compare encoded and payload lengths. |
| [07 · Incremental input](07_stream.cpp) | Feed a split integer, decimal length and payload. Finish the document before transferring ownership. |
| [08 · Events](08_events.cpp) | Count string payloads as fragments arrive. A zero-length string counts once. Publish totals only after validation. |
| [09 · Standard algorithms](09_algorithms.cpp) | Find a list in a dictionary, unpack its entry and count integers with ranges. |
| [10 · Lazy views](10_views.cpp) | Filter an indexed list, take two values and expose their decimal digits without narrowing. Keep the index and input alive. |
| [11 · User type](11_custom.cpp) | Specialize `value_traits` for a ping, including the nested `a.id` path and exact 20-byte width. The restored type owns its fields. |
| [12 · Preallocated memory](12_memory.cpp) | Provide the DOM allocator from a local monotonic resource. Destroy the document before that resource. |
| [13 · All octets](13_binary.cpp) | Write through an output iterator and compare all 256 payload bytes after parsing. |
| [14 · Canonical validation](14_canonical.cpp) | Inspect a redundant length prefix, retain it in the source span and explicitly request a canonical encoding. |
| [15 · Generic consumer](15_generic.cpp) | Check conversion to a 16-bit unsigned port from either a DOM integer or an indexed one. |
| [16 · Incremental output](16_serializer.cpp) | Keep the DOM stable and consume each three-byte output buffer before its next use. |

## Running the examples

In a WebCPP checkout with Bencode registered under `libs/bencode`, run
`b2 -a libs/bencode/example` from the superproject root. The [Jamfile](Jamfile) registers the
programs with `webcpp.example` for output comparison. A declared target alone gives no
evidence that a particular toolchain has run.

For one independent native build, from the reference `source` directory set `WEBCPP_ROOT`
to the superproject root containing `libs/config` and `BOOST_ROOT` to the Boost 1.92.0
directory containing `boost/version.hpp`. With GCC on Linux run

```sh
g++ -std=c++20 -Wall -Wextra -Iinclude -I"$WEBCPP_ROOT/libs/config/include" \
    -I"$BOOST_ROOT" example/03_info_hash.cpp -o info_hash
./info_hash > info_hash.out && diff -u example/03_info_hash.expected info_hash.out
```

## Fixture boundaries

- Cases 02 and 03 use a single file `x` containing one byte, hexadecimal `78`. Case 03
  includes its SHA-256 leaf root and its SHA-1 piece hash. Its 175-byte encoded `info`
  dictionary excludes the `4:info` key and the outer `piece layers` field.
  [BEP 3](https://www.bittorrent.org/beps/bep_0003.html#trackers) and
  [BEP 52](https://www.bittorrent.org/beps/bep_0052.html#infohash) prescribe these hash
  inputs. A client must separately validate the torrent schema, piece layers and content.
  The index can allocate descriptors even when all payloads remain in the source.
- Only cases 03 and 05 include Boost.Hash2 headers. SHA-1 here serves protocol
  interoperability. Case 05 uses [BEP 44 vectors 1 and 3](https://www.bittorrent.org/beps/bep_0044.html#test-vectors).
  Signing, signature verification and DHT policy are application responsibilities.
- Case 06 builds only the [Pkarr mutable item fields](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/design/base.md#publishing-and-resolving).
  The fixed Ed25519 signature covers the ASCII prefix `3:seqi1700000000000000e1:v80:`
  followed by the exact 80 packet bytes. The DNS answer points to the documentation
  address `192.0.2.1`. The example checks the binary mapping and adopts an application
  budget of 1,000 bytes for encoded `v`. A complete DHT put also needs its KRPC envelope,
  node ID and token. The relay's separate binary representation omits the key and uses
  an eight-byte timestamp.
- Case 12 supplies storage for the DOM. The null upstream prevents the arena from growing.
  Exhausting a PMR resource can terminate a build without exceptions. Size the resource
  for the workload. This example makes no claim about allocations elsewhere in the program.
- Case 14 accepts `03:abc` only for inspection. The original span remains `03:abc`,
  even after the program emits `3:abc`. Retain the input unchanged when checking a digest.
