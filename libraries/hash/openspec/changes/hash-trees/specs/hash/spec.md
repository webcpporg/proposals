## ADDED Requirements

### Requirement: Bounded hash trees

The hash target SHALL expose ordered commitments, access to stored nodes,
proofs and external folds in webcpp::hash::trees with no internal heap.
Algorithms MUST propagate callback and provider errors, consume input once
where specified, and check positions, lengths and capacities. An ordinary
commitment mismatch SHALL return false. Profiles MAY define their own
wire encoding. Consumers SHOULD authenticate profile, extent and root
together. The following identifiers bind the tests to these requirements.

#### Scenario: GEN-001 Public headers
- **GIVEN** public headers
- **WHEN** compile alone and link twice
- **THEN** ODR and dependencies hold

#### Scenario: GEN-002 Legacy hash calls
- **GIVEN** legacy hash calls
- **WHEN** include umbrella
- **THEN** behavior is unchanged

#### Scenario: GEN-003 External node handles
- **GIVEN** external node handles
- **WHEN** fold a rooted tree
- **THEN** strong positions work

#### Scenario: GEN-004 Incomplete policies
- **GIVEN** incomplete policies
- **WHEN** check overloads
- **THEN** constraints exclude them

#### Scenario: GEN-005 Non-default commitments
- **GIVEN** non-default commitments
- **WHEN** reduce a sequence
- **THEN** no implicit default is needed

#### Scenario: GEN-006 Matching hashes and different sums
- **GIVEN** matching hashes and different sums
- **WHEN** compare commitments
- **THEN** values differ

#### Scenario: GEN-007 The same leaves
- **GIVEN** the same leaves
- **WHEN** reduce by range and by iterators
- **THEN** roots agree

#### Scenario: GEN-008 A one-pass range
- **GIVEN** a one-pass range
- **WHEN** reduce with a distinct sentinel
- **THEN** read each value once

#### Scenario: GEN-009 Records and proxies
- **GIVEN** records and proxies
- **WHEN** project the digest
- **THEN** match direct reduction

#### Scenario: GEN-010 A temporary range
- **GIVEN** a temporary range
- **WHEN** compute its root
- **THEN** return an owned value

#### Scenario: GEN-011 Two iterator copies
- **GIVEN** two iterator copies
- **WHEN** increment one
- **THEN** respect its category

#### Scenario: GEN-012 Four leaves
- **GIVEN** four leaves
- **WHEN** walk all orders
- **THEN** visit the expected indices

#### Scenario: GEN-013 An interior path
- **GIVEN** an interior path
- **WHEN** inspect relatives and subtree
- **THEN** positions agree

#### Scenario: GEN-014 Const views
- **GIVEN** const views
- **WHEN** filter then transform
- **THEN** order survives

#### Scenario: GEN-015 An irregular ternary tree
- **GIVEN** an irregular ternary tree
- **WHEN** fold it
- **THEN** emit children first

#### Scenario: GEN-016 Two layouts
- **GIVEN** two layouts
- **WHEN** read logical roots
- **THEN** values agree

#### Scenario: GEN-017 A virtual node and zero digest
- **GIVEN** a virtual node and zero digest
- **WHEN** query cache
- **THEN** absence is distinct

#### Scenario: GEN-018 Cyclic links
- **GIVEN** cyclic links
- **WHEN** exhaust frames
- **THEN** return an error

#### Scenario: GEN-019 Exact and short workspaces
- **GIVEN** exact and short workspaces
- **WHEN** reduce
- **THEN** reject only the short one

#### Scenario: GEN-020 A full tree
- **GIVEN** a full tree
- **WHEN** insert out of bounds
- **THEN** preserve storage

#### Scenario: GEN-021 Value containers
- **GIVEN** value containers
- **WHEN** copy move clear and reuse
- **THEN** ownership is respected

#### Scenario: GEN-022 Maximum sizes
- **GIVEN** maximum sizes
- **WHEN** calculate storage
- **THEN** reject overflow

