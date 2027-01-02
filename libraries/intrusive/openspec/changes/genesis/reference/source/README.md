# WebCPP.Intrusive

WebCPP.Intrusive extends the Boost.Intrusive programming model for applications
that control the lifetime and placement of their objects. It combines public
Boost hooks, value traits and graph algorithms with external slot tables,
implicit geometry, paths and proof algorithms. This is a local C++23 reference
for review in the 0.1.0 development series.

Keep the records where your application already stores them. Bind a view or
container to that storage, or pass an existing table to the free algorithms.
Select how to combine records in your own code. The headers in `include/`
require WebCPP.Config and Boost. They work without a cryptographic provider.

[Choose a container](doc/catalog.adoc) compares streams, materialized trees,
history, sparse keys, prefix dictionaries, versions, caches and graphs.
The table distinguishes configuration aliases, borrowed views and stored
state. The 13-input example shows what survives each insertion.

## Read the guide

Begin with [four records and one root](doc/introduction.adoc). The
[container tables](doc/catalog.adoc) compare what each structure retains.
The [member guide](doc/member-guide.adoc) contrasts extending a stream with
replacing an existing leaf. Use the [concepts and algorithms](doc/contracts.adoc)
to adapt an external representation. The [reading guide](doc/reading.adoc)
connects those choices to textbooks, papers, specifications and source code.

Build the [complete guide](doc/intrusive.adoc) as described below to follow
the links from the tables to declarations extracted by MrDocs.

[Choose a tree](doc/trees.adoc) explains the original four aliases, the checked
capability matrix and the lifetime of the backing records. Follow the selector
from an option pack to its operational traits, change a dense table from
records to columns and trace the paths shared by two sparse keys. Follow a Bitcoin
append [from C++ to the C backend](doc/tree-comparison.adoc).

## Choose a first example

| Goal | Program |
| --- | --- |
| Compare four trees and change record storage | [Thirteen inputs](example/intrusive/examples/trees/tree.cpp) |
| Choose one Bitcoin provider | [Typed frontier](example/intrusive/examples/bitcoin/bitcoin_frontier.cpp) |
| Compare padding, promotion and multiple roots | [Merkle constructions](example/intrusive/examples/composition/merkle_profiles.cpp) |
| Reuse an existing level index | [External frontier](example/intrusive/examples/bitcoin/external_frontier.cpp) |
| Check a block header and a path | [Bitcoin](example/intrusive/examples/bitcoin/bitcoin.cpp) |
| Fold a Bitcoin script tree with tagged hashes | [BIP 341](example/intrusive/examples/bitcoin/taproot.cpp) |
| Check a published piece layer | [BitTorrent v2](example/intrusive/examples/torrent/bittorrent.cpp) |
| Bind asset sums to sparse keys | [Taproot Assets](example/intrusive/examples/mssmt/mssmt.cpp) |
| Walk public member records | [MLS with Boost.Graph](example/intrusive/examples/mls/linked_mls.cpp) |
| Hash a blank subtree by position | [MLS TreeHashInput](example/intrusive/examples/mls/mls.cpp) |
| Update a forest and a retained witness | [Utreexo](example/intrusive/examples/utreexo/utreexo.cpp) |
| Check two authenticated log lengths | [RFC 9162](example/intrusive/examples/ct/consistency.cpp) |

## Reuse a worked example

[Example headers and programs](example/README.md) are available in this
source tree. Their names and behavior may change. The library include
directory and `/webcpp/intrusive//intrusive` expose only generic structures
and algorithms. To try the block example, add `example/` to your include
path, select WebCPP.Hash as a dependency and include
`<intrusive/examples/bitcoin/frontier.hpp>`. The type
`webcpp::intrusive::examples::bitcoin::bitcoin_frontier` belongs to
that example. Pin the example sources with your application if needed.

## Compute a block commitment

The [quick start](example/intrusive/examples/bitcoin/bitcoin_frontier.cpp) supplies five raw transaction
IDs and 32 caller-owned optional slots. Three slots would suffice. Each ID
starts with a byte from 1 to 5 and ends with 31 zero bytes. The raw root is
`2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7`.
The [proof example](example/intrusive/examples/bitcoin/bitcoin.cpp) checks the fifth transaction against
this independent anchor.

The [frontier](include/webcpp/intrusive/frontier.hpp) implements the ordered
reduction. The [Bitcoin example rules](example/intrusive/examples/bitcoin/frontier.hpp) select
the digest, combine siblings and detect mutations. The [BitTorrent example
rules](example/intrusive/examples/torrent/frontier.hpp) give the same frontier a different
leaf type and padding rule. The protocol types live under `example/` and are
compiled only by clients that include them.

## Reuse a client data structure

Start with [the algorithm guide](doc/algorithms.adoc). To reduce an input
range, include [compute_root.hpp](include/webcpp/intrusive/algorithm/compute_root.hpp).
Choose a configured frontier or supply a table and the operations for
parents, an unpaired child and an empty stream. See the
[beginner tutorial](doc/frontier.adoc). [algorithm.hpp](include/webcpp/intrusive/algorithm.hpp)
collects the algorithm families independently of the concrete containers.
Keep binding, link integrity and publication in the representation. New
algorithms must demonstrate reuse with an external client.

## Build in a disposable WebCPP checkout

Place this directory at `libs/intrusive`. The superproject registers
`/webcpp/intrusive//intrusive` through build.jam. Use Boost 1.93 and the
normal WebCPP toolchain configuration. From the superproject root run

```sh
b2 -a --dump-tests --out-xml=intrusive.xml libs/intrusive/test libs/intrusive/example
python3 tools/report/report.py --lane native=intrusive.xml --out bin/intrusive-report
b2 libs/intrusive/doc
```

Start with the [guide](doc/intrusive.adoc). Structural clients can include
`<webcpp/intrusive/geometry.hpp>` alone. Only the concrete hash clients link
the public `/webcpp/hash//hash` target. Normal tests use local data. The larger
corpora have a separate opt-in runner in the proposal.

Distributed under the [Boost Software License 1.0](LICENSE_1_0.txt).

## Experimental prefix indexes

Start with [a binary label](example/intrusive/examples/radix/radix_quick.cpp).
The [prefix guide](doc/prefix.adoc) explains copied labels, slot planning and
the difference between matching ancestors and enumerating completions.
For authenticated paths see [path compression](doc/compact.adoc). Byte-oriented
clients can choose [burst and hash buckets](doc/buckets.adoc) or
[static dictionaries](doc/succinct.adoc). The protocol examples supply their
own hash operations. These additions are under evaluation.
