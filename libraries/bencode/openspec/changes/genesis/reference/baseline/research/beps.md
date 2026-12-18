# Bencode on the wire

The same byte string can represent a file name, a peer ID, or the input to a signature. A codec can establish where that string starts and ends. The enclosing protocol determines its meaning and which bytes must be preserved.

## Sources and authority

The status and abbreviated *Version* fields below come from the published documents. [BEP 0](https://www.bittorrent.org/beps/bep_0000.html) distinguishes accepted extensions from drafts. Each of the seven documents places its text in the public domain. The BEP 3 grammar is the baseline. Other rows describe consumers of that grammar.

| Source and section | Status | Version | Consequence for Bencode |
| --- | --- | --- | --- |
| [BEP 3 · Bencoding](https://www.bittorrent.org/beps/bep_0003.html#bencoding) and [Trackers](https://www.bittorrent.org/beps/bep_0003.html#trackers) | Final | `0e08ddf84d8d` | Four kinds, sorted keys, unbounded integers and the exact encoded `info` value for v1. |
| [BEP 5 · KRPC](https://www.bittorrent.org/beps/bep_0005.html#krpc-protocol) | Accepted | `aa944d9e2faf` | One dictionary per datagram. A transaction ID can contain binary data. |
| [BEP 9 · Data](https://www.bittorrent.org/beps/bep_0009.html#data) | Accepted | `cfd7cd53addb` | A dictionary ends before the end of a metadata transfer message. |
| [BEP 10 · Handshake](https://www.bittorrent.org/beps/bep_0010.html#handshake-message) | Accepted | `023256c7581a` | A binary envelope carries a dictionary. Unknown handshake names should be ignored by the client. |
| [BEP 44 · Messages](https://www.bittorrent.org/beps/bep_0044.html#messages) | Draft | `4c187001ec21` | The stored value can have any of the four kinds. Encoded size and original bytes matter. |
| [BEP 46 · Publishing](https://www.bittorrent.org/beps/bep_0046.html#publishing-content) | Draft | `baadc751e455` | A mutable value is itself a dictionary containing a binary info hash. |
| [BEP 52 · Bencoding](https://www.bittorrent.org/beps/bep_0052.html#bencoding) and [Infohash](https://www.bittorrent.org/beps/bep_0052.html#infohash) | Draft | `7392d83f374b` | Explicitly allows arbitrary octets in keys and strings. Defines v2 hashing and external piece layers. |

## Grammar and canonical choices

This is a case-sensitive transcription for a strict, single-value profile. Quoted markers denote literal ASCII octets, `*` denotes zero or more repetitions, and `octet{N}` means exactly the decimal count just read. Matching that count and ordering the keys are semantic checks.

```text
document    = value EOF
value       = integer / bytes / list / dictionary
integer     = "i" ("0" / ["-"] nonzero *digit) "e"
bytes       = length ":" octet{N}
length      = "0" / nonzero *digit
list        = "l" *value "e"
dictionary  = "d" *(bytes value) "e"
digit       = %x30-39
nonzero     = %x31-39
octet       = %x00-FF
```

* **BEP 3 rules.** Integers use decimal notation and have no prescribed width. It expressly excludes negative zero and redundant integer zeroes. Keys are strings in raw sorted order. Lists and dictionaries nest recursively. Top-level scalars, `0:`, `le`, `de` and the empty key in `d0:i1ee` follow from the value grammar. An empty input supplies no value.
* **Strict interpretation.** The production makes the signs and digits explicit. It excludes `ie`, `i+42e`, whitespace outside a payload, and signed lengths. BEP 3 gives the negative integer form and does not enumerate every invalid spelling. Its string rule gives a decimal length without a separate statement about leading zeroes in lengths. The profile requires shortest lengths, so `01:x` is noncanonical. The text requires sorted keys without prescribing a duplicate-resolution rule. Requiring strictly increasing keys excludes `d1:ai1e1:ai2ee` and gives each dictionary one interpretation.
* **Ordering.** Compare key payload octets as unsigned values at the first difference, with the shorter of two equal prefixes first. For instance, `0:`, `1:a`, `2:aa`, `1:b` occur in that order. The encoded lengths play no role. The valid dictionary in hex `64 31 3a 7f 30 3a 31 3a 80 30 3a 65` catches comparisons using signed characters. No collation or Unicode normalization applies.
* **Representation limits.** `i18446744073709551616e` is valid even though its magnitude exceeds a 64-bit unsigned destination. Refusing a conversion, exhausting a depth or digit budget, and diagnosing malformed input are different outcomes. The grammar prescribes no fixed depth, token count, allocation policy or incremental interface. A truncated payload may still be completed until the caller signals end of input. For example, `3:a` lacks two octets and `3:aee` completes it with two literal `e` bytes.

With shortest decimal spellings and a unique key order, each accepted value has a unique encoding by induction on its children. The byte-for-byte round-trip property assumes lossless integer and binary storage, no mutation and the same strict profile. A permissive decoder that repairs ordering or discards a duplicate breaks those assumptions.

## When a document ends

[KRPC](https://www.bittorrent.org/beps/bep_0005.html#contact-encoding) supplies an outer boundary. Its `t` transaction string, a 20-byte node ID, compact IPv4 peer contacts (6 bytes) and compact IPv4 node records (26 bytes) are all byte sequences. The single-dictionary requirement and field widths belong to KRPC. Likewise BEP 10 places a four-byte big-endian length, message ID 20 and extension ID before the payload. Extension ID zero denotes the handshake. The `m` map associates case-sensitive names with peer-specific integers. Transport framing, extension IDs and schema checks stay with the caller.

The BEP 9 `ut_metadata` data message carries a header followed by one raw block of the encoded `info` dictionary. A non-final block is 16 KiB and the final block can be shorter. These two parts form an illustrative payload after the extension IDs, with no separator.

| Half-open byte interval | Bytes | Meaning |
| --- | --- | --- |
| `[0,42)` | `d8:msg_typei1e5:piecei0e10:total_sizei11ee` | Complete Bencoded header. |
| `[42,53)` | `d4:name1:xe` | Eleven raw bytes of illustrative metadata. |

A prefix read consumes 42 bytes and leaves the rest untouched, even if a suffix happens to be valid Bencode. A whole-document read reports extra data at offset 42. The outer protocol checks the length and reassembles the blocks. The published BEP 9 data example prints `3425` and `34256` for the same field, and its reject example pairs type 2 with an encoding of 1. Use the prose and explicitly sized fixtures when deriving tests.

## Which bytes are hashed

In the 19-byte example `d4:infod4:name1:xee`, the key occupies `[1,7)`. The encoded value of `info` is `[7,18)`, exactly `d4:name1:xe`, including both dictionary markers. The encoded name value is `[14,17)`, or `1:x`, and its payload is `[16,17)`. The outer terminator is at offset 18. These examples illustrate boundaries only and omit fields required by a complete torrent.

Both BEP 3 and BEP 52 require the encoded `info` bytes as found in the input. They allow a decode/re-encode path only with full validation and forbid reconstructing invalid input for that purpose. A client encountering invalid metainfo must reject it or extract the original substring directly. A repeated `info` key also makes selection ambiguous. The application computes SHA-1 for v1 and SHA-256 for v2. Some v2 uses truncate the digest to 20 bytes.

The v1 [text rule](https://www.bittorrent.org/beps/bep_0003.html#metainfo-files) concerns fields containing text. The v1 `pieces` string contains concatenated binary digests. In v2, [file trees](https://www.bittorrent.org/beps/bep_0052.html#file-tree-layout) use an empty key for file properties, and [piece layers](https://www.bittorrent.org/beps/bep_0052.html#metainfo-files) use binary Merkle roots as keys. Verifying v2 also requires checking those layers outside `info`. [Hybrid torrents](https://www.bittorrent.org/beps/bep_0052.html#upgrade-path) require matching file order and alignment, including [BEP 47 padding](https://www.bittorrent.org/beps/bep_0047.html#padding-files) where applicable. None of these schema checks follows from syntactic validity.

## Which bytes are signed

[BEP 44](https://www.bittorrent.org/beps/bep_0044.html#mutable-items) requires storage nodes to reject invalid Bencoding in a put value. For an immutable item the target is SHA-1 of the complete encoding of `v`. For a mutable item the target is SHA-1 of the raw public key concatenated with the optional salt. The mutable signature covers the following concatenation, where `E` denotes the full encoding of one value and `||` means concatenation.

```text
optional("4:salt" || E(nonempty_salt)) || "3:seq" || E(seq) || "1:v" || E(v)
```

There are no surrounding dictionary delimiters in this signature input. Omit absent or empty salt. The [published test vectors](https://www.bittorrent.org/beps/bep_0044.html#test-vectors) distinguish three byte ranges.

| Purpose | Exact bytes | Size |
| --- | --- | ---: |
| Immutable hash input | `12:Hello World!` | 15 |
| Mutable, sequence 1 | `3:seqi1e1:v12:Hello World!` | 26 |
| Mutable with salt `foobar` | `4:salt6:foobar3:seqi1e1:v12:Hello World!` | 40 |

The immutable vector yields `e5f96f6f38320f0f33959cb4d3d656452117aadb`. The [signature prose](https://www.bittorrent.org/beps/bep_0044.html#signature-verification) illustrates a length prefix for a string. BEP 46 uses a dictionary. For instance, `d2:ih20:01234567890123456789e` is a 29-byte encoding of `v`. Appending that encoding directly after `1:v` preserves its kind. Adding another length would change it to a string. This interpretation also matches [libtorrent's concatenation](https://github.com/arvidn/libtorrent/blob/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1/src/kademlia/item.cpp#L29-L65) and [use of the original data section](https://github.com/arvidn/libtorrent/blob/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1/src/kademlia/item.cpp#L170-L175).

The salt limit of 64 bytes and guidance on signed 64-bit sequence numbers apply to BEP 44. Its *Messages* section permits storage nodes to reject encoded values longer than 1,000 bytes. The examples vary between `< 1000` and `<= 1000`, so interoperability tests should include encoded sizes 999, 1,000 and 1,001. These are application limits.

## Pkarr byte boundaries

The [base specification](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/design/base.md#signing) and [relay specification](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/design/relays.md#payload) use several representations of the same DNS answer. Let `P` be the exact encoded DNS packet and `T` the timestamp in microseconds since the Unix epoch.

| Context | Representation |
| --- | --- |
| DHT mutable item | `k` and `sig` carry the 32-byte public key and 64-byte signature as strings. `seq` is an integer with value `T`. `v` is a string with payload `P`. |
| Input to signing | `3:seqi` followed by decimal `T`, then `e1:v`, decimal size of `P`, a colon and the unchanged `P`. Pkarr omits salt. |
| Binary SignedPacket | Public key, signature, eight-byte big-endian `T` and raw `P`, in that order. The overhead is 104 bytes. |
| Relay body | Signature, eight-byte big-endian `T` and raw `P`. The key appears in the URL in z-base-32. The body overhead is 72 bytes. |

The design text specifies a DNS packet shorter than 1,000 bytes. The [Rust builder](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/pkarr/src/signed_packet.rs#L291-L302) rejects lengths **over** 1,000. The relay documents HTTP 413 above 1,072 bytes. A 997-byte packet fits both limits but becomes a 1,001-byte Bencoded value with its `997:` prefix. A BEP 44 store may therefore reject it. A sender targeting at most 1,000 bytes for encoded `v` has space for 996 packet bytes. The codec only supplies the measured lengths and octets.

Implementation cross-checks use [pkarr-client 5.0.0](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/pkarr/Cargo.toml#L1-L3) ([MIT](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/LICENSE)), including [relay slicing](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/pkarr/src/signed_packet.rs#L377-L381), [signing input](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/pkarr/src/signed_packet.rs#L606-L610) and [DHT mapping](https://github.com/Nuhvi/pkarr/blob/2a6e17780d4aa7ac040f8cdc0687e9a63ac492ad/pkarr/src/signed_packet.rs#L641-L652).
