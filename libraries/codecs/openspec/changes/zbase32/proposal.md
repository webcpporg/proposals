## Why

pkarr writes an Ed25519 public key, its 32 bytes, as a 52-character z-base-32 text, the TLD of its
URLs and the name of its DNS records, and iroh's discovery reaches it through pkarr. webcpp's ports
of them (and any program that reads a pkarr key) need z-base-32 in codecs, with codecs' one
contract, its constant time and its streams, as every other format has. The owner approved the
scope on 2026-12-01 ("codecs zbase32, with pkarr's test vectors"), queued after codecs' formats.

## What Changes

- **A new format, `formats::zbase32`** (`<webcpp/codecs/zbase32.hpp>`): Zooko O'Whielacronx's
  human-oriented base-32 (version 0.9.4.6 of its document), the alphabet
  `ybndrfg8ejkmcpqxot1uwisza345h769`, five bytes as eight symbols, the bytes' bits most significant
  first, no padding, the last symbol's unused bits zero. Bytes only: the document's bit-length mode
  (a length in bits known to both sides) is not codecs' (design R1).
- **Canonical decode:** lower case alone (an upper-case letter is `invalid_character`), no `=` (also
  `invalid_character`), a length no byte count has (a remainder of 1, 3 or 6 characters) is
  `invalid_length`, non-zero bits past the last byte are `invalid_padding`, the lowest value of
  several faults reported (B23) (design R2 to R5).
- **Constant time, always, and streaming natively**, as base32: the alphabet's symbols are found by
  masks over its 32 entries, never by a table indexed by a data byte; one implementation serves
  base32, base32hex and z-base-32, base32's own templates taking the alphabet as a parameter in
  place of `bool Hex` (design R6, R7).
- **Its sizes are exact:** a 32-byte key encodes into `text<52>`, and `text<52>` decodes into
  `bytes<32>` (design R8).
- **Tests:** pkarr's vectors at a pinned commit and the document's byte examples, every error and
  every byte at every place against a plain reference, the stream equal to the one-shot form for
  every chunking, the constant-time lane's paths and two dudect cases with their A/A controls, a
  fuzz target with its corpus, the `noexcept`, allocation and `<windows.h>` tests.
- **The page:** z-base-32's section in the formats chapter with the example `zbase32_pkarr.cpp`,
  the formats that stream natively and are constant time, and the changelog's line.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codecs`: the format z-base-32, constant time and streaming natively.

## Impact

- **Kind:** webcpp's own (`"port-of": null`), as codecs' genesis.
- **Breaking:** none. base32's and base32hex's behaviour, names and results are unchanged; the
  detail templates they share change their parameter from `bool Hex` to an alphabet type.
- **Implementation:** webcpporg/codecs (`include/webcpp/codecs/zbase32.hpp`,
  `include/webcpp/codecs/detail/formats/zbase32.hpp`, `base32.hpp` and the new
  `detail/formats/base32_codec.hpp`, tests, the constant-time and fuzz lanes, the page, an example,
  `meta/`), and the superproject (the gitlink, `AGENTS.md`'s table, `CODING-GUIDELINES.md`'s codecs
  section, the release notes' line). The plan is `reference/plan.md`.
- **Status:** scope approved by the owner on 2026-12-01; this design's calls are rulings of the
  stream (design R1 to R10), recorded so that the owner can overturn any of them. Built on
  2026-12-04 (`implementing`): `reference/STATUS.md` holds the heads, the verification and the
  merges.
