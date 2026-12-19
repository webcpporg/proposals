# UBJSON reference status

> **Migration input.** The [unified Data Formats proposal](../../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::ubjson` and the optional Codecs adapter.

19 December 2026. Local draft. The [reference](source/) holds the headers, the B2 suite
(`test/`), six examples with transcripts (`example/`), the guide and reference (`doc/`) and a
release benchmark (`bench/`). The organization has not reviewed or published this proposal.

## Lanes

Debug builds of `libs/ubjson/test` and `libs/ubjson/example` in an isolated superproject with
Config, Wire, Codecs and Secure, every registration in both exception modes, run on 19 December
2026 at the head that fixes the MSVC findings below. A test count is the number of registrations
that passed (26 headers alone, 6 compile checks, 9 negative compile checks and 14 run tests;
`config_no_exceptions` builds only without exceptions and `allocation` runs only natively).
Examples are run and compared with their transcripts.

| Lane | Tests, exceptions on | Tests, exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, macOS 27.0, arm64 | 54/54 | 55/55 | 6/6 per mode |
| Apple Clang 21.0.0 with `_LIBCPP_HARDENING_MODE_DEBUG` | 54/54 | 55/55 | 6/6 per mode |
| GCC 14.2, Ubuntu arm64 | 54/54 | 55/55 | 6/6 per mode |
| GCC 14.2, Ubuntu arm64, with `_GLIBCXX_ASSERTIONS` | 54/54 | 55/55 | 6/6 per mode |
| Clang 18.1, Ubuntu arm64 | 54/54 | 55/55 | 6/6 per mode |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 53/53 | 54/54 | 6/6 per mode |
| WASIp3, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 53/53 | 54/54 | 6/6 per mode |
| Emscripten 6.0.11, Node | 53/53 | 54/54 | 6/6 per mode |
| MSVC 14.3 and 14.5, x64, before the fixes (see [MSVC](#msvc)) | 45/54 | 46/55 | 6/6 per mode |

The two hardened lanes stand in for the checked iterators of MSVC's debug runtime, which the
tests that did not compile there have not met yet. Clang 18 passes since the Wire core gave up
`[[no_unique_address]]` on the `decimal` member of `wire::detail::input_state`, which crashed
GlobalISel's InstructionSelect at `-O0` on arm64 (exit 139) in five test registrations and two
examples per mode.

`b2 libs/ubjson/doc` (MrDocs and Asciidoctor, Apple Clang) builds the guide and the reference
with no finding of the documentation checks.

## MSVC

The mission's MSVC lane built the reference as merged into the Wire work branch (`15916e6`) with
MSVC 14.3 (cl 19.44) and 14.5 (cl 19.52): Boost 1.93, x64 debug, `/W4 /WX`,
`/std:c++23preview`, `/MDd` with `_ITERATOR_DEBUG_LEVEL=2`, no `/utf-8`, both exception modes.
Both versions reported the same findings, and every other registration and example passed.

| Finding | Where | Fix |
|---|---|---|
| C4702, unreachable code: five run tests (`grammar`, `streaming`, `differential`, `fuzz_smoke`, `fuzz_encoder`) and the `fuzz` compile check did not compile | `basic_parser.hpp`, the no-op dispatch returned `true` after an `if constexpr` branch that returns for a handler with `on_noop` | the fallback return is in the `else` branch |
| C5030, unknown attribute `[[gnu::noinline]]`: `bridge` did not compile | `test/bridge.cpp` | `BOOST_NOINLINE` |
| C4459, the local alias `parser` hides `test::parser`, which the using-directive makes global | `test/bridge.cpp` | renamed `probe_parser` |
| `views` failed: 5 allocations counted where 4 are expected | `test/views.cpp`: moving a document over a counting resource; MSVC's debug containers allocate a checked-iterator proxy through their allocator when constructed or moved | `test/bookkeeping.hpp` measures that block once, on an empty `std::pmr::vector`, as the tests of Codecs, Document and Trystero do, and the count leaves it out; elsewhere it measures 0 and every count is as before |
| `allocation` failed: the growable index seemed not to allocate | `test/allocation.cpp`: under `/MDd`, `std::pmr::new_delete_resource()` lives in the runtime DLL, whose calls to `operator new` the test's replacement never sees | the index is given a counting resource of the test's own, then run with one as the default resource: both must allocate and give every block back, and the global count must not move |

Searched for further instances in the headers, tests, examples and benchmark:

- No other `if constexpr` branch that returns is followed by code (C4702). No plain `if` on a
  template constant (C4127), no shift that a 1-byte instantiation makes too large (C4333), no
  `getenv` or other deprecated CRT function (C4996), no `std::aligned_alloc` outside the
  `_WIN32` branch that `test/allocation.cpp` already had, no non-ASCII byte and no `u8` literal.
- Clang `-Wshadow-all` and GCC 14 `-Wshadow` over every test, example and the benchmark found
  one more local that hides a namespace-scope name: `parser` in `read_split` of `test/model.hpp`.
  MSVC does not report it (the name it hides is a member of namespace `test`, not a global, and
  `mapping` and `property`, which instantiate it, passed); it is now `reader`.
- Fixed storage constructs no standard container: the index builder and the document hold the
  growable `std::pmr::vector` in a `std::optional` engaged only when a resource is given, and
  nesting frames are a `boost::container::small_vector`, which allocates no proxy. The
  `allocation` test now pins it on every runtime: the bounded paths (caller slots and frames,
  inline frames, an encoder into a `span_sink`) run with a counting default memory resource
  that must stay unused, besides the replaced `operator new`.
- In MSVC debug builds the growable index's vector also takes its proxy from the caller's
  resource, when it is built and each time the document moves; release builds
  (`_ITERATOR_DEBUG_LEVEL=0`) take none. The library keeps that vector: the block comes from
  the resource the caller chose.

Behaviour, public API, error codes and registrations are unchanged. The MSVC rerun of 14.3 and
14.5 on this head is pending.

## Second MSVC fix

A targeted Windows 11 run of `19a79c2` with an added refusing-resource
case in `views` exited with status 3 on MSVC 14.3 x64 debug, exceptions on.
The vector constructor allocates a checked iterator proxy inside a
`noexcept` operation. The growable path now checks the resource before
that constructor and the two moves into the result. Refusing a proxy
after the check or during a later move can still terminate a checked
MSVC build. Fixed slots construct no vector. Supply a parser workspace
as well to bound frame storage beyond 16 levels.

## Further checks

- libFuzzer with AddressSanitizer, UndefinedBehaviorSanitizer and stack-use-after-return
  detection on `test/fuzz.cpp` (native agreement, and typed agreement on errors and offsets across
  four splits): 3,640,788 executions in 301 seconds, no failure (Homebrew LLVM clang, Apple arm64).
- AddressSanitizer and UndefinedBehaviorSanitizer (stack-use-after-return included, Apple Clang)
  on every run test except `allocation`, which replaces the global allocator: 13 programs with
  exceptions and 8 without, no finding.
- The release benchmark of [bench/README.md](source/bench/README.md), Apple Clang on an Apple M5
  Max, under concurrent load, from the committed sources.
- OpenSpec 1.10.0 `validate --all --strict` passes; the superproject's text lint rules and the
  pinned clang-format 23.1.0 report nothing.
- Lint on 19 December 2026 at this head: clang-tidy of wasi-sdk 34 with `tools/lint/lint.sh`'s
  arguments and the nearest `.clang-tidy`, over the commands of a B2 dry run with and without
  exceptions (17 tests, 6 examples and the aggregate of the 26 public headers), reports nothing
  in the library; it reports one finding in a Wire core header (`misc-const-correctness` at
  `wire/serializer.hpp` line 244, through `test/serializer.cpp`). The pinned clang-format,
  every rule of `tools/lint/rules.py` and the pattern rules of `lint.sh` report nothing.

## Pending

The MSVC rerun, browsers, Linux and WebAssembly benchmarks, the lint and CI of a published
repository. The Wire changes listed as O3 in the [design](../design.md) would remove the
library's workarounds.
