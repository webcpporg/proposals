# Reuse decisions before implementation

All paths in the third column are below include/webcpp/hash unless qualified.

| Requirement | Existing component | Header | Reuse | Gap | Addition | Dependency | Memory | Tests | Consumers |
|---|---|---|---|---|---|---|---|---|---|
| GEN-046 | digest_of, hasher | digest.hpp | direct | segmented digest | hash_pieces | existing engines | one context and output | families, trees | all |
| BTC-003 | checksums::double_sha256 | checksums.hpp | no | returns four bytes | two complete rounds in adapter | digest | 32 bytes | BTC | Bitcoin |
| BT2-009 | byte_pieces | byte_pieces.hpp | direct | padding height | adapter | none | borrowed | BT2 | BEP 52 |
| UTR-003 | sha2_512_256 | backends/hash2.hpp | direct | peaks | frontier | none | logarithmic | UTR | Utreexo |
| GEN-048 | error and result | error.hpp, boost/system/result.hpp | direct | path errors | parameter and capacity contracts | none | value | failures | all |
| GEN-012 | ranges | standard ranges | direct | geometry | topology | none | iterator | orders | dense |
| GEN-015 | crypto HPKE | webcpp/crypto/hpke.hpp | no | arbitrary fold | ordered callback traversal | no crypto | frames | fold | MLS |
| GEN-030 | hasher | digest.hpp | no | spent at finish | cache of values | none | bounded | path updates | MLS, dense |
| UTR-015 | muhash3072 | accumulators/muhash3072.hpp | no | unordered algebra and separate provider | positioned proofs | none | caller spans | forest | Utreexo |
| MSM-005 | digest_traits | digest.hpp | digest size only | metadata | sparse policy | none | prefix slots | sums | Taproot Assets |
| GEN-027 | allocation instrumentation | test/support/counting.hpp | direct | count new paths | test windows | tests only | counters | trees allocation | all |

The checkout's config.hpp chooses default_backend by available tag, led by
Hash2. kdf.hpp and detail/engines.hpp dispatch and limit supported operations.
A tag declaration alone guarantees neither a linked backend nor an incremental
engine. Hash2 supplies SHA-2 (including 384, 512 and 512/256), SHA-3 and
BLAKE2 with no extra link. XKCP, BLAKE3, sodium, BearSSL and the Bitcoin
provider require their own build targets and macros. OpenSSL excludes
Emscripten. Botan requires exceptions and excludes WASI. WebCrypto belongs
to the async interface. digest_traits bounds output and the backend can
further restrict parameters. See doc/capabilities.json for the complete
per-tag table. No new backend cell, keyed operation or dependency on crypto,
HPKE, codecs, C libraries, secret storage or Asio is needed.
