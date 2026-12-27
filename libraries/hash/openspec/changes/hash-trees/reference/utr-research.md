# Utreexo sources and interoperability notes

Sources inspected at immutable Git checkouts, with paths and SHA-256 in
`utr-sources.sha256`. No upstream code or data is copied into a WebCPP checkout.

| Project | Commit | Licence | Role |
| --- | --- | --- | --- |
| https://github.com/utreexo/utreexo | a4a905f65434cd610c9ed8c48e59ce9f55ba06a0 | MIT | Go stump, forest, Pollard, multiproof and proof update semantics |
| https://github.com/mit-dci/rustreexo | b73cbac1f425f0e849faa279982ef4f5ec9f3754 | MIT OR Apache-2.0 | JSON interoperability fixtures and position conversion |
| https://github.com/getfloresta/Floresta | 6c329875e83c0ced2c56d244e654d2ce71dc775d | MIT OR Apache-2.0 | Pruned node integration, consumes rustreexo 0.7.0 |

The Rust corpus contains 47 applicable cases. The 31 cases of test_cases.json
are 4 insertions, 13 proofs (12 positive and 1 negative), 14 deletions.
The other files supply 8 positive update-data cases and 8 positive retained
proof cases. Test cases match the supplied SHA-256 pin. The Go tests cover
randomized stump construction, batched updates, caching, undo, persistence,
proof subsets, translated positions and a WAL. These tests depend on live Go
data structures and generated state. Only the public accumulator semantics
apply to a bounded hash adapter. Floresta's chain, P2P and Bitcoin transaction
validation are integration context, beyond hash's responsibilities.

The persisted stump pairs a historical leaf count with roots ordered by
descending set-bit height. The same slots remain present after deletions,
which promote a survivor or create a vacant root. In both references the
proof API accepts coordinates in a 63-row forest. The Rust JSON stores local
coordinates whose row ceiling is ceil(log2(leaves)), zero for 0 or 1 leaves.
Translate each by preserving its row and distance from the start of that row.
A promoted target can have a local number larger than leaves. Pair targets
with values before sorting. The proofs use row-major siblings and share
computed nodes. A verifier should authenticate each targeted root in its
own slot. Both references have their own serialization and error conventions.

Go Update emits changed nodes and a list of empty roots destroyed by
additions. Rust get_update_data also includes final added roots. Its fixture
is the oracle for that trace. The Rust cached proof tests check membership
against the candidate stump and compare the new targets and their ordered
hashes, even when several targets moved. Floresta's pruned_utreexo chain
state verifies del_hashes against the stump and derives a new snapshot from
the proof and block additions. These are separate responsibilities from
Pollard path storage, full forest persistence and generation of UTXO payloads.

## Additional sources

A GitHub repository search for "utreexo" returned 80 candidates on the first
page. The following independent references were selected for specific tests.

| Project | Commit | Licence | Applicability |
| --- | --- | --- | --- |
| https://github.com/utreexo/biptreexo | 917bdf3d344e69bfe387af5c0d761c93a91bbd95 | BSD-3-Clause | Draft BIP 181 specifies ordered proofs, SHA-512/256 and promotion. Drafts 182 and 183 concern Bitcoin and transport. |
| https://github.com/utreexo/pytreexo | dda2e12a58023b829c22af34c06776adb1c452f6 | MIT | 29 vectors (4 additions, 14 proofs, 11 deletions). 28 overlap rustreexo. The extra promoted target at position 8 of six historical leaves is positive. |
| https://github.com/mit-dci/libutreexo | 50fbc5814c834ea241521040ad42391e4bf3f21a | MIT | WIP C++ implementation. Two proof-position examples from state_tests.cpp apply. Its Pollard, disk restore and serialization tests cover other data models. |
| https://github.com/azuchi/utreexorb | 3a9843a3dba33d9877fe9fd469a9f90684c77805 | MIT | Excluded as an oracle. Its Ruby parent function uses BLAKE2b. |

Run the Python reference in its checkout with
`python3 -B -m unittest discover -s tests -v`. This tests upstream's fixture
interpretation independently of the C++ candidate. Its expected negative is
a structurally valid mismatch. Rust decodes a zero digest as empty exclusively
in its fixture reader. This convention stays outside the generic forest.
