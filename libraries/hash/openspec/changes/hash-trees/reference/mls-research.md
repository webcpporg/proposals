# MLS public tree research

The checked-out hash library is d60c59290343f03a9e92106db244e843efccd6e2.
The sources in mls-sources.csv were read in local checkouts. The WG
repository supplies no license file for redistribution. Keep input corpora
out of the candidate library. Equivalent copies in other projects indicate
which cases they exercise, without multiplying the number of independent
oracles. The inventory records the licenses of the repositories, which do
not necessarily license data copied from elsewhere.

| Normative or architectural input | SHA-256 |
| --- | --- |
| https://www.rfc-editor.org/rfc/rfc9420.txt | 251ab11076c43fd4b8dc080a068a8caaf55e2fc5e6aa61d4274961627f32624b |
| https://www.rfc-editor.org/rfc/inline-errata/rfc9420.html | 184fc347d51b1e629284aa32a6ce7651bab08cc4ee70fe2256597eefa77355df |
| https://www.rfc-editor.org/rfc/rfc9750.txt | 6aa156c5592f99802aae9c39510bf347cacee4abdb1c34baab4c933a6cd992dd |
| https://www.iana.org/assignments/mls/mls.xml | 0c19ef3d0d3523a064f397e94d02cbbde9d14a8e64414a7abd61be978a73b757 |

RFC 9420 sections 2.1, 4.1, 7, 12.1, 12.4.3.3 and appendix C control
the adapter. Verified erratum 8031 capitalizes a word in section 7.9 and
leaves serialization intact. RFC 9750 section 6.4 places policy for public
tree distribution at the application layer. The IANA registry updated
2025-11-17 gives SHA-256 for suites 1 to 3, SHA-512 for 4 to 6 and
SHA-384 for 7. The corpus contains fourteen validation trees per suite.

### Wire and topology observations

* Omitted trailing nodes occupy logical positions. Extend to the smallest
  perfect tree, rejecting an empty vector or a trailing blank. Even node
  index 2j encodes leaf j. The root for L leaves is L - 1.
* Optional tags are 0 or 1. Variable lengths use one, two or four bytes,
  shortest form, maximum 2^30 - 1. Digest length 64 encodes as 40 40 hex.
* The serialized tree stores optional tagged nodes. TreeHashInput moves
  the type tag outside the optional, includes the four-byte index for
  leaves, and appends two length-delimited child digests for parents.
  A blank leaf's digest is unique to its position.
* A nonblank resolution begins with its own node index followed by
  unmerged leaf indices converted to node indices. Blank parents concatenate
  left then right, and blank leaves return an empty list. Pair each ancestor
  with its sibling subtree before filtering by sibling resolution.
* ParentHashInput binds the public key, upstream parent hash and original
  sibling tree hash. Remove the parent's unmerged leaves from the sibling
  subtree and its unmerged lists before hashing. The sibling may require
  a different cached commitment for each exclusion set.
* Adding fills the first gap, extending if necessary, and inserts the leaf
  index into each occupied ancestor's sorted list. Updating replaces the
  sender and blanks its path. Removing blanks the indicated leaf and path
  and truncates all-empty right halves. All five working-group operations
  use suite 1. Their post-state bytes and hashes are expected values only.

### Reference comparison

OpenMLS in openmls/src/treesync/diff.rs stages changes against an immutable
tree, computes the left and right hashes recursively, supports an exclusion
set, and zips direct paths with copath resolutions. Its treesync_node.rs
has Option node wrappers. Despite their cache comments, the node structs
in this revision do not hold cached subtree hashes. TreeSync stores the
root hash. Its tests_and_kats/kats/kat_tree_validation.rs checks nodes
using the selected provider's supported suites. The candidate can exercise
all seven suites using only the digest tags.

mls-rs in mls-rs/src/tree_kem/tree_hash.rs holds a flat hash array and
enqueues parents of changed leaves. The queue can repeat a parent when
two siblings change. Use a single ordered visit for each dirty ancestor.
The original hash code distinguishes ancestors' exclusion sets.
parent_hash.rs authenticates chains and tree_validator.rs checks unmerged
sets, tree hashes, parent hashes and leaf validity. Signature, identity
and group-level checks remain outside the hash adapter.

MLSpp uses a C++ tree slice and validates original parent hashes against
resolutions. ts-mls compares every decoded node hash and resolution. mls-go
dispatches interop vectors by suite availability, and mls_stuff compares
serialized before and after states. After JSON parsing, the TypeScript,
OpenMLS and Go copies of the three WG suites agree. The Python copy of the
third operation differs in the proposal and the two expected post-state
fields. Treat it as a separate case. The first eight math cases also occur
in mls-rs, whose separate tree_hash.json supplies seven more root answers.

The WG tree-math data contain 2,036 node positions in ten trees of one to
512 leaves. The 98 validation trees carry 3,178 hashes and 3,178
resolutions. The five proposal types are Add, Add, Update, Remove and
Remove, with the last two removing leaves 8 and 4. These counts come from
fixture inspection. They do not assert a test pass.
