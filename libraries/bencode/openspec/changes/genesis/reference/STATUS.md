# Bencode reference status

18 December 2026. The [local design](../design.md) has a working
[reference](source/). The [previous editable implementation](baseline/) is
retained for historical comparisons. The new implementation is under review
on `proposal/bencode-genesis`. The borrowed-view reference was committed
locally as `474d172`, followed by the optimized reader in `f13b669`.
The organization has not accepted or published this proposal.

## Progress by task

| Task | Work in this reference | Remaining review |
|---|---|---|
| 1.1 | D1 through D9 use application ownership and a format-specific [value view](source/include/webcpp/bencode/views/value.hpp). | Maintainers review the complete-operation names and scope of the first adapter. |
| 1.2 | [Bindings](trace.py) check the wording and registrations of all 18 [acceptance scenarios](source/test/bencode.feature). Four reporting tests cover B18. | Recheck after any specification change. |
| 2.1 | Checked exact signed values, fragmented tokens, prefix consumption, handlers and terminal errors. | Repeat on other supported native hosts. |
| 2.2 | Checked strict and inspection policies, fixed and PMR indexes, nested key order, ownership and exact encoded field selection. | Keep the boundary cases for every new storage policy. |
| 2.3 | Checked both input paths, collisions in application indexes, push and pull output, and Codecs. | The built-in mapping covers flat described records and their sequences. |
| 3.1 | The [B2 suite](source/test/Jamfile) and [six examples](source/example/Jamfile) run in an isolated superproject. | A standalone library repository, submodule registration and hosted CI need project approval. |
| 3.2 | Local test results and native benchmark data are scoped to the identified runtimes and operations below. | Run the remaining host and browser configurations and qualify release candidates independently. |
| 3.3 | Compiled example transcripts, Asciidoctor, MrDocs and the source tour are checked locally. | Publish documentation and the public test matrix after acceptance. |

Tasks 1 and 2 document local review and verification. Task 3 requires
maintainer acceptance and integration. The [historical status](baseline/STATUS.md)
records earlier commits under the owning design. Its counts and timings do not
qualify the current reference.

## Verification scope

The B2 suite defines 17 native runtime programs, five compile checks, five
negative compile checks, 25 standalone header checks and six example transcripts.
The no-exceptions configuration probe is forced off. The replacement allocation
probe is native only. Report each configuration separately, without adding
repeated builds to the number of scenarios. The fuzz smoke driver uses six
seed inputs and deterministically checks prefixes and single-byte mutations.

## Optimized reader on Linux x86-64

GCC 14.2 passed the native B2 suite with exceptions enabled (57/57) and
disabled (58/58). All 25 headers compiled individually in both modes.
Clang 19.1 passed the view tests in both modes. The view tests also passed
with AddressSanitizer and UndefinedBehaviorSanitizer on GCC.
The [benchmark chapter](source/doc/benchmarks.adoc) distinguishes strict
view comparisons from the separate 43-operation native suite.

The [comparison driver](qualification/views/experiments/README.md) reproduces
the seven reader profiles. The [sample archive](qualification/views/README.md)
retains timing, allocation and Callgrind evidence. The [WebCPP checks](qualification/views/verify.txt)
compared 92,165 combinations of input and limits. The [interoperability checks](qualification/views/cross.txt)
compared 51,187 inputs. Both strict controls agreed with WebCPP.
The original soft check accepted 62 additional invalid integer spellings.
These suites share inputs.

## Earlier view reference on Linux x86-64

The following matrix and browser evidence predate the scalar and capacity
changes. Repeat the complete target matrix on the release candidate.

| Toolchain and runner | Exceptions on | Exceptions off |
|---|---:|---:|
| GCC 14.2.0 | 57/57 | 58/58 |
| Clang 19.1.7 | 57/57 | 58/58 |
| Emscripten 6.0.11 with Node.js | 56/56 | 57/57 |
| WASIp2 with Wasmtime 50.0.1 | 56/56 | 57/57 |
| WASIp3 with Wasmtime 50.0.1 | 56/56 | 57/57 |

The [GCC matrix](qualification/gcc.csv) and [Clang matrix](qualification/clang.csv)
use different native runs and the same three WebAssembly reports. The WASI
builds used Clang 23.1.0 from wasi-sdk. The [browser record](qualification/browser.json)
covers the integration program in Chromium 156 and Firefox 153 with both
exception settings. It records the original Emscripten objects and browser
link flags. The [Wasm sizes](qualification/wasm.csv) are exact file sizes
of the integration executable and any JavaScript loader. They include test
code and runtime support. B2 used debug settings and the web links used
`-O0 -g0`. These sizes cannot predict an optimized consumer's payload.

The [sanitizer log](qualification/sanitizers.log) covers seven GCC programs
with ASan and UBSan. The [trace](qualification/trace.log) covers scenario
bindings and the reporting tests. The separate native benchmark was refreshed at
`f13b669`. See the [benchmark tables](qualification/native/tables.md),
[environment and source digests](qualification/native/environment.txt) and
[method](source/bench/README.md) for synthetic native inputs. The libtorrent
comparison applies to borrowed indexing on valid inputs only. Typed construction
and output have their own measurements. Payload-skipping throughput does not
measure memory bandwidth. The old editable reference has different semantics.

MSVC, Apple Clang, branded Chrome, optimized browser comparisons against
JavaScript and remote CI remain unverified for this revision.

## How to resume

Start with [the verification plan](plan.md) and an extracted Boost 1.93.0.
Use the corresponding WebCPP C++23 superproject, including Config, Codecs
and Secure. Regenerate results for changed code. The public boundaries of the
reference are the installed headers under [include](source/include/webcpp/).
Keep the optional adapter separate from the umbrella header.
