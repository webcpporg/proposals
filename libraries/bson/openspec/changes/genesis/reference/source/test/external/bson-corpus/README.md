# MongoDB BSON corpus (test data)

Conformance data for `test/corpus.cpp`, read at run time with Boost.JSON
(`/webcpp//boost_json`, a test-only dependency; the library never includes it).

| Item | Value |
|---|---|
| Upstream | https://github.com/mongodb/specifications |
| Path | `source/bson-corpus/tests/*.json` |
| Commit | `49d9ac24315a5d4b3d0ab367bdc42b4374dd5e6d` (2026-12-08, "DRIVERS-3621 Add `querySettings` option to `find`, `distinct`, and `aggregate` (#2018)") |
| Licence | Creative Commons Attribution-NonCommercial-ShareAlike 3.0 United States, copied verbatim in `LICENSE.md` from the repository root at the same commit |
| Copyright | MongoDB, Inc. and the contributors of the specifications repository |

## What was imported

The 29 JSON files of `source/bson-corpus/tests` at that commit, byte for byte,
except:

- `decimal128-6.json` and `decimal128-7.json`, which hold only `parseErrors`
  (decimal text that must fail to convert). The library keeps decimal128 as its
  16 encoded bytes and offers no text conversion, so they test nothing here.
- `bsonview`, a Perl script (not data).

No file was modified. The adaptation is entirely in the test program, which:

- checks every `canonical_bson` is accepted by the parser, the cursor and the
  view index, and is reproduced bit for bit by the encoder from the parsed
  events (`native_to_bson(bson_to_native(cB)) == cB`, the corpus's native
  round trip);
- checks every `degenerate_bson` is accepted under the documented lenient
  policies (`array_key_policy::accept`, `regex_option_policy::preserve`) and
  re-encodes to its `canonical_bson`, and that the strict array-key policy
  rejects the degenerate arrays. The test's native value keeps regex options
  as a set, so it sorts them before calling the encoder, which refuses
  unsorted options instead of repairing them;
- checks every `converted_bson` is valid BSON;
- checks every `decodeErrors` entry is rejected by all three readers with the
  same error and offset;
- ignores `canonical_extjson`, `relaxed_extjson`, `degenerate_extjson` and
  `parseErrors`, which test Extended JSON or decimal text, not BSON bytes.

## Licence note

The corpus is not under the Boost Software License. CC BY-NC-SA 3.0 US
requires attribution, a copy of the licence with every copy, no commercial
use and the same licence for derivatives. These files are test data only:
they are not part of the library's headers and are not installed. Whether
they may ship in the library's public repository is an owner decision,
recorded as open in the library's report.
