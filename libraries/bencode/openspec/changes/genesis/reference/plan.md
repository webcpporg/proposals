# Implementation plan

Each step starts with an observable requirement. The source paths below
point to concrete code in [the tree](source). Use [the reproduction
instructions](source/README.md) from a clean working directory.
A checked task requires committed work under the project's process.

## Task 1. Establish the contract

1. Read [the wire profile](spec.md) and B01-B18. Review empty keys, signed
   decimals, strict uniqueness, framed prefixes, legacy lengths and resource
   ceilings against the [BEP study](research/beps.md). Decide every policy before
   applying micro-optimizations. Expected outcome is an unambiguous byte oracle.
2. Review D9, [the optional header](source/include/webcpp/bencode/codecs.hpp)
   and [the parity test](source/test/unit/conversion_codecs.cpp). Require
   identical bytes on successful common cases and separate adapter errors.
3. Check `python3 trace.py`. It compares the specification with the Given,
   When and Then steps in [bencode.feature](source/test/acceptance/bencode.feature)
   and checks the b2 bindings for B01-B17 by name. The C++ tests exercise
   the semantics of those steps. For B18 the script runs
   [the reporting tests](matrix_test.py). A native-only result must leave
   all WebAssembly configurations unverified. A successful trace cannot
   replace execution of the C++ suite.

## Task 2. Prove the foundations

1. Start from [foundation.cpp](source/test/unit/foundation.cpp) and
   [negative](source/test/negative). Compile before supplying each header.
   Observe the initial failure, then distinguish a missing dependency from
   an intentional constraint error. Require each header to compile alone.
2. Use [events.cpp](source/test/unit/events.cpp) to drive `basic_parser`,
   `read_all` and `validate_canonical`. Include a pause at every event,
   split signs and lengths and reuse the buffer. Require no duplicate effect.
3. Exercise one-over and exactly-at limits. A short payload becomes terminal
   only at finish. A missing frame reports capacity. No source bytes enter
   diagnostics. Refer to [the transition table](source/doc/events.adoc).

## Task 3. Build the two consumers

1. Run `unit_dom`, `unit_dom_allocator` and native `unit_allocation`.
   Require structural equality after copying, sorted keyed edits and
   unchanged invariants on allocation failure. Read [the DOM guide](source/doc/dom.adoc).
2. Run [the contract](source/test/acceptance/contract.cpp) and `unit_parse`.
   Root release must succeed exactly once after finish. Compare whole, single
   pass, split and prefix reads. Vary key scratch and byte allocator.
3. Use `unit_views` and `compile_views` to require precise half-open ranges,
   parent warning propagation and forward iteration. Negative compiles
   reject temporary owning buffers and temporary document access.

## Task 4. Emit and convert

1. Exercise [fixed and resumed output](source/test/unit/write.cpp),
   [direct emission](source/test/unit/write_events.cpp) and indexed output.
   Check exact-fit, unchanged short buffers, accepted prefixes and one-byte drains.
2. Read [the adapter matrix](source/doc/conversion.adoc). Compile the
   one-way specializations in `compile_conversion`. Run conversion checks for
   numeric range, binary shape, order and temporary lifetimes.
3. Run the Codecs parity program, then a consumer with only Config, STL and
   Boost includes. Check [include boundaries](source/meta/include-boundaries.json).
   The optional target must keep pulling its own dependencies.

## Task 5. Qualify release candidates

1. Use `verify.py`, the examples and [the external comparison](source/test/external/README.md).
   Verify captured expected output. Compare the strict shared subset and keep
   errors, precision differences and duplicate policies visible separately.
2. Run [properties](source/test/property.cpp) and [fuzz entry](source/test/fuzz.cpp)
   with correctness checks and memory instrumentation. Repeat the
   [seeded grammar campaign](measurements/qualification/README.md).
   Vary allocation failure points. Keep longer campaigns in the integration
   plan and archive any minimal reproducer.
3. Repeat [benchmarks](source/bench/README.md) with pinned versions on
   idle hosts and compare equivalent validation profiles. Include compiler,
   target, flags, distributions, heap counters, sizes and startup costs.
4. Use a clean superproject with the supported SDKs, both exception modes
   and the full b2 lanes. Pass each XML file through `tools/report/report.py`.
   Check [the matrix](matrix.py) against the XML. A partial run must be
   labelled with its targets and exclusions. Browser execution is separate.

## Task 6. Integrate after acceptance

1. Resolve the open decisions and formal review. Assign maintainers in
   `source/meta/libraries.json` only after confirmation. Import the reviewed
   tree with the repository owner's authorized identity.
2. Add the library submodule, support declarations, documentation pages,
   generated API, CI, change history and release metadata. Run the project's
   lint, documentation and target checks on the actual linked checkout.
3. Confirm the library commit and the superproject commit pinning it, plus
   both main-branch CI verdicts. Follow the organization rules for accepted,
   implementing and implemented states. Release and archival stay with the owner.
