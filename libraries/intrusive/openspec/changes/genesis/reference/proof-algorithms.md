# Proof algorithms over client representations

The direct includes below expose free functions in `webcpp::intrusive`.
The directory records the dependency boundary. Each client can supply
its own source representation, buffers and fallible composition operation.
Only the chosen callables determine how commitments are calculated.

| Include below `webcpp/intrusive/` | What the client supplies | What the algorithm does |
|---|---|---|
| [algorithm/sequence.hpp](source/include/webcpp/intrusive/algorithm/sequence.hpp) | A reader by height and offset, or a borrowed sequence and a trusted anchor | Generate and verify inclusion witnesses and aligned range responses. Parent callbacks receive the child height. |
| [algorithm/consistency.hpp](source/include/webcpp/intrusive/algorithm/consistency.hpp) | An interval reader by first leaf and count, or a witness and two trusted roots | Generate or verify append-only prefix and aligned subtree witnesses. Both zero-origin and explicit interval overloads remain available. |
| [algorithm/multiproof.hpp](source/include/webcpp/intrusive/algorithm/multiproof.hpp) | An in-order reader, arithmetic geometry, independent context and caller spans | Generate, validate, normalize, authenticate, merge, extract and update canonical covers. Parent callbacks receive their in-order index. |
| [algorithm/sparse.hpp](source/include/webcpp/intrusive/algorithm/sparse.hpp) | Key decisions, canonical empties, sibling commitments and a parent function | Check prefix capacity, verify presence, absence and transitions, and compress or expand witnesses. Parent callbacks receive their height above the leaves. |

The small descriptors live beside their consumers. For instance,
`multiproof_view` borrows two spans, and `perfect_tree` describes
positions arithmetically. Neither stores commitments. The sparse path
concepts and `lsb_path` are usable without binding an arena. A key with
its own bit reader can be entirely unrelated to a byte array.

The range verifier reduces the complete requested segment before
applying the uncovered siblings. It uses a local bounded array of optional
commitments, the internal peak buffer and the same free append algorithm
as incremental clients. This keeps the order of child callbacks,
including base-layer offsets, independent of the public frontier's
options. No algorithm header imports a public container or includes
Boost.Intrusive. Arena mutation, key extraction options and the external
sparse slot layouts remain in [sparse.hpp](source/include/webcpp/intrusive/sparse.hpp).

## Compatibility and lifetime

Earlier draft clients include `sequence.hpp`, `consistency.hpp` or
`multiproof.hpp` directly. These three compatibility headers forward
to the corresponding algorithm header. The earlier sequence include
also retains access to the incremental frontier interface used by
[the Bitcoin control](source/test/sequence_bitcoin.cpp). The sparse
arena header includes the sparse algorithms. The dependency is one-way
in each case. Only one definition of each operation exists.

Keep reader inputs stable and output spans disjoint while generating a
witness. A returned view borrows its records. On generation failure discard
the partially written output. A well-shaped witness for another root yields
a successful result containing false. Structural failures and failed reads
or combinations propagate errors. The caller supplies the trusted root,
layout and snapshot context independently of the witness.

## Focused check

[algorithm_proofs.cpp](source/test/algorithm_proofs.cpp) includes all four
algorithm headers directly. It projects one member from a client-owned
array of records. The root record is inaccessible, so a successful proof
must be reconstructed from the supplied children. An order-sensitive
test operation computes 31 times the left value plus the right value.
The independently specified four-leaf root is 1,120. The input also
exercises range callback order and failure propagation, an unsorted
multiproof request, a changed generation, log consistency, two key
representations, sparse absence and a compressed path round trip.

Before extraction, GCC 14.2 with C++23 and `-fsyntax-only` rejected
this source at its first include, `algorithm/consistency.hpp`.
Individual include probes for all four paths also exited 1 with the
corresponding missing header. This RED check covers the new include
boundary. The prior public operations already had behavioral tests.

After extraction, GCC 14.2 compiled each new header alone with exceptions
disabled. The four `-M` dependency listings contained no Boost.Intrusive
header, public frontier, sparse arena or dense table. The direct client
passed with GCC 14.2 and native Clang 24.0.0git, each with exceptions
enabled and disabled. The Clang executable came from the Emscripten SDK
and targeted x86-64 Linux. The WASI SDK compiler on PATH supported host
syntax checking only. The GCC compatibility runs also passed in both
modes for `sequence`, `sequence_bitcoin`, `sequence_bittorrent`,
`consistency`, `multiproof`, `sparse_test` and `sparse_allocation_test`.

Run the focused check from the reference directory using the local
superproject and Boost include root. To reproduce the native Clang
run, select its executable with `CXX`.

```sh
set -eu
out=$(mktemp -d)
set -- -std=c++23 -Wall -Wextra -Werror -Isource/include -Isource/example \
    -isystem "$BOOST_INCLUDE" -I"$WEB_CPP/libs/hash/include" \
    -I"$WEB_CPP/libs/config/include" -I"$WEB_CPP/libs/secure/include"
"${CXX:-g++}" "$@" source/test/algorithm_proofs.cpp -o "$out/proofs"
"$out/proofs"
"${CXX:-g++}" "$@" -fno-exceptions source/test/algorithm_proofs.cpp \
    "$WEB_CPP/tools/throw_exception.cpp" -o "$out/proofs-off"
"$out/proofs-off"
```
