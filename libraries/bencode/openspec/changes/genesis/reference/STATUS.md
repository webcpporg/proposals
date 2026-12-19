# Bencode reference status

> **Migration input.** The [unified Data Formats proposal](../../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::bencode` and the optional Codecs adapter.

19 December 2026. The [local design](../design.md) has a working
[reference](source/). The [previous editable implementation](baseline/) is
retained for historical comparisons. The new implementation is under review
on `proposal/bencode-genesis`. The borrowed-view reference was committed
as `e40d222`, followed by the optimized reader in `dc10f00`.
The organization has not accepted or published this proposal.

[Revision mapping](qualification/revisions.csv) links the original local
measurements to the corresponding commits on GitHub. Commit metadata and
the superproject's submodule references changed for publication. Each
library and proposal commit retained its original file tree. The archived
logs retain the identifiers used when the measurements were taken.

## Wire integration

Local revision on branch `wire/bencode`, 19 December 2026, on top of the
Wire extraction `8c375a8`. Nothing is pushed. The approved reference stays
whole: every public name, the handler contract of `basic_parser`, the
`bencode_cursor` protocol, every error code, the 21 scenarios and the
earlier 59 and 60 registrations, which still pass unchanged.

- [`cursor`](source/include/webcpp/bencode/cursor.hpp) pulls the events of
  `read_all` from a stable buffer, one root or a sequence, with `next`,
  `skip`, a sticky failure and truncation reported as an error. It steps the
  existing reader through a private resumable step, so the grammar exists
  once. It is unrelated to the output function `bencode_cursor`.
- [`adapters/wire.hpp`](source/include/webcpp/bencode/adapters/wire.hpp)
  presents the cursor as a `wire::event_cursor` and writes `wire::forward`
  events into the encoder, which gains `expects_key()`.
  `adapters::wire_binding` names the binding for `wire::typed_reader`.
  The adapter refuses a redundant length zero, which only the inspection
  policy lets through, with `non_canonical_encoding`, so no Wire path
  accepts or rewrites noncanonical input. It refuses use after a direct
  step of the native cursor with `invalid_state`.
- New tests compare the cursor with `read_all`, the structural parser and the
  index at every split and mutation, check forwarding that stops and resumes
  anywhere, compare Wire typed input with `parse_into` and count the two
  documented differences, and check name precedence, two translation units
  and the unchanged examples. The fuzz entry also runs the cursor in both
  framings and the adapter under both policies, and a second fuzz entry
  forwards generated event sequences into the encoder. The guide, the stream
  and record chapters, two examples and the benchmark document the
  additions. [Trace](trace.py) binds the new tests to B06, B13, B15 and B19
  to B21.

| Lane, debug B2, C++23, Boost 1.93.0 | Exceptions on | Exceptions off |
|---|---:|---:|
| Apple Clang 21.0.0, macOS 27.0 arm64 | 71/71 | 72/72 |
| GCC 14.2, Linux arm64 | 71/71 | 72/72 |
| Clang 18.1.3, Linux arm64 | 70/71 | 71/72 |
| Clang 18.1.3 with the Wire fix below | 71/71 | 72/72 |
| WASIp2, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| Emscripten 6.0.11, Node.js 26.13.0 | 70/70 | 71/71 |

Each native column adds 12 registrations to the earlier counts: six test
programs, one compile check, one negative compile check, two standalone
headers and two examples. The allocation test is native only. All lanes
used the Wire working tree of `e593baa` ([lanes](qualification/wire/lanes.csv)).
The only failure is the `wire_mapping` test on Clang 18, where the
compiler crashes on a member of the Wire core's typed reader, also with the
core's own tests. The [reduced crash](qualification/wire/README.md#clang-18-crash)
and the one-line fix are recorded. `verify.py`, which now maps the Wire
source, repeated the GCC result. AddressSanitizer, UndefinedBehavior
Sanitizer and the libc++ debug hardening mode passed the
[programs of this integration](qualification/wire/sanitizers.log) in both
exception modes. `trace.py` passes. B2 also built the manual with
Asciidoctor and the strict MrDocs reference on macOS.

The [release comparison](qualification/wire/README.md) uses Apple Clang at
`-O3` on a shared machine. The existing readers stay within noise. View
projection and output of many records are 8 to 26 percent slower than the
approved reference. Both slowdowns already exist at `8c375a8` and disappear
when only the earlier projection or output header is restored, so they come
from the Wire projection and output traversal, not from the cursor. A
[second comparison](qualification/wire/fix-comparison.md) keeps every row
within noise after the review fixes, with unchanged heap use. The Linux
benchmark script now takes the Wire source too; its `--check` mode passed
with GCC 14.2.

Not rerun for this revision: the browsers, the sanitizers over the whole
suite, the property run, the Linux benchmark, the view study and MSVC.
The changelog entry is left to the release process.

Owner decision of 19 December 2026. `adapters::event_writer` accepts Wire
text as a Bencode byte string, preserving every octet. A round trip through
Bencode cannot recover the text type. This applies to both keys and values
and is covered by `test/wire_events.cpp`.

## Lint qualification

Local revision on branch `wire/q2-bencode-lint`, 19 December 2026, on top
of `1bbded7`. Nothing is pushed. The earlier lint pass fixed the files
changed since `e150b5c`; this one fixes the files that had not changed
since the approved reference, so the whole library passes the lint of the
pinned superproject: clang-tidy of wasi-sdk 34 over the compilation
database of `tools/lint/compile_commands.py`, with and without exceptions,
clang-format, the pattern rules of `lint.sh` and `tools/lint/rules.py`, and
Pyright 1.1.414. The [lint qualification](qualification/lint/README.md)
records how each ran and what it found.

- At `1bbded7` clang-tidy reported 951 distinct findings in 41 files of the
  library. At `69ddbdd` it reports none there, and every other rule is
  clean: the changelog line about the browser comparison starts with a
  listed verb, three fluent chains of the tests are broken up, and the
  browser and source tour tools import their optional modules by name.
- Seven findings remain in headers of other libraries that Bencode's
  translation units include: three in Config, which the `#elifdef` patch on
  `wire/config-lint` covers, two in Secure, and two in the Wire core,
  `event.hpp:183` (the parentheses that keep the `windows.h` max macro
  out, which need a suppression) and `output.hpp:200` (a comparator that can
  be `auto const`). They are left to their owners.
- No public name, signature, error code, registration or scenario binding
  changed. A suppression remains, with its reason, in 41 places where the
  check is wrong for this code. The examples keep their transcripts;
  [`test/baseline.cpp`](source/test/baseline.cpp) now says which spelling
  of the seven approved programs changed.
- Three release comparisons on Apple Clang at `-O3`, nine and fifteen
  rounds with a second copy of the base as a noise control, keep every
  operation within noise, with identical heap counts. The release code of
  the benchmark differs from the base only in six instantiations of
  `integer_projection` and one select of `serializer::read`.

| Lane, debug B2, C++23, Boost 1.93.0, at `69ddbdd` | Exceptions on | Exceptions off |
|---|---:|---:|
| Apple Clang 21.0.0, macOS 27.0 arm64 | 71/71 | 72/72 |
| GCC 14.2, Linux arm64 | 71/71 | 72/72 |
| Clang 18.1.3, Linux arm64 | 71/71 | 72/72 |
| WASIp2, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| Emscripten 6.0.11, Node.js 26.13.0 | 70/70 | 71/71 |

All lanes used the Wire headers of `1bbded7`
([lanes](qualification/lint/lanes.csv)); Clang 18 passes now that the Wire
core carries its crash fix. B2 built the manual on a git checkout of
`69ddbdd`: the documentation check, the strict MrDocs reference, the
Asciidoctor conversion and the rendered check passed. `trace.py`,
`matrix_test.py`, the strict validation of OpenSpec 1.10.0 and
`tools/proposals.py check` pass.

Not rerun for this revision: MSVC, the browsers, the sanitizers, the
property run and the Linux benchmark. `test/config.cpp` now uses C++23's
`#elifdef`, as the Config patch does, which MSVC has yet to confirm.

## MSVC fixes

Local revision on branch `wire/m-bencode`, 19 December 2026, on top of
`9fd6ce9`. The first MSVC lane of the Wire mission
built `15916e6`, before the lint qualification, with Boost 1.93.0 for x64
in debug (`/W4 /WX /std:c++23preview /MDd`, so `_ITERATOR_DEBUG_LEVEL` 2,
no `/utf-8`) in both exception modes. Bencode passed 30 of 62 tests and
no example with 14.3, and 45 of 62 tests and four of nine examples with
14.5. The [MSVC record](qualification/msvc/README.md) lists each finding,
its fix, the search for other instances and the evidence.

- Warnings made errors by `/WX`: C4127 on 14.3, where
  `detail/reader.hpp` tested the template constants `Index` and
  `Structural` in plain ifs (now `if constexpr` branches and
  `inside_one_string()`); C4018 on both, where
  `detail/integer_projection.hpp` compared an unsigned value with the
  signed maximum of `std::int64_t` (now `std::uint64_t{INT64_MAX}`); C4459
  on both, where the Wire core's local `seen` hid the global `seen` of
  `test/wire_mapping.cpp` (now `tally`). The search found one more:
  `finish_bytes()` ran its strict path after a returning `if constexpr`
  branch, which MSVC reports as unreachable code (C4702) once the
  structural reader compiles; the strict path is now an else branch.
- A library defect: an encoder over an `encoder_workspace`, which promises
  never to request key storage, built a `std::pmr::vector` over the null
  memory resource, and the checked iterators of MSVC's debug library make
  that constructor allocate a proxy. The refusal terminated construction inside
  a `noexcept` vector constructor. Both `test/output.cpp` and the `dht` example ended with
  status 3 on 14.5 in both modes. The encoder now builds its key vector on
  the first key that needs owned storage, so a workspace encoder builds
  none and a growable encoder, the serializer's included, requests nothing
  before its first nonempty key.
- At `fadc7c4` a refusing resource still terminated `parse_view`,
  `inspect_view` and the first nonempty key of a growable encoder. The
  exception never reached the surrounding handler. On Windows 11 with
  MSVC 14.3, x64 debug and Boost 1.93, `pmr`, `views` and `output` exited
  with status 3 with exceptions on. All three passed with exceptions off.
  The second fix probes the resource before constructing a vector or moving
  its storage into the document and result. With exceptions enabled a
  refused probe reports `allocation_failure`. A resource that accepts it
  but refuses the actual proxy can still terminate the process.
- Exact allocation counts in `test/views.cpp` and `test/pmr.cpp` counted
  those proxies. [`test/bookkeeping.hpp`](source/test/bookkeeping.hpp)
  measures the block once, as the tests of Codecs, Document and Trystero
  do, and the meters leave it out; the counts asserted elsewhere are
  unchanged. New tests in `test/output.cpp`, `test/pmr.cpp` and
  `test/allocation.cpp` pin that fixed storage requests nothing of any
  resource or of the global operator new and throws nothing, and that a
  growable encoder requests nothing before its first nonempty key.
- No instance of the other patterns of the lane: no shift on a one-byte
  template type, no `[[gnu::...]]` attribute, no `getenv`, aligned
  allocation already through `_aligned_malloc` on Windows, every source
  ASCII.

No public name, signature, error code or registration changed; the
stream chapter and the guide now describe the encoder's key storage and
the extra block an MSVC debug build requests for a growable index.

| Lane, debug B2, C++23, Boost 1.93.0, at `e20f986` | Exceptions on | Exceptions off |
|---|---:|---:|
| Apple Clang 21.0.0, macOS 27.0 arm64 | 71/71 | 72/72 |
| GCC 14.2, Linux arm64 | 71/71 | 72/72 |
| GCC 14.2 with `_GLIBCXX_DEBUG`, Linux arm64 | 71/71 | 72/72 |
| Clang 18.1.3, Linux arm64 | 71/71 | 72/72 |
| WASIp2, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 70/70 | 71/71 |
| Emscripten 6.0.11, Node.js 26.13.0 | 70/70 | 71/71 |

All lanes used Config and Secure from their lint branches and the Wire
headers of `9fd6ce9` ([lanes](qualification/msvc/lanes.csv)). libstdc++'s
debug mode checks iterator invalidation as MSVC's checked iterators do.
AddressSanitizer, UndefinedBehaviorSanitizer and libc++'s debug hardening
passed 23 of the 24 runtime programs in both modes, all but the
allocation probe. The lint of the lint qualification reports no finding
in the library, and B2 built the manual with the strict MrDocs reference.
`trace.py`, `matrix_test.py`, the strict validation of OpenSpec 1.10.0
and `tools/proposals.py check` pass.

Three release comparisons on Apple Clang at `-O3`, 31 rounds each with a
second copy of the base as a noise control, found that the first fix let
the compiler inline `payload()` into `consume()`, which then stopped
inlining into its callers: `parser_for_64` on the binary input took 12
percent longer. `consume()` now reaches it through an out-of-line
`string_fragment()`, and every reader function compiles to the
reference's instructions. At `e20f986` no row is slower beyond noise,
the fixed index is 13 to 16 percent faster on the small and binary
inputs, and heap calls and peak bytes are identical.

### Second MSVC fix at `e917382`

With x64 debug and Boost 1.93.0 on Windows 11, `output`, `pmr` and
`views` passed on both MSVC 14.3 and 14.5, three of three per exception
mode on each. The full Windows matrix remains pending.

| Fresh B2 build | Exceptions on | Exceptions off |
| --- | ---: | ---: |
| Apple Clang 21 | 71/71 | 72/72 |
| Linux GCC 14 | 71/71 | 72/72 |
| Linux Clang 18 | 71/71 | 72/72 |
| WASIp2, WASIp3 and Emscripten, each | 70/70 | 71/71 |

The scenario trace, four matrix tests, strict OpenSpec, proposal checks,
formatting, lint rules and 41 clang-tidy units passed. The guide and
strict reference passed all four documentation checks. The Apple Clang
release executables for timing and heap accounting matched the respective
`fadc7c4` executables byte for byte with `-O3 -DNDEBUG`. Both pairs passed
fixture checks. Idle-host timings are pending.

## Progress by task

| Task | Work in this reference | Remaining review |
|---|---|---|
| 1.1 | D1 through D9 use application ownership and a format-specific [value view](source/include/webcpp/bencode/views/value.hpp). | Maintainers review the complete-operation names. |
| 1.2 | [Bindings](trace.py) check the wording and registrations of all 21 [acceptance scenarios](source/test/bencode.feature). Four reporting tests cover B18. | Recheck after any specification change. |
| 2.1 | Checked exact signed values, fragmented tokens, prefix consumption, handlers and terminal errors. | Repeat on other supported native hosts. |
| 2.2 | Checked strict and inspection policies, fixed and PMR indexes, nested key order, ownership and exact encoded field selection. | Keep the boundary cases for every new storage policy. |
| 2.3 | Checked both input paths, collisions in application indexes, push and pull output, and Codecs. | The built-in mapping includes [nested records, field names and maps](source/doc/records.adoc#bencode-mapping). |
| 3.1 | The [B2 suite](source/test/Jamfile) and [seven examples](source/example/Jamfile) run in an isolated superproject. | A standalone library repository, submodule registration and hosted CI need project approval. |
| 3.2 | The two qualification sections distinguish the current mapping tests from the earlier reader measurements. The [browser measurements](qualification/web/README.md) include WebTorrent. | Check MSVC and Apple Clang and qualify release candidates independently. |
| 3.3 | Compiled example transcripts, Asciidoctor, MrDocs and the source tour are checked locally. | Publish documentation and the public test matrix after acceptance. |

Tasks 1 and 2 document local review and verification. Task 3 requires
maintainer acceptance and integration. The [historical status](baseline/STATUS.md)
records earlier commits under the owning design. Its counts and timings do not
qualify the current reference.

## Verification scope

The B2 suite defines 24 native runtime programs, six compile checks, six
negative compile checks, 27 standalone header checks and nine example
transcripts. The revision before the Wire integration had 18, five, five, 25
and seven.
The no-exceptions configuration probe is forced off. The replacement allocation
probe is native only. Report each configuration separately, without adding
repeated builds to the number of scenarios. The fuzz smoke driver uses eight
seed inputs and deterministically checks prefixes and single-byte mutations.
The forwarding fuzz smoke runs 2,000 programs from seed `0xb0de5eed` and the
prefixes and single-byte mutations of four document programs.

## Automatic application mapping

The first release includes [automatic conversion](source/example/mapping.cpp).
The [mapping test](source/test/mapping.cpp) checks one schema through events,
projection, one-byte pull output and WebCPP Codecs. The input includes binary
map keys and a field renamed to change its canonical position. Other cases
cover empty names, integer limits, unsupported schemas, collisions, all cuts
of a nested document and application functions with names also used inside
the adapter. The [verification plan](plan.md) explains how to repeat the checks.

The [mapping checks](qualification/mapping/summary.csv) used C++23,
Boost 1.93.0 and WebCPP revision `16a373ab9ceb012fd4167529ba007802ad18da2e`
on Linux x86-64. The [source manifest](qualification/mapping/sources.sha256)
identifies the reference under test. Each column counts executions of
applicable registrations. The [full Clang results](qualification/mapping/clang-linux.csv)
cover the Linux build of `4afc773`. Both WASI runs cover only the new test
and example. The [offline Apple Clang kit](qualification/apple/README.md)
uses the same reference revision. Apple Clang and MSVC remain unverified.

| Tool or runner | Scope | Exceptions on | Exceptions off |
|---|---|---:|---:|
| GCC 14.2.0 | full suite | 59/59 | 60/60 |
| Emscripten 6.0.11 / Node.js 26.7.0 | full suite | 58/58 | 59/59 |
| Clang 19.1.7 | full suite | 59/59 | 60/60 |
| WASIp2 / Clang 23.1.0 / Wasmtime 50.0.1 | mapping test and example | 2/2 | 2/2 |
| WASIp3 / Clang 23.1.0 / Wasmtime 50.0.1 | mapping test and example | 2/2 | 2/2 |
| Google Chrome for Testing 159.0.8154.112 | portable programs and examples | 24/24 | 24/24 |
| Mozilla Firefox 153.0 | portable programs and examples | 24/24 | 24/24 |

The [browser log](qualification/mapping/browser.json) covers 17 test
programs and seven examples per mode per browser. The [scenario bindings](qualification/mapping/trace.log)
and [sanitizer run](qualification/mapping/sanitizers.log) are separate
checks. The [WebTorrent comparison](qualification/mapping/README.md) used
1,024 deterministic nested documents from the JavaScript bencode 4.0.1
encoder. Direct input and projection agreed. Canonical output reproduced all
477,850 bytes. This comparison measured correctness only.

## Earlier optimized reader on Linux x86-64

The qualification used the optimized headers from proposals revision
`5bcd7a625e14443dd0831228ed77d7f34c4a2ebd`, WebCPP revision
`16a373ab9ceb012fd4167529ba007802ad18da2e`, Boost 1.93.0 and C++23.
Each B2 build started in a separate tree. The [benchmark chapter](source/doc/benchmarks.adoc)
separates borrowed indexing, the native operation suite and browser workloads.

The [comparison driver](qualification/views/experiments/README.md) reproduces
the seven reader profiles. The [sample archive](qualification/views/README.md)
retains timing, allocation and Callgrind evidence. The [WebCPP checks](qualification/views/verify.txt)
compared 92,165 combinations of input and limits. The [interoperability checks](qualification/views/cross.txt)
compared 51,187 inputs. Both strict controls agreed with WebCPP.
The original soft check accepted 62 additional invalid integer spellings.
These suites share inputs.

## Earlier qualification matrix

Each cell counts applicable B2 registrations with the indicated compiler and
exception setting. The 569 results across the five rows include repeated runs
of the same tests, examples and compile checks. That revision had 18 logical scenarios. The measurements below predate
the nested mapping extension and apply to the earlier builds only.

| Toolchain and runner | Exceptions on | Exceptions off |
|---|---:|---:|
| GCC 14.2.0 | 57/57 | 58/58 |
| Clang 19.1.7 | 57/57 | 58/58 |
| Emscripten 6.0.11 with Node.js 26.7.0 | 56/56 | 57/57 |
| WASIp2 with Wasmtime 50.0.1 | 56/56 | 57/57 |
| WASIp3 with Wasmtime 50.0.1 | 56/56 | 57/57 |

The [GCC matrix](qualification/gcc.csv) and [Clang matrix](qualification/clang.csv)
use different native runs and the same three WebAssembly reports. The WASI
builds used Clang 23.1.0 from wasi-sdk. The [browser record](qualification/browser.json)
covers all 16 portable test executables and six examples in both exception
settings on Google Chrome for Testing 159.0.8154.112 and Firefox 153.0.
All 88 executions passed. The browser links reused the B2 objects, with
web-specific flags and the binary torrent fixture on standard input.
The [Wasm sizes](qualification/wasm.csv) cover the integration executable,
including test code and runtime support. B2 used debug settings and the
web links used `-O0 -g0`. The separate optimized [browser benchmark](qualification/web/README.md)
uses Emscripten at `-O3` with exceptions disabled. It compares the public
WebTorrent codec with WebCPP on 13 operations per browser. The
[offline page](qualification/dashboard/README.md) combines the browser and
native summaries without mixing their metrics.

The [sanitizer log](qualification/sanitizers.log) covers seven GCC programs
with ASan, UBSan and leak detection. An additional [seeded check](qualification/property.cpp)
validated [250,000 canonical records](qualification/property.log) with binary
payloads and signed 64-bit deltas using the same sanitizers.
The [view replay](qualification/workloads/README.md) checks all ten native
view inputs with automatic growth and a capacity estimate on WebAssembly.
The [trace](qualification/trace.log) covers scenario
bindings and the reporting tests. The separate native benchmark was refreshed at
`dc10f00`. See the [benchmark tables](qualification/native/tables.md),
[environment and source digests](qualification/native/environment.txt) and
[method](source/bench/README.md) for synthetic native inputs. The libtorrent
comparison applies to borrowed indexing on valid inputs only. Typed construction
and output have their own measurements. Payload-skipping throughput does not
measure memory bandwidth. The old editable reference has different semantics.

MSVC, Apple Clang and remote CI remain unverified for this revision.

## How to resume

Start with [the verification plan](plan.md) and an extracted Boost 1.93.0.
Use the corresponding WebCPP C++23 superproject, including Config, Codecs
and Secure. Regenerate results for changed code. The public boundaries of the
reference are the installed headers under [include](source/include/webcpp/).
Keep the optional adapter separate from the umbrella header.