#### Scenario: GEN-023 Guarded outputs
- **GIVEN** guarded outputs
- **WHEN** emit siblings
- **THEN** guards remain intact

#### Scenario: GEN-024 A custom output iterator
- **GIVEN** a custom output iterator
- **WHEN** emit siblings
- **THEN** advance once per element

#### Scenario: GEN-025 Shared buffers
- **GIVEN** shared buffers
- **WHEN** perform a documented in-place operation
- **THEN** preserve input needed later

#### Scenario: GEN-026 A failing parent
- **GIVEN** a failing parent
- **WHEN** append
- **THEN** no partial root escapes

#### Scenario: GEN-027 Allocation counters
- **GIVEN** allocation counters
- **WHEN** run synchronous paths
- **THEN** no internal allocation

#### Scenario: GEN-028 Every prefix
- **GIVEN** every prefix
- **WHEN** query a frontier
- **THEN** match reconstruction

#### Scenario: GEN-029 Split input
- **GIVEN** split input
- **WHEN** append consecutive ranges
- **THEN** match one append range

#### Scenario: GEN-030 A bounded cache
- **GIVEN** a bounded cache
- **WHEN** insert replace erase
- **THEN** hits reflect contents

#### Scenario: GEN-031 Another policy generation
- **GIVEN** another policy generation
- **WHEN** read cached node
- **THEN** miss

#### Scenario: GEN-032 One leaf edit
- **GIVEN** one leaf edit
- **WHEN** recompute its path
- **THEN** one parent call per level

#### Scenario: GEN-033 Sibling edits
- **GIVEN** sibling edits
- **WHEN** recompute dirty nodes
- **THEN** combine shared ancestors once

#### Scenario: GEN-034 A failed recomputation
- **GIVEN** a failed recomputation
- **WHEN** retry
- **THEN** publish only a complete root

#### Scenario: GEN-035 Two snapshots
- **GIVEN** two snapshots
- **WHEN** copy the changed leaves
- **THEN** reconstruct the newer root

#### Scenario: GEN-036 A valid path
- **GIVEN** a valid path
- **WHEN** check two anchors
- **THEN** accept just the correct root

#### Scenario: GEN-037 Truncated and extended paths
- **GIVEN** truncated and extended paths
- **WHEN** verify
- **THEN** return structural errors

#### Scenario: GEN-038 Related targets
- **GIVEN** related targets
- **WHEN** build a multiproof
- **THEN** deduplicate witnesses

#### Scenario: GEN-039 Conflicting auxiliaries
- **GIVEN** conflicting auxiliaries
- **WHEN** verify multiproof
- **THEN** reject the conflict

#### Scenario: GEN-040 Two proofs
- **GIVEN** two proofs
- **WHEN** merge and extract
- **THEN** verify recovered paths

#### Scenario: GEN-041 A redundant path
- **GIVEN** a redundant path
- **WHEN** normalize compress expand and prune
- **THEN** preserve commitments

#### Scenario: GEN-042 Two anchors
- **GIVEN** two anchors
- **WHEN** verify transition
- **THEN** reject changed new root

#### Scenario: GEN-043 Two log prefixes
- **GIVEN** two log prefixes
- **WHEN** prove consistency
- **THEN** both roots authenticate

#### Scenario: GEN-044 Empty equal and inverted prefixes
- **GIVEN** empty equal and inverted prefixes
- **WHEN** verify
- **THEN** respect prefix order and emptiness

#### Scenario: GEN-045 A non-log policy
- **GIVEN** a non-log policy
- **WHEN** request consistency
- **THEN** exclude by constraints

#### Scenario: GEN-046 Two digest engines
- **GIVEN** two digest engines and a stream containing empty pieces
- **WHEN** hash identical bytes including a zero-length piece after a partial block
- **THEN** outputs agree

#### Scenario: GEN-047 A fixed seed
- **GIVEN** a fixed seed
- **WHEN** vary power-of-two boundaries
- **THEN** match independent reduction

