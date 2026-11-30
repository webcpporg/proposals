# Tasks

Run first in crypto's `formats` stream, after webcpp::codecs merges (crypto's design D14, R31).
Each task writes its tests first. The plan is `reference/plan.md`.

## 1. The checksum and the format

- [ ] 1.1 `hash::checksums::double_sha256` in `<webcpp/hash/checksums.hpp>`, its vectors, its guard and wipe (D1)
- [ ] 1.2 `hash::formats::base58_with_checksum` in `<webcpp/hash/base58_with_checksum.hpp>`, the target `/webcpp/hash//base58_with_checksum`, Bitcoin Core's key_io vectors through the superproject's test-data target `bitcoin_base58_vectors` (codecs'), which gains the file as a dependency, public and secret (D2, D3); its constant-time path and fuzz target run in crypto's lanes (D4, crypto's plan Task 5)

## 2. The page and the delivery

- [ ] 2.1 The guide (cryptocurrencies use case, digests chapter, the Jamfile page), the changelog's source entry, `meta/` (include boundaries, libraries), the superproject's guidelines table (D4)
- [ ] 2.2 Merged first in crypto's `formats` stream: hash's pull request, then the superproject's gitlink with crypto's (crypto's plan, delivery)
