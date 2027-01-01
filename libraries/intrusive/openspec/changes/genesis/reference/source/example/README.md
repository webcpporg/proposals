# Reusing the examples

These files are examples. Their names, signatures and behavior may change
without an API deprecation period. The library target and umbrella expose
only the generic structures and algorithms. They do not install or import
the application headers. There are no Bitcoin, torrent or other protocol
targets to link.

To reuse the code, keep the example sources with the version you reviewed.
Add `libs/intrusive/example` to the **consuming program's** include path
in a WebCPP checkout. From this source archive the corresponding directory
is `source/example`. An application can then include
`"intrusive/examples/bitcoin/merkle.hpp"`. Its declarations are in
`webcpp::intrusive::examples::bitcoin`. The usual angle-bracket spelling
also works with the same include directory.

For a digest example, select both `/webcpp/intrusive//intrusive` and
`/webcpp/hash//hash`. The [example Jamfile](Jamfile) sets these dependencies
per executable. The [linked records](intrusive/examples/mls/linked_mls.cpp)
program needs only the generic library.

For an introduction without a digest provider, run
[the tree example](intrusive/examples/trees/tree.cpp). It compares three
representations using addition and needs only the generic library.

## Find a starting point

Each row names a subdirectory of `intrusive/examples/` and the final component
of the example helper namespace under `webcpp::intrusive::examples`. Programs
and their `.expected` files live beside the headers.

| Directory | Reusable helpers | Programs |
|---|---|---|
| `bitcoin` | [Transaction parents](intrusive/examples/bitcoin/merkle.hpp), [frontier](intrusive/examples/bitcoin/frontier.hpp), [BIP 341](intrusive/examples/bitcoin/taproot.hpp) | [Block root](intrusive/examples/bitcoin/bitcoin_frontier.cpp), [path](intrusive/examples/bitcoin/bitcoin.cpp), [external table](intrusive/examples/bitcoin/external_frontier.cpp), [script tree](intrusive/examples/bitcoin/taproot.cpp) |
| `torrent` | [BEP 52 blocks and pieces](intrusive/examples/torrent/merkle.hpp), [frontier](intrusive/examples/torrent/frontier.hpp) | [File and range verification](intrusive/examples/torrent/bittorrent.cpp) |
| `mls` | [Public ratchet tree](intrusive/examples/mls/tree.hpp) | [Indexed blanks](intrusive/examples/mls/mls.cpp), [linked records](intrusive/examples/mls/linked_mls.cpp) |
| `utreexo` | [Stump and proofs](intrusive/examples/utreexo/forest.hpp), [frontier](intrusive/examples/utreexo/frontier.hpp) | [Peak update](intrusive/examples/utreexo/utreexo.cpp) |
| `mssmt` | [Sum commitments and proofs](intrusive/examples/mssmt/tree.hpp) | [Taproot Assets](intrusive/examples/mssmt/mssmt.cpp) |
| `ct` | [RFC 9162 log](intrusive/examples/ct/frontier.hpp), [consistency](intrusive/examples/ct/consistency.hpp) | [Prefix proof](intrusive/examples/ct/consistency.cpp) |

The [composition example](intrusive/examples/composition/merkle_profiles.cpp)
combines three examples. It illustrates how the same structural algorithms
handle padding, promotion and multiple peaks.

## Copying one example

Copy the directory you need and its shared [support](intrusive/examples/support)
files, preserving the `intrusive/examples/` prefix. Choose
[digest.hpp](intrusive/examples/support/digest.hpp) for one update per field
or [hash_provider.hpp](intrusive/examples/support/hash_provider.hpp) for a
byte stream that skips empty spans. Both use WebCPP.Hash. Keep
`fixture.hpp`, `sequence_fixture.hpp` and the expected outputs with the
demonstration program. The reusable helpers have no dependency on those
fixtures. Only applications that include helpers from several directories
need the corresponding additional files.