#### Scenario: GEN-048 Mismatch malformed and backend failures
- **GIVEN** mismatch malformed and backend failures
- **WHEN** verify
- **THEN** distinguish three outcomes

#### Scenario: GEN-049 Lane reports
- **GIVEN** lane reports
- **WHEN** check executions
- **THEN** reject empty lanes

#### Scenario: GEN-050 Scenario manifest
- **GIVEN** scenario manifest
- **WHEN** check IDs
- **THEN** detect missing and duplicate entries

#### Scenario: BTC-001 No leaves
- **GIVEN** no leaves
- **WHEN** reduce
- **THEN** zero and no mutation

#### Scenario: BTC-002 One leaf
- **GIVEN** one leaf
- **WHEN** reduce
- **THEN** same digest

#### Scenario: BTC-003 Two leaves
- **GIVEN** two leaves
- **WHEN** reduce
- **THEN** known root

#### Scenario: BTC-004 Reversed leaves
- **GIVEN** reversed leaves
- **WHEN** reduce
- **THEN** root changes

#### Scenario: BTC-005 Three distinct leaves
- **GIVEN** three distinct leaves
- **WHEN** duplicate final
- **THEN** no mutation

#### Scenario: BTC-006 Three and four leaves
- **GIVEN** three and four leaves
- **WHEN** repeat final explicitly
- **THEN** same root and different flags

#### Scenario: BTC-007 A b b c
- **GIVEN** A B B C
- **WHEN** check real siblings
- **THEN** no mutation

#### Scenario: BTC-008 A b a b
- **GIVEN** A B A B
- **WHEN** check parents
- **THEN** mutation

#### Scenario: BTC-009 Five leaves
- **GIVEN** five leaves
- **WHEN** reduce
- **THEN** known root

#### Scenario: BTC-010 Prefixes to 65
- **GIVEN** prefixes to 65
- **WHEN** stream
- **THEN** match independent rebuilds

#### Scenario: BTC-011 Display txid
- **GIVEN** display txid
- **WHEN** reverse twice
- **THEN** restore original

#### Scenario: BTC-012 Five leaves
- **GIVEN** five leaves
- **WHEN** prove each
- **THEN** all authenticate

#### Scenario: BTC-013 An explicit odd sibling
- **GIVEN** an explicit odd sibling
- **WHEN** add it to the path
- **THEN** reject

#### Scenario: BTC-014 A different leaf
- **GIVEN** a different leaf
- **WHEN** verify
- **THEN** false

#### Scenario: BTC-015 Bad index and excess path
- **GIVEN** bad index and excess path
- **WHEN** verify
- **THEN** error

#### Scenario: BTC-016 Ten testnet blocks
- **GIVEN** ten testnet blocks
- **WHEN** derive txids and roots
- **THEN** match headers

#### Scenario: BTC-017 Testnet genesis
- **GIVEN** testnet genesis
- **WHEN** hash transaction
- **THEN** equal header root

#### Scenario: BTC-018 Two segwit blocks
- **GIVEN** two SegWit blocks
- **WHEN** compute both trees
- **THEN** match commitments

#### Scenario: BTC-019 A coinbase
- **GIVEN** a coinbase
- **WHEN** form witness input
- **THEN** zero first leaf

#### Scenario: BTC-020 Reserved value
- **GIVEN** reserved value
- **WHEN** hash witness pair
- **THEN** match output

#### Scenario: BT2-001 Empty file
- **GIVEN** empty file
- **WHEN** build
- **THEN** omit root

#### Scenario: BT2-002 One byte
- **GIVEN** one byte
- **WHEN** build
- **THEN** single digest

#### Scenario: BT2-003 16383 bytes
- **GIVEN** 16383 bytes
- **WHEN** build
- **THEN** no extra padding

#### Scenario: BT2-004 16384 bytes
- **GIVEN** 16384 bytes
- **WHEN** build
- **THEN** one block

