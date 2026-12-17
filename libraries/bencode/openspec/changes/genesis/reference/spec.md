# Wire contract, limits and evidence

The [OpenSpec delta](../specs/bencode/spec.md) is the normative proposal.
This document supplies the grammar, the meaning of its terms and the sources
of each policy. The comparison drivers record observations on pinned releases.
An observed acceptance by a peer does not change a requirement.

## Glossary

| Term | Meaning |
|---|---|
| Root | One complete encoded item and all of its descendants. |
| Document | Exactly one root ending at physical end of input. |
| Prefix | One complete root ending at its own boundary. The next octet belongs to the caller. |
| Wire bytes | All octets of an encoded value including markers, length digits and separator when present. |
| Payload | For a string, its data. For an integer, its signed digit sequence. Containers have no scalar payload. |
| DOM | An independent, mutable-by-operation tree with owned storage. |
| Index | Validated preorder records over a stable buffer, one per value and per key. |
| View | A borrowed handle. Navigation requires both index and bytes. |
| Canonical | The unique output chosen by this profile for a representable value. |
| Inspection | A complete read preserving and flagging redundant length zeroes. |
| Zero-copy | Payload bytes stay in the source. Building an index can still allocate. |
| Fixed workspace | Caller-owned bounded storage without fallback on the specified path. |

## Grammar

Terminals in quotes match the exact ASCII octets. Slash separates alternatives.
Square brackets enclose an optional sequence. An asterisk repeats the following
element zero or more times. `octet{N}` consumes exactly N octets where N is the
preceding unsigned decimal length. EOF is a physical end signal.

```text
document   = value EOF
prefix     = value
value      = integer / bytes / list / dictionary
integer    = "i" ("0" / ["-"] nonzero *digit) "e"
bytes      = length ":" octet{N}
length     = "0" / nonzero *digit
list       = "l" *value "e"
dictionary = "d" *(bytes value) "e"
digit      = %x30-39
nonzero    = %x31-39
octet      = %x00-FF
```

Each key must be strictly greater than the previous payload in unsigned byte
order. A shorter equal prefix precedes its extension. Empty keys are possible.
`aa` precedes `b` even though the encoded length of `aa` is larger. A duplicate
or a decreasing pair fails in every mode. An integer never contains a plus
sign, a redundant zero, a decimal point or a negative zero. A resource limit
can interrupt validation before any syntax decision. Only inspection changes
`length` to `digit *digit`. It records the original intervals and earliest
irregularity per subtree. A container inherits the first warning of any
child, including a key. Its other children keep their own status.

An integer has a unique minimal decimal spelling and a string has a unique
length followed by its unchanged content. Induction over children establishes
uniqueness for ordered lists and for the distinct keys of a dictionary in
its single permitted order. With adequate resources and an immutable source,
`parse(serialize(v)) == v`. For canonical documents `serialize(parse(b)) == b`.
Inspection of `03:abc` followed by explicit serialization produces `3:abc`.
The original six-byte slice remains available. A new spelling cannot stand
in for the received one when computing an identity.

## Normative and interoperability matrix

The [seven BEPs and Pkarr](research/beps.md) include publication status,
versions and exact sections. The table distinguishes the source of authority
from the responsibility of a codec. The fixtures are local byte comparisons.

