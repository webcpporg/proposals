# Verifying the message_pack reference

Paths are relative to this directory. `WIRE_SOURCE` is the Wire reference
(`libraries/wire/openspec/changes/genesis/reference/source` of the proposals repository).

## Task 1. The grammar and the readers

1. Read D1 to D6 of the [design](../design.md) next to
   [the recognizer](source/include/webcpp/message_pack/detail/machine.hpp).
2. Run [normative](source/test/normative.cpp): every marker of the byte map, every boundary
   vector of the research checklist, non-minimal widths, `c1`, timestamps and malformed input
   with its error and offset, each through the cursor, a view and the push parser.
3. Run [streaming](source/test/streaming.cpp) (every split and truncation, one-byte and empty
   writes, suffix, reset, sticky errors, `fail`, handler failure), [cursor](source/test/cursor.cpp),
   [views](source/test/views.cpp), [differential](source/test/differential.cpp) (seeded random
   documents and mutations through four readers), [allocation](source/test/allocation.cpp)
   (native only) and the [fuzz smoke](source/test/fuzz_smoke.cpp).

## Task 2. The encoder and timestamps

1. Read D7 to D11. Run [encoder](source/test/encoder.cpp), [timestamp](source/test/timestamp.cpp)
   and the [encoder misuse fuzz smoke](source/test/fuzz_encoder_smoke.cpp).

## Task 3. The Wire mapping

1. Read D12 to D14 and the [mapping page](source/doc/mapping.adoc).
2. Run [mapping](source/test/mapping.cpp) (shared fixtures, closed records, numbers, text and
   bytes, floats, timestamps, keys, the deterministic profile, Boost.Container and
   Boost.MultiIndex, incremental typed parsing at every split, timestamps cut anywhere under the
   opaque policy, the projection's reservation bound, opaque record names and fragments from
   other producers), [serializer](source/test/serializer.cpp),
   [bridge](source/test/bridge.cpp), [property](source/test/property.cpp),
   [codecs](source/test/codecs.cpp) and the [mapping fuzz smoke](source/test/fuzz_mapping_smoke.cpp)
   (direct parsing, one-byte incremental parsing and projection agree on every mutation, under
   both timestamp policies). The negative compile tests under `source/test/negative` must fail
   for the reason their first comment states.

## Task 4. Qualify a revision

Use an isolated overlay of the WebCPP superproject with Config, Wire, Codecs, Secure and this
library, Boost 1.93.0, and a new output directory per run:

```sh
b2 exception-handling=on,off libs/message_pack/test libs/message_pack/example
b2 libs/message_pack/doc
```

Report each lane and exception mode separately, as passed over applicable registrations. Measure
performance only in release builds with [bench/run.sh](source/bench/README.md).

## Task 5. Review

The owner rules on the decisions and the open questions; O1 to O3 propose Wire changes and stay
open until the Wire owner decides. Repository creation, submodule registration and hosted CI
follow acceptance.