#### Scenario: BT2-005 16385 bytes
- **GIVEN** 16385 bytes
- **WHEN** build
- **THEN** two hashes

#### Scenario: BT2-006 32769 bytes
- **GIVEN** 32769 bytes
- **WHEN** build
- **THEN** fourth leaf zero

#### Scenario: BT2-007 65537 bytes
- **GIVEN** 65537 bytes
- **WHEN** build
- **THEN** known root and pieces

#### Scenario: BT2-008 Three pieces
- **GIVEN** three pieces
- **WHEN** reconstruct
- **THEN** match file root

#### Scenario: BT2-009 Empty heights 0 to 2
- **GIVEN** empty heights 0 to 2
- **WHEN** pad
- **THEN** recursive zero chain

#### Scenario: BT2-010 Piece boundary
- **GIVEN** piece boundary
- **WHEN** cross by one
- **THEN** publish only above it

#### Scenario: BT2-011 Four piece lengths
- **GIVEN** four piece lengths
- **WHEN** rebuild
- **THEN** same root

#### Scenario: BT2-012 Invalid piece sizes
- **GIVEN** invalid piece sizes
- **WHEN** check
- **THEN** fail before consuming

#### Scenario: BT2-013 Independent files
- **GIVEN** independent files
- **WHEN** reuse workspace
- **THEN** no contamination

#### Scenario: BT2-014 Fragmented blocks
- **GIVEN** fragmented blocks
- **WHEN** feed incremental hasher
- **THEN** stable root

#### Scenario: BT2-015 Nine sizes
- **GIVEN** nine sizes
- **WHEN** compare FileHasher
- **THEN** roots agree

#### Scenario: BT2-016 Aligned request
- **GIVEN** aligned request
- **WHEN** verify
- **THEN** authenticate range

#### Scenario: BT2-017 Leaves and pieces
- **GIVEN** leaves and pieces
- **WHEN** verify both
- **THEN** same root

#### Scenario: BT2-018 Invalid alignment and length
- **GIVEN** invalid alignment and length
- **WHEN** generate
- **THEN** error

#### Scenario: BT2-019 Partial response
- **GIVEN** partial response
- **WHEN** verify
- **THEN** error

#### Scenario: BT2-020 Changed piece
- **GIVEN** changed piece
- **WHEN** verify
- **THEN** false

#### Scenario: MLS-001 In-order node navigation
- **GIVEN** all ten MLS working-group tree-math fixtures
- **WHEN** the adapter enumerates every logical position
- **THEN** all 2,036 positions agree on child, parent and sibling indices including absent links

#### Scenario: MLS-002 Index domains
- **GIVEN** capacities of one and eight leaves
- **WHEN** the adapter maps node addresses to in-order indices
- **THEN** leaf j occupies 2j and the root occupies capacity minus one

#### Scenario: MLS-003 Elided right edge
- **GIVEN** a transmitted tree with internal blanks and an omitted right edge
- **WHEN** the adapter materializes the logical nodes
- **THEN** the smallest perfect tree is restored and re-encoding preserves the input

#### Scenario: MLS-004 Missing final node
- **GIVEN** an empty ratchet tree vector or one ending in a blank
- **WHEN** the adapter checks the transmission
- **THEN** decoding fails before the tree can be used

#### Scenario: MLS-005 Canonical variable lengths
- **GIVEN** lengths 63, 64, 16383 and 16384
- **WHEN** a vector header is encoded and decoded
- **THEN** widths are one, two, two and four octets with the required prefix bits

#### Scenario: MLS-006 Malformed fields
- **GIVEN** a nonminimal or reserved length, a truncated field, an invalid optional or a wrong node type
- **WHEN** the adapter decodes the tree
- **THEN** the malformed input is rejected

#### Scenario: MLS-007 Indexed blanks
- **GIVEN** blank leaves zero and one and SHA-256
- **WHEN** the adapter folds the leaf positions
- **THEN** the two distinct commitments match their published test answers

