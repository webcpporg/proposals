# BSON reference status

> **Migration input.** The [unified Data Formats proposal](../../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::bson` and the optional Codecs adapter.

19 December 2026. Local draft. The [reference](source/) holds the headers, the tests, five
compiled examples with transcripts, the guide and reference pages, and a native benchmark. It
builds against the Wire reference of the same date.

## Lanes

Counts are passed registrations of `libs/bson/test` per exception mode (each header compiled alone
counts once); examples are the transcripts B2 compared, both modes together.

| Lane | Exceptions on | Exceptions off | Examples |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | 61/61 | 62/62 | 10/10 |
| GCC 14.2, Linux arm64 | 61/61 | 62/62 | 10/10 |
| Clang 18.1, Linux arm64 | 61/61 | 62/62 | 10/10 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | 60/60 | 61/61 | 10/10 |
| WASIp3, wasi-sdk 34.0, Wasmtime 47.0.3 | 60/60 | 61/61 | 10/10 |
| Emscripten 6.0.11, Node | 60/60 | 61/61 | 10/10 |

Every lane ran from scratch (`b2 -a`) against the Wire reference of the same date, after the MSVC
fixes below, and the report of each passed. The allocation test runs natively only: it replaces
`operator new`. The test `corpus` runs on every lane. Built separately with Apple Clang at `-O1`
under AddressSanitizer and UndefinedBehaviorSanitizer, the 14 test programs other than
`allocation` pass in both exception modes with no report, `corpus` reading the committed corpus.
Clang 18.1 passes since Wire commit 5d8dcf8 removed the `[[no_unique_address]]` member on which it
crashed.

## Lint

clang-format and clang-tidy of wasi-sdk 34 (Clang 23.1.0), with `tools/lint/lint.sh`'s arguments,
over the compilation database `tools/lint/compile_commands.py` writes from B2's dry runs on the
four targets (each translation unit with and without exceptions, the aggregate of the public
headers and each public header alone), and the lint's pattern rules and Pyright: no finding in
this library's files. With Config and Secure taken from their lint branches (which spell
single-macro conditions with `#elifdef`) and the Wire reference of the same date, clang-tidy
reports no finding in their headers either.

## Second MSVC fix

On Windows 11 with MSVC 14.3 x64 debug and exceptions on, a refusing-resource
test added to `7bdc05a` ended with status 3. The checked vector's proxy now
has a probe before construction and both moves into the result. Refusal
after a successful probe can still terminate in these MSVC builds.
The new `allocation_failure` code is appended at 40. It covers the
growable index and deep nesting with fixed records. No earlier code changed
number. The seekable encoder backpatches in place. The sizing plan and
nesting stacks request raw storage and construct no PMR container.
The generic bridge test checks that an int64 holding 1 keeps its width.

## MSVC

The first MSVC 14.3 and 14.5 lanes (x64 debug, Boost 1.93, `/W4 /WX`, both exception modes) ran an
earlier snapshot of this reference: 37 of 61 tests passed with exceptions and 38 of 62 without,
and no example ran, mostly because of a warning in a header every program includes. Each finding
is fixed below; the MSVC rerun is pending.

- C4333 in `detail::store_le`, reached from the pull encoder's single-byte writes: it shifted a
  1-byte value right by 8. A 1-byte value is now stored without a shift.
- A library defect: over caller storage, `document_view` built an empty `std::pmr::vector` over
  `std::pmr::null_memory_resource()`. A debug MSVC container allocates a proxy through its
  allocator whenever it is constructed or moved, so `parse_view` into fixed storage threw
  `std::bad_alloc` in a `noexcept` constructor and ended the program. The owned records are now
  an optional vector, built only when the index owns them, and the test `views` checks that
  fixed storage takes nothing from the frames resource, the default resource or the null
  resource, when the document is built or moved, and that nothing throws.
- The test `views` counted those proxies among a resource's allocations: its counts now leave
  out a standard container's own block, measured once in
  [test/bookkeeping.hpp](source/test/bookkeeping.hpp) as Codecs, Document and Trystero do, and
  stay as asserted on the other standard libraries.
- The allocation test called `std::aligned_alloc`, which MSVC lacks: the aligned forms of its
  replaced allocation functions use `_aligned_malloc` and `_aligned_free` on Windows, as
  Bencode's allocation test does. Its resource drew from `std::pmr::new_delete_resource()`, which
  under `/MDd` lives in the runtime DLL beyond the replaced `operator new`: it now draws from the
  replaced `operator new` itself, releasing through the unsized aligned form, which the standard
  library also declares under Clang 18, so both counts see every block.
- C4996 on `std::getenv` in the test `corpus`: the corpus directory variable is read with
  `_dupenv_s` under MSVC; no warning is disabled.

The library was searched for further instances: there is no other shift of a possibly 1-byte
value, environment read, `aligned_alloc` or standard container over a null resource, no `u8`
literal or non-ASCII source byte, no plain `if` on a constant, no statement after an
`if constexpr` that returns, no unknown attribute, and no comparison of mixed signedness that
Clang's `-Wsign-compare` sees or that involves a `numeric_limits` bound. The other
exact allocation counts (the allocation and streaming tests') involve no standard container, or
see its block on both sides. Locals hiding other declarations were searched with Clang's
`-Wshadow-all`, GCC's `-Wshadow` and a walk of Clang's syntax trees of every test and example;
none of the kinds MSVC reported in the other libraries was found. Three changes are
precautions: two parameterless lambdas with a trailing return type (`[&] -> std::size_t`, a C++23
form that no MSVC lane has compiled yet) now deduce it; six `std::numeric_limits<T>::max()` calls
in the headers are parenthesised against a `windows.h` `max` macro, as the Wire core does; and a
test loop variable named `round`, which hides the C library's function, is renamed.

## Oracle

The MongoDB BSON corpus (commit `49d9ac2`, CC BY-NC-SA 3.0 US) is committed unchanged in
[test/external/bson-corpus](source/test/external/bson-corpus/README.md) by the owner's decision
of 19 December 2026. On every lane above, in both exception modes, the test `corpus` read its 31
files, accepted all 731 valid cases and their 11 converted forms with identical traces from the
parser, the cursor and the views, re-encoded every canonical form bit for bit, and rejected all
75 decode errors with the same error and offset from all three: 731 of 731 valid cases and 75 of
75 decode errors passed. Of the 4 degenerate forms, the 3 arrays with non-canonical keys are
refused by the strict default and read with the lenient array-key policy; the regex with unsorted
options is read by the default policy, which preserves options, and refused by
`regex_option_policy::sorted`. The library has no path that reorders regex options: the canonical
re-encoding of that case comes from the test's re-encoder, which sorts them. The 180 parse errors
test Extended JSON and decimal128 text, which the library does not parse; the test counts them and
runs none.

## Documentation and measurements

The documentation target (`libs/bson/doc`, MrDocs, the doc comment check and the rendered page
check) builds on Apple Clang. The benchmark ran in release mode on an Apple M5 Max shared with
other builds; [the results](source/bench/README.md) give the numbers and their limits.

## Pending

The MSVC 14.3 and 14.5 rerun after the fixes above; the Chrome and Firefox lanes; the cross-format
conformance suite (owned by the Wire lead); the owner's rulings on the open questions O2 to O6 of
the [design](../design.md).