| Authority | Contract or boundary | Evidence |
|---|---|---|
| [BEP 3](https://www.bittorrent.org/beps/bep_0003.html#bencoding) | Decimal integers without a normative width, four kinds and byte order. Preserve the encoded info dictionary for v1. | B01-B04, B09, `03_info_hash` |
| [BEP 52](https://www.bittorrent.org/beps/bep_0052.html#bencoding) | Binary keys, including empty keys and v2 file trees. Applications check piece layers and hash the selected info slice. | `interop`, `03_info_hash` |
| Library policy | Unique keys, minimal lengths, one complete document by default and bounded parsing. | B04-B07, B11 |
| [BEP 5](https://www.bittorrent.org/beps/bep_0005.html#krpc-protocol) | One KRPC dictionary, opaque transaction and node identifiers. The caller supplies a datagram boundary. | `04_krpc`, `interop` |
| [BEP 9](https://www.bittorrent.org/beps/bep_0009.html#data) and [BEP 10](https://www.bittorrent.org/beps/bep_0010.html) | After removing transport fields, extract a header prefix and preserve any metadata suffix verbatim. | B06, `interop` |
| [BEP 44](https://www.bittorrent.org/beps/bep_0044.html) | The complete encoding of v is available to hash or include in externally assembled signable bytes. Salt, sequence and delimiters follow the application rules. | `05_bep44`, `interop` |
| [BEP 46](https://www.bittorrent.org/beps/bep_0046.html) | The caller can use a dictionary containing a binary ih as v. No update or signature check is implied. | Structural support, no live update exchange |
| [Pkarr](research/beps.md) | Represent binary public key, signature and DNS bytes. The application enforces DNS semantics, sizes and relay framing. | `06_pkarr` |
| [C++20 ranges](https://timsong-cpp.github.io/cppwp/n4861/range.req) | Only claim iterator categories with syntactic and semantic support. | [Contract matrix](contracts.md), positive and negative C++ tests |
| [WebCPP](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e) | C++20, config first, self-contained headers and b2 report. | [Verification record](STATUS.md) |

## Security and operational model

Treat all data as untrusted, including declared lengths. There is no scan
for an end marker inside an opaque payload. A string length is accumulated
only if `digit <= bound` and `accumulator <= (bound-digit)/10`. The machine
checks representability against the platform maximum before multiplying.
An offset and count must satisfy `begin <= size` and `count <= size-begin`.
Checked arithmetic on wasm32 matters even when a 64-bit host accepted the same
configuration. The integer grammar needs no numeric conversion to delimit a value.

| Default logical budget | Unit | What is counted |
|---|---|---|
| 64 | Containers | Simultaneously open lists and dictionaries. A scalar root uses zero. |
| 64 MiB each | Bytes | Root input, individual byte string and output have independent ceilings. |
| 4,096 | Digits | Integer digits without sign or markers. |
| 20 | Digits | Wire length including redundant zeroes. |
| 1,048,576 | Tokens | Values plus dictionary keys. A closing marker does not add a token. |
| 262,144 each | Children | List elements and dictionary pairs separately. |
| 1 MiB | Bytes | Retained keys on a disposable input stream. A stable source permits borrowing. |

The streaming reader has 64 internal frames and 4,096 bytes of key scratch.
Supply `parser_workspace` to replace them. The stable one-shot DOM uses 64
local reader frames. For a deeper DOM, raise the logical limit and use
`basic_stream_parser` with sufficient frames, up to `dom_max_depth` (256).
A caller-supplied view table requires one slot per token. For an encoder or
serializer, adjust the compile-time stack capacity as well as the logical
limit. Physical exhaustion, a logical budget violation, syntax failure and
allocation failure are distinct. A larger setting cannot create storage.

Never preallocate an entire payload from an unconfirmed prefix. Keep pending
events private to the application until framing succeeds. A failed build
publishes no DOM or partial index. An incremental writer or callback may
already have produced visible effects. Discard such output on error.
Independent reads are safe with independent state and immutable inputs.
Do not re-enter a reader, mutate an active source or overlap input and scratch.

The error category is `webcpp.bencode`. A diagnostic owns its code and
metadata. Reader offsets count octets, including a possible end position.
The bounded path holds up to eight child ordinals. Deeper paths are marked
as truncated. Input, keys and payload are omitted. Callback errors and
allocator failures must be handled where recoverable. An iterator can
propagate its own exception. Disabling exceptions cannot make an arbitrary
failing allocator recoverable. Use fixed-capacity interfaces where that
guarantee matters. Constant-time execution, secrecy, cryptography, network
interoperability and application schema validation are outside this contract.