#### Scenario: MLS-008 Blank immediate parent
- **GIVEN** a blank parent above blank leaves zero and one
- **WHEN** the adapter hashes the absent parent payload and both length-prefixed child digests
- **THEN** SHA-256 matches the known parent digest

#### Scenario: MLS-009 First occupied root
- **GIVEN** the first tree-validation vector
- **WHEN** the adapter folds the two leaves and the occupied parent
- **THEN** node one matches the independent working-group root

#### Scenario: MLS-010 Full tree validation
- **GIVEN** the 98 working-group public trees
- **WHEN** each logical tree is folded in postorder
- **THEN** the sink records all 3,178 expected tree hashes

#### Scenario: MLS-011 Ordered resolutions
- **GIVEN** every node in the validation corpus
- **WHEN** blank parents concatenate child resolutions left first
- **THEN** the 3,178 resulting lists match the reference including empty lists

#### Scenario: MLS-012 Suite dispatch
- **GIVEN** suites one through seven and an unsupported number
- **WHEN** the adapter selects a digest
- **THEN** the first three use SHA-256, the next three use SHA-512, seven uses SHA-384 and the unknown suite is refused

#### Scenario: MLS-013 Unmerged descendants
- **GIVEN** an occupied parent with unmerged leaves
- **WHEN** its resolution is formed
- **THEN** its own node index precedes the ordered node indices of the unmerged leaves

#### Scenario: MLS-014 Filtered direct path
- **GIVEN** leaf A in RFC 9420 Table 2
- **WHEN** each ancestor is paired with the copath child before excluding empty resolutions
- **THEN** the surviving in-order pairs are (1, 2) and (7, 11)

#### Scenario: MLS-015 Add proposals
- **GIVEN** both working-group Add proposals and their prior trees
- **WHEN** each new leaf fills the first vacancy, extending the tree when needed
- **THEN** the candidate encoding, original hash and resulting hash agree with the vector

#### Scenario: MLS-016 Update proposal
- **GIVEN** the working-group Update proposal and its sender
- **WHEN** the sender leaf is replaced and its direct path is blanked
- **THEN** the candidate encoding and both root hashes match the vector

#### Scenario: MLS-017 Remove proposals
- **GIVEN** the two working-group Remove proposals
- **WHEN** the corresponding leaves and paths are blanked and empty right halves removed
- **THEN** the candidate encodings and both root hashes match their vectors

#### Scenario: MLS-018 Parent metadata
- **GIVEN** a cached tree and a change to one parent payload
- **WHEN** the affected path is recomputed
- **THEN** only the modified parent and its ancestors receive new hashes

#### Scenario: MLS-019 Original sibling tree
- **GIVEN** a parent with an unmerged descendant in its sibling subtree
- **WHEN** that leaf is blanked and removed from descendant unmerged lists for the parent hash
- **THEN** the original sibling digest and the resulting ParentHashInput hash match independent values

#### Scenario: MLS-020 Selective reconstruction
- **GIVEN** trees cached before the five working-group proposals
- **WHEN** a candidate is built exclusively from the prior tree and proposal
- **THEN** selective reconstruction reuses unaffected commitments and matches the full rebuild

#### Scenario: UTR-001 Empty stump

- **GIVEN** a newly constructed snapshot
- **WHEN** its slots and historical count are inspected
- **THEN** there are no roots and no additions

#### Scenario: UTR-002 First leaf

- **GIVEN** a single prehashed input
- **WHEN** it is appended
- **THEN** the leaf itself is the sole root

#### Scenario: UTR-003 Two children

- **GIVEN** SHA-256 digests of bytes zero and one
- **WHEN** they become siblings in this order
- **THEN** SHA-512/256 of their ordered bytes matches the Rust parent digest

#### Scenario: UTR-004 Peak order

- **GIVEN** each prefix from one through fifteen insertions
- **WHEN** the frontier peaks are inspected from high to low
- **THEN** those heights are the set bits of the count in descending order

