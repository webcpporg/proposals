## Context

The owner selected the plural name `data_formats` and the entry `ubjson` for Universal Binary
JSON. The first prototype generated namespace aliases over standalone format repositories.
The final decision places all six component implementations in one repository. Wire stays
independent. The existing CBOR library has published clients, so its migration requires an
incompatible release.

## Goals and non-goals

Give each symbol a single owner. Let a consumer select one grammar and pay only for the
headers and targets it needs. Share the repository, release, documentation and conformance
tests. Preserve format-specific representations, error policies and storage choices.

This change defines packaging and dependency direction. It does not select a universal DOM,
change the superproject pin, publish a release or decide what happens to unused repositories.

## Decisions

### D1. One package and six independently selectable components

The package owns `include/webcpp/data_formats.hpp` and the tree below
`include/webcpp/data_formats/`. Its B2 project is `/webcpp/data_formats`. Each row names the
component after the final `::` in its C++ namespace and after `//` in its native B2 target.

| Format | Component | Optional Codecs target |
| --- | --- | --- |
| Bencode | `bencode` | `bencode_codecs` |
| CBOR | `cbor` | `cbor_codecs` |
| MessagePack | `message_pack` | `message_pack_codecs` |
| BSON | `bson` | `bson_codecs` |
| Universal Binary JSON | `ubjson` | `ubjson_codecs` |
| CSV | `csv` | `csv_codecs` |

For example, a CSV reader includes `<webcpp/data_formats/csv.hpp>` and selects
`/webcpp/data_formats//csv`. Its declarations belong to `webcpp::data_formats::csv`.
The root header supplies configuration only. Independent format headers prevent an
incidental dependency on another component. A shared include directory makes all six
headers discoverable to a compiler. Tests therefore check actual inclusion and target
dependencies, since checking for the existence of a sibling header cannot prove isolation.

We rejected the generated alias layer because it preserved two spellings for each type
and kept the specializations and release boundaries in other repositories. We rejected
a mandatory umbrella import because it would parse every grammar in each translation unit.

### D2. Share infrastructure at the level that owns it

Each component owns its grammar, options, diagnostics and native storage. Common code
used only by this family belongs in `webcpp::data_formats::detail`. Wire owns the general
record schema, traversal, typed input, event contracts and byte sinks. The Wire production
headers and build target have no dependency on a concrete format or on Codecs. Its
conformance programs may depend on the family as consumers.

Native CBOR has no Wire, Codecs, Document or Boost.JSON dependency. A CBOR consumer selects
`cbor_wire` for generic traversal. A complete Wire-backed conversion adds `cbor_codecs`
and includes `<webcpp/data_formats/cbor/adapters/wire/codecs.hpp>`. The other five native
targets use Wire and expose their own `<webcpp/data_formats/<component>/codecs.hpp>` through
the optional adapter target.

Putting the grammars in Wire would make it depend on its own consumers. A required
intermediate document would impede streaming and lose native distinctions such as CBOR
byte strings and text strings.

### D3. Codecs owns complete conversions

The owner's option D extends [Codecs decision 31](../../../../libraries/codecs/openspec/changes/one-verb/design.md).
An application calls `codecs::encode(format, value)`, `codecs::decode<T>(format, input)`
or `codecs::decode_into(format, input, destination)` in the `webcpp` namespace. Components
provide the corresponding `value_codec` customization. Native operations such as
`parse_view`, `project`, `basic_parser`, `parser_for`, `cursor`, `encoder` and `serializer`
retain their specialized contracts where offered.

An owning decode publishes a complete value only on success. A direct decode writes into
an existing mutable destination, preserving its allocator and reusing capacity where
possible. The caller keeps the input stable and disjoint from writable storage. Configuration
and input bound checks run before dispatch and leave the destination unchanged on refusal.
After dispatch, a failed read can leave partial updates, including a complete first root
if the reader later detects trailing input. The destination remains valid for destruction
or another read. The adapter's error reaches the caller unchanged.

We rejected local `serialize`, `parse_into` and forwarding aliases because they duplicate the
public conversion surface. Assigning a newly decoded object to the destination would require
a movable value and could replace retained storage.

### D4. Migrate CBOR as one incompatible change

Existing clients keep the published contract until the next incompatible release. Then the
library, downstream users, customization declarations and build files move together.

| Published spelling | New spelling |
| --- | --- |
| `webcpp::cbor` | `webcpp::data_formats::cbor` |
| `<webcpp/cbor.hpp>` | `<webcpp/data_formats/cbor.hpp>` |
| `<webcpp/cbor/...>` | `<webcpp/data_formats/cbor/...>` |
| `/webcpp/cbor//cbor` | `/webcpp/data_formats//cbor` |
| `/webcpp/cbor//codecs` | `/webcpp/data_formats//cbor_codecs` |
| `/webcpp/cbor//boost_json` | `/webcpp/data_formats//cbor_boost_json` |
| `/webcpp/cbor//document` | `/webcpp/data_formats//cbor_document` |
| `WEBCPP_CBOR_NO_EXCEPTIONS` | `WEBCPP_DATA_FORMATS_CBOR_NO_EXCEPTIONS` |

The optional Wire mapping under development moves from `/webcpp/cbor//wire` to
`/webcpp/data_formats//cbor_wire`. Rebuild all translation units. Qualified names,
argument-dependent lookup, template specializations and mangled names change even for
header-only code. This release provides no ABI bridge. A temporary namespace alias would
hide incomplete migrations and could never be reopened for declarations.

## Risks and verification

- A new adapter can pull an optional dependency into a native target. Check the transitive
  B2 and include graphs, then build the independent conformance programs.
- An old spelling can survive in a public header. Compile the namespace probe in both
  exception modes and run the negative mutation tests.
- Shared releases couple qualification schedules. Publish only after every component has
  qualified on the same tree. Historical measurements and results from standalone trees
  remain historical evidence.

## Migration plan

1. Integrate the independent Wire target and the Codecs extension.
2. Stage the family once, with one metadata record, CI workflow, guide and reference.
3. Port applications, customization declarations, tests, benchmarks and documentation.
   Use the conversion names in D3 and the CBOR migration table in D4.
4. Check the staged family, downstream builds and all qualification lanes. Record the
   compatibility break in the superproject guidelines and release notes.
5. Switch the superproject pin and publish only through the approved incompatible release
   process. Until then the previous CBOR release remains the rollback point.

## Open questions

- O1. The owner resolved the package name, the six component names, Wire independence,
  the Codecs conversion surface and the CBOR migration policy.
- O2. The release date and disposition of older repositories remain with the owner.
