# Wire integration measurements

Local evidence for the Bencode Wire integration on `wire/bencode`. Paths in
the environment files start at `$WIRE`, the local mission workspace.

## Release comparison

`ab-*` compares three trees with [compare.sh](../../source/bench/compare.sh):

| Label | Tree |
|---|---|
| baseline | the approved reference at proposals `e150b5c`, unmodified |
| wire | `8c375a8`, the typed adapters built on Wire, before the cursor |
| unit | `fe6d979`, this integration; later commits change only comments, tests, documents and scripts |

`localize-*` repeats the comparison over seven rounds with two controls:
`old_project` is the unit tree with only `adapters/project.hpp` replaced by
the baseline file, and `old_emit` is the unit tree with only
`adapters/emit.hpp` replaced. All builds use Apple Clang 21.0.0,
`-std=c++23 -O3 -DNDEBUG`, section garbage collection, Boost 1.93.0, the
same inputs and the same Wire headers. The host is an Apple M5 Max with
macOS 27.0. Other jobs shared the machine: the one-minute load average was
6.5 for the first comparison and 7.0 for the second (`*-runs.csv`). The
environment files list the SHA-256 of every header of every tree.

Findings, with ratios per round against the baseline:

- The read paths stay within noise in the unit tree: `view`, `view_fixed`,
  `find_view`, `events`, `events_64`, `parse_into`, `parser_for_64` and
  `codecs_decode`. The largest overall ratio is 1.053, for `parse_into` of
  1,024 records in the second comparison, whose rounds range from 0.981 to
  1.093. No read row is outside noise in either comparison, so the private
  pull step shows no cost for the existing readers.
- `project_only` is slower in both `wire` and `unit`: 1.14 to 1.19 for one
  small record and 1.19 to 1.26 for 1,024 records, with `view_and_project`
  following on the records input. `old_project` restores the baseline time
  (ratios 1.009 and 0.973), so the cost is in the Wire projection path of
  `adapters/project.hpp`, introduced before this integration.
- Output of 1,024 records is slower in both `wire` and `unit`:
  `codecs_encode` 1.14 to 1.18, `serialize` and `serializer_64` about 1.08 to
  1.13. The peak requested heap of the `serialize`, `serializer_64` and
  `codecs_encode` rows grows by 16 bytes, 2 bytes for `serialize` of one
  small record, with the same number of allocations. `old_emit` restores
  both time and heap (ratios 1.000 and 1.003), so the cost is in
  `wire::output_traversal` as used by `adapters/emit.hpp`, also introduced
  before this integration.
- New rows of the unit tree: `cursor` takes 1.12 times `events` for one small
  record and 1.39 times for 1,024 records, while also checking key order.
  `cursor_typed` takes 1.24 times `parse_into` for one small record, 1.42
  times for 1,024 records and the same time for the 256 KiB payload.

No code was tuned in response to these measurements.

## Clang 18 crash

[clang18-crash.cpp](clang18-crash.cpp) reduces a compiler crash of Ubuntu
clang 18.1.3 on arm64 at `-O0`. The member `decimal` of
`webcpp::wire::detail::input_state` has the same shape. Any
`wire::typed_reader` whose schema holds a map or a sequence of strings
reaches it, including the Wire core's own `test/events.cpp`. In this
reference only the `wire_mapping` test is affected. Removing
`[[no_unique_address]]` from that member lets the Linux Clang 18 lane pass
every Bencode registration and the Wire tests.