#### Scenario: UTR-005 Carry from seven to eight

- **GIVEN** seven historical leaves and three peaks
- **WHEN** an eighth leaf arrives
- **THEN** one height-three peak replaces the earlier peaks

#### Scenario: UTR-006 Eight known leaves

- **GIVEN** SHA-256 of each byte from zero through seven
- **WHEN** the eight leaves are appended
- **THEN** the unique root matches the published b151a956 vector

#### Scenario: UTR-007 Insertion vectors

- **GIVEN** the four rustreexo insertion cases
- **WHEN** each input byte becomes an independently hashed leaf
- **THEN** every ordered root list equals its fixture

#### Scenario: UTR-008 Proof vectors

- **GIVEN** thirteen rustreexo proof cases
- **WHEN** the decoder associates the supplied targets with their values
- **THEN** twelve verify and the altered witness returns false

#### Scenario: UTR-009 Empty proof

- **GIVEN** zero claimed targets
- **WHEN** the witness has no helpers
- **THEN** verification succeeds without hashing

#### Scenario: UTR-010 Unsorted targets

- **GIVEN** the unsorted sequence 5, 3, 1
- **WHEN** ordered sibling positions are derived
- **THEN** each target retains its original preimage and verification succeeds

#### Scenario: UTR-011 Promoted positions

- **GIVEN** local positions 0, 9, 11 in an eight-leaf allocation
- **WHEN** they are verified with preimages 0, 3, 7
- **THEN** the promoted leaves verify at their actual rows

#### Scenario: UTR-012 Complete cover

- **GIVEN** every leaf of a complete peak
- **WHEN** its proof is generated
- **THEN** the proof needs no additional siblings

#### Scenario: UTR-013 Several roots

- **GIVEN** targets in distinct trees
- **WHEN** one proof covers the batch
- **THEN** each computed root must match its own trusted slot

#### Scenario: UTR-014 Malformed batch

- **GIVEN** duplicate or invalid targets or extra helpers
- **WHEN** the batch is checked
- **THEN** verification returns a structural error

#### Scenario: UTR-015 Deletion vectors

- **GIVEN** fourteen rustreexo deletion cases
- **WHEN** each old proof is authenticated and its targets removed
- **THEN** ordered roots equal the fixture and historical counts stay constant

#### Scenario: UTR-016 Promotion and empty root

- **GIVEN** a two-leaf peak
- **WHEN** one leaf is removed and then its promoted sibling is removed
- **THEN** the root first equals the survivor and later occupies a vacant slot

#### Scenario: UTR-017 Mixed batch

- **GIVEN** a verified deletion that vacates a peak
- **WHEN** further additions consume that slot
- **THEN** the additions observe the post-deletion state and increment only historical count

#### Scenario: UTR-018 Update vectors

- **GIVEN** eight rustreexo update-data cases
- **WHEN** a new snapshot and change log are calculated
- **THEN** previous count, destroyed positions and every added and removed pair match the fixture

#### Scenario: UTR-019 Retained proof vectors

- **GIVEN** eight prior proofs with retention choices
- **WHEN** the corresponding verified changes are applied
- **THEN** refreshed ordered targets and values match and their proofs verify against the new roots

#### Scenario: UTR-020 Failed transition

- **GIVEN** an old proof with a changed sibling
- **WHEN** a caller attempts a mixed update
- **THEN** the operation fails and the original snapshot remains unchanged

#### Scenario: MSM-001 Empty and occupied zero-sum leaves
- **GIVEN** an empty value and a nonempty value both carrying zero
- **WHEN** the profile commits each value
- **THEN** only the empty value produces SHA-256 of eight zero bytes

#### Scenario: MSM-002 Empty subtree chains
- **GIVEN** the canonical empty leaf
- **WHEN** both branch versions construct all 256 empty parents
- **THEN** all 257 commitments agree and yield the known empty root

