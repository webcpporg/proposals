# Bit tables and immutable byte dictionaries

## What fits the contract

A caller here can supply one typed span for each array. The builder can use
scratch space, then discard the keys and the scratch. A later lookup must
work with read-only tables, stable borrowed records and no allocation, even
when there is no native file API or exception runtime. The constant evaluator
must be able to build the same tables without storing addresses into itself.

| Source checked | Representation, costs and decision |
| --- | --- |
| Guy Jacobson, [Space-efficient static trees and graphs](https://doi.org/10.1109/SFCS.1989.63533), FOCS 1989 | Breadth-first unary degrees give a topology in 2V-1 bits under our convention. Count and select supply navigation. Label, record, terminal, tail and directory bytes must also be reported. Only the topology has that bit bound. |
| Jun-ichi Aoe, [An efficient digital search algorithm by using a double-array structure](https://doi.org/10.1109/32.31365), IEEE TSE 1989 | Base plus symbol addresses a transition and check identifies the parent. Fast direct addressing can leave holes and requires a placement strategy. Use as an alternative to the ranked bit representation. |
| [MARISA 0.3.1](https://github.com/s-yata/marisa-trie/tree/38180f6d3653cd2c88dd7047711e75f48f84527c), BSD-2-Clause OR LGPL-2.1-or-later | The C++ builder in `lib/marisa/grimoire/trie/louds-trie.cc` owns work buffers. Link flags, binary tails, recursive subtries and a configurable cache reduce different costs. `vector/bit-vector.cc` builds rank and select indexes. `tools/marisa-benchmark.cc` separates construction and four searches. A mapped reader does not make construction allocation-free. Test letter order and suffix storage separately. No binary compatibility or shared ID order. |
| [SDSL-lite](https://github.com/simongog/sdsl-lite/tree/c32874cb2d8524119f25f3b501526fe692df29f4), GPL-3.0-or-later | `rank_support_v`, `select_support_scan` and `select_support_mcl` compare directories, scans and sampling. One-based select in SDSL requires translation. The owning vectors, support-object lifetime and build dependencies do not fit an independent header with typed caller buffers. |
| [Darts-clone](https://github.com/s-yata/darts-clone/tree/87b71afd6cf784953e3c08f24c64203397f3b724), BSD-2-Clause | `include/darts.h` uses 32-bit units and XOR transitions with a DAWG construction option. Static C++ client, owned builder, restricted key/value encoding. A zero byte is legal in our keys. We keep arbitrary borrowed values. |
| [Cedar fork](https://github.com/DevO2012/cedar/tree/38fa7f615f14bf867834c796945841d54cb45e0f), BSD-2-Clause | `cedar.h` and `cedarpp.h` maintain mutable double arrays. Blocks, free lists and relocation are useful for updates. They would impose construction and mutation metadata on an immutable dictionary. |
| [libdatrie](https://github.com/tlwg/libdatrie/tree/665edc5ec1639a81df004d4f92f07a73d5b96aba), LGPL-2.1-or-later | The C runtime in `datrie/{darray,alpha-map,tail,trie}.c` uses alphabet translation and a separate suffix pool. It allocates and has its own serialization. The byte dictionary needs neither character conversion nor C linkage. |
| [Boost 1.93.0](https://www.boost.org/doc/libs/1_93_0/), BSL-1.0 | DynamicBitset provides first and next set bits in owning storage. Parser's `detail/text/trie.hpp` uses owned nodes and is an implementation detail. Graph's compressed sparse row models adjacency with explicit offsets. None covers borrowed LOUDS rank and select with constexpr construction. Reuse the existing Boost.System errors and Boost.Core tests. |
| [WebCPP.Codecs](https://github.com/webcpporg/codecs/tree/033156ba851dbf47fcc2571fbebcbde533c27edc), BSL-1.0 | The eight byte and text encodings address transport. Native typed spans have no wire format to convert. Keeping encoding in the consumer avoids a dependency. |

## Experiments and limits of comparison

The following native checks used unmodified upstream sources in separate
scratch directories. They exercise the references. They do not count toward
the candidate's own acceptance scenarios.

* GCC C++17 with `-O2` ran MARISA's `tests/vector-test.cc`, `trie-test.cc`
  and `marisa-test.cc`. All three passed, including the four combinations of
  text or binary tails and label or weight order.
* GCC C++17 with `-O2` ran Darts-clone's `test/test-darts.cc` successfully.
  Its randomized fixture has 65,536 valid keys and 131,072 missing keys.
  Generated keys use an uppercase alphabet. Neither these keys nor the
  implementation-specific persistence tests define our binary key semantics.
* GCC GNU C17 with `-O2` ran all ten libdatrie tests declared by
  `tests/Makefile.am`. All passed. Its mapped alphabet and serialized format
  are outside the validation contract for a native span.
* Cedar's `test/simple.cpp` did not compile under GCC C++17. Its dependent
  template call lacks the disambiguator. An independent `cedar::da<int>`
  smoke test inserted and retrieved two nested prefixes successfully.
* SDSL's `test/{bit_vector,rank_support,select_support}_test.cpp` informed the
  choice of word-boundary checks. Those tests use a different support API
  and indexing convention. The candidate compares against individual bits
  instead. Boost and Codecs were reviewed for reuse only.

The first experiments compare a literal byte path against the same tree with
its terminal suffixes in a flat byte table. The extra offsets can dominate
short keys. A recursive auxiliary dictionary would add links, another build
pass and multiple directory sets. A cache or inverse-ID index would consume
additional permanent storage. Keep those choices out of the first contract
until workload-specific measurements justify them. Stable unsigned label
order makes enumeration reproducible. Sorting by weights would need either
an auxiliary order or a weaker enumeration contract.