#### Scenario: MSM-003 Key direction
- **GIVEN** distinct keys with a single bit at 0, 7, 8, 15, 16, 127, 128, 254 or 255
- **WHEN** the profile walks the path
- **THEN** it selects the right child only at that depth

#### Scenario: MSM-004 Sum serialization
- **GIVEN** an asset amount of 0x0102030405060708
- **WHEN** the profile serializes an amount
- **THEN** it emits bytes 1 to 8 in increasing order

#### Scenario: MSM-005 Aggregate parent commitment
- **GIVEN** keys starting with 0 and 1, values left and right, and sums 3 and 5
- **WHEN** BranchV0 constructs their sparse tree
- **THEN** the digest matches the known V0 vector and the root sum is 8

#### Scenario: MSM-006 Individual child amounts
- **GIVEN** the same two keys, values and sums
- **WHEN** BranchV1 constructs their sparse tree
- **THEN** the digest matches the known V1 vector and the root sum is 8

#### Scenario: MSM-007 Empty subtrees in BranchV1
- **GIVEN** both canonical empties and occupied zero-sum children
- **WHEN** BranchV1 computes the parents
- **THEN** only the canonical empty pair shares BranchV0's commitment

#### Scenario: MSM-008 Checked insertion
- **GIVEN** a tree at the maximum unsigned 64-bit sum
- **WHEN** a new leaf would increase the sum
- **THEN** the operation reports overflow without changing the root or storage

#### Scenario: MSM-009 Sharing long prefixes
- **GIVEN** two keys differing only at the last bit
- **WHEN** both are inserted
- **THEN** the tree occupies exactly 258 nodes including the shared path

#### Scenario: MSM-010 Taproot Assets reference tree
- **GIVEN** 10,000 leaves in the pinned proof corpus
- **WHEN** the C++ implementation inserts them
- **THEN** both the digest and the sum 21467536808295 match the published root

#### Scenario: MSM-011 Reference inclusion
- **GIVEN** all 1,000 inclusion proofs from the pinned tree
- **WHEN** each is expanded and verified against the external commitment
- **THEN** every proof authenticates its claimed value and sum

#### Scenario: MSM-012 Reference exclusion
- **GIVEN** all ten exclusion proofs from the pinned tree
- **WHEN** the verifier uses the canonical empty leaf
- **THEN** every proof authenticates its absent key

#### Scenario: MSM-013 Root metadata
- **GIVEN** a trusted digest paired with an incorrect sum
- **WHEN** an otherwise valid proof is checked
- **THEN** verification returns false

#### Scenario: MSM-014 Path orientation
- **GIVEN** a proof for one side of an asymmetric branch
- **WHEN** verification uses a key on the other side
- **THEN** verification returns false

#### Scenario: MSM-015 Canonical proof compression
- **GIVEN** full paths with zero, some or all siblings empty
- **WHEN** paths are packed, unpacked and packed again
- **THEN** their bytes and commitments are preserved

#### Scenario: MSM-016 Invalid proof encodings
- **GIVEN** an inconsistent count, invalid bitmap, truncation or trailing bytes
- **WHEN** the reference adapter decodes the proof
- **THEN** a structural error is returned

#### Scenario: MSM-017 Overflow in a witness
- **GIVEN** a sibling whose sum would overflow a checked addition
- **WHEN** the verifier walks the path
- **THEN** it propagates an arithmetic error

#### Scenario: MSM-018 Replacing assets
- **GIVEN** each replacement corpus and its existing leaves
- **WHEN** every replacement is applied in order
- **THEN** the computed root and total match the published result

#### Scenario: MSM-019 Deleting assets
- **GIVEN** each deletion corpus
- **WHEN** its specified keys are erased
- **THEN** the keys are absent and the root and total match the reference

#### Scenario: MSM-020 Rejected transitions and policy versions
- **GIVEN** the invalid insertion corpus and separate branch version snapshots
- **WHEN** an insertion overflows or a verifier uses the wrong version
- **THEN** the failed insertion preserves the prior state and the version mismatch returns false
