# Status

Accepted on 2026-12-16. The implementation is on branches named `cxx23` of the superproject
(six commits), of each of the eighteen libraries (two commits each: the text, then the forms
clang-tidy asks of C++23; crypto and xstate a third, after the first CI) and of the site (one
commit). Everything below was built and run on the
implementer's machine before the branches were pushed; what the CI says is on the pull requests.

The superproject's branch was rebased, after those runs, onto two commits of main that add
browsers to CBOR's Emscripten lane. They change the CI's matrix and its test, AGENTS.md and one
release-note line, and no library; `tools/ci/matrix_test.py`, `tools/release/changelog_test.py`
and `tools/test/jamroot_test.py` were run again on the result. A fifth commit then corrected
three texts that still said C++20: crypto's row of the README's table, and the New Libraries
paragraphs of 0.1.0's release notes with the What's new written from them; the release tool's
and the documentation checker's tests and the lint's changelog rule pass on it.

## What the Jamroot gives

```jam
project /webcpp
  : requirements
      <cxxstd>23
      <toolset>msvc,<cxxstd>23:<cxxflags>"/std:c++23"
```

## What was measured before the decision

One small program per feature, compiled with warnings as errors and run, on the compilers of the
CI's lanes: Apple Clang 21 (this machine's: the CI's lane ran Apple Clang 17 until design D9
moved it to Apple Clang 21), wasi-sdk's Clang 23 and Emscripten 6.0.11 (libc++); GCC 14.2 and 15.3,
Clang 18.1.3 and Clang 22.1.2 (libstdc++, the last two in the CI's own containers); MSVC 14.3
(cl 19.44) and MSVC 14.5 (cl 19.52).

- In C++20 every one of them reports `__cpp_lib_ranges` 202110L: no
  `std::ranges::range_adaptor_closure`, no `std::ranges::to`, no `std::from_range`.
- In C++23 all nine have the closure base, `std::ranges::to`, `std::from_range_t` for a type of
  one's own, deducing `this`, a subscript operator of several arguments, `static operator()`,
  `std::byteswap` and `if consteval`.
- Missing somewhere in C++23: `std::generator` (the three libc++ toolchains, and Clang 18 on
  libstdc++ 14); `std::move_only_function` (libc++); the views `chunk`, `slide`, `as_const` and
  `cartesian_product` (libc++), `enumerate` and `stride` (Apple Clang, Emscripten); the standard
  containers' `std::from_range` constructors and `std::flat_map` (libstdc++ 14);
  `std::expected` (Clang 18 on libstdc++ 14).
- libc++ and MSVC's library refuse a left operand of `|` that is not a range before a range
  adaptor closure; libstdc++ accepts it.
- MSVC 14.3 answers `/std:c++23` with "unknown option" and accepts `/std:c++23preview` and
  `/std:c++latest`; MSVC 14.5 accepts all three.

## What broke, and what was done

| What | Where | What was done |
| --- | --- | --- |
| cl compiled as C++14 | every program, with MSVC, since b2 5.5.3 maps no `<cxxstd>23` | the Jamroot gives `/std:c++23` |
| `invalid application of 'sizeof' to an incomplete type 'Botan::HashFunction'` | Botan 3.14.1's `emsa_pssr/pssr.cpp`, with Apple Clang | Botan's sources compiled as C++20 (`tools/webcpp-botan.jam`) |
| `call to 'print' is ambiguous`, or `std::print` chosen and its formatter refused | eleven of crypto's examples, `pratt_calculator.cpp`, `pratt_double.cpp`, `document_traits.cpp`, with Apple Clang | the helper renamed: `print_hex` (all fourteen of crypto's that had one), `print_value`, `print_result` |
| 943 clang-tidy findings of five checks that apply since C++23 | every library, and the tools' fixtures | `modernize-use-std-print` turned off with its measured reason; the other four met by clang-tidy's own fixes in 171 files, and by hand in the twenty-five places where it offered none or analysed nothing |
| `no matching function for call to 'post'` in the Linux lint | `libs/asio/test/run_family_test.cpp`: clang 23 cannot call libstdc++ 14's `std::bind_front` object in C++23 | the test posts a functor of its own |
| a generator's test and a lint fixture expected the old forms | crypto's `doc/tables/generate_test.py`, `tools/lint/lint_test.py`, `tools/test/fixtures/component_demo` | they expect, and write, the new ones |

Generated files were changed through their generators: crypto's `detail/capabilities.hpp`
(`doc/tables/generate.py`), and beast's thirty-two browser applications (`prepare_browser.py` and
the same sixty-four lines of `normalization.patch`; `prepare.py` reproduces the tree).

## What was built and run

Two rounds. The first ran before the forms clang-tidy asks for were applied, the second after, on
the same build directories, where the change of `<webcpp/config.hpp>` rebuilt nearly everything.
Each lane builds and runs the tests and examples of every library that declares its target.

| Lane | Libraries | First round | Second round |
| --- | --- | --- | --- |
| Apple Clang 21, native | 18 | every test, 0 failed | 2168 passed, 0 failed |
| GCC 15.3, native | 18 | 1880 passed, 0 failed | 1848 passed, 0 failed |
| GCC 14.4 (Homebrew, on macOS), native | 18 | 1880 passed, 0 failed | 1848 passed, 0 failed |
| wasip2 (wasi-sdk's Clang 23, wasmtime) | 16 | 1728 passed, 0 failed | 1692 passed, 0 failed |
| wasip3 (wasi-sdk's Clang 23, wasmtime) | 16 | 1759 passed, 0 failed | 1723 passed, 0 failed |
| Emscripten 6.0.11 (node) | 15 | 1863 passed, 0 failed | 1831 passed, 0 failed |

A second round counts fewer tests than the first where a test's inputs did not change and b2 did
not run it again. The six libraries that a last correction touched (asio, codecs, crypto, hash,
secure, trystero) were run once more natively with Apple Clang: 0 failed.

Also on the final tree:

- **The lint.** macOS: every rule clean. Linux (the CI's Lint job in its container): the whole
  lint at the commit before the last correction found that one file alone; the lint in its
  one-file mode at the last commit is clean ("the CI lint would pass").
- **`b2 -a doc`:** every page and API reference, 0 failed.
- **The tests of the build and of the tools:** the seventy-four of `tools/`, each as
  `python3 <path>`: seventy-three passed in one run, and `tools/lint/lint_test.py`, whose fixture
  was corrected after that run, passed alone (eighty cases). crypto's
  `doc/tables/generate_test.py` passes.
- **The generated-file lanes** of idna (`tables`) and lexical (`generated`): each file equals
  what its generator writes.
- **OpenSpec:** `openspec validate --all --strict --no-interactive` at version 1.10.0 in every
  root, `tools/proposals.py check` and `tools/proposals_test.py`.

## MSVC

MSVC 14.5 (cl 19.52), x64 programs on Windows 11 ARM64, with the CI lane's b2 command:

| What | Tree | Result |
| --- | --- | --- |
| tests and examples of config, secure, codecs, cbor, pratt, idna, lexical and document | the first commit, before the forms clang-tidy asks for | 510 passed, 0 failed |
| tests and examples of crypto and hash | the commit before the last corrections, with those forms; the later corrections there removed a duplicate include from three files and changed crypto's generator test | 1176 passed, 0 failed |

## What was not run here

- The Linux lanes as the CI runs them: GCC 14 and Clang 18 in their container, GCC 15 and
  Clang 22 on Ubuntu 26.04. GCC 14 and 15 were run on macOS instead; Clang 18 and Clang 22 on
  libstdc++ were run on the probes and on asio's `run_family_test.cpp` alone.
- The own lanes of the libraries: oracle, constant-time, fuzz, sizes, browser, interop, relayed
  and the others, but for the two generated-file lanes above.
- MSVC 14.5 beyond what "MSVC" above lists: no other library on the final tree.

## The CI

The first run of webcpporg/webcpp#84's CI, on 2026-12-20: 190 checks passed, 3 were skipped and
one failed. Every lane was green, the Linux lanes as the CI runs them (GCC 14 and Clang 18 in
their container, GCC 15 and Clang 22 on Ubuntu 26.04) and MSVC 14.5 on every library among them.
`CI / Report` failed on ten programs of `clang-darwin-17`, Apple Clang 17 of the `macos-15`
runner, built from eight files of codecs, crypto, hash and secure: `no member named 'iota' in
namespace 'std::ranges'`. Each library's own pull request failed as foreseen, since its CI builds
it inside the superproject's main, C++20 until #84 merges: `#elifdef` and lambdas without `()`
read as C++23 extensions, `contains` missing, and hash's `doc/llms.txt` against main's generator.

Before the second run: the Apple Clang lane moved to `macos-26` (design D9). Main had meanwhile
moved crypto's and hash's pins (archived proposal links, three lines of `doc/jamfile.adoc` each),
so both libraries' branches were rebased onto their main, and the superproject's onto its own;
crypto's generated pages were written again by `doc/tables/generate.py`. What the three message
tests of crypto now say Apple Clang 21 offers was compiled here, with Apple Clang 21, and with
Clang 22 in the CI's own container: the two make the same corrections. xstate's
`test/CONVERSION.md` still named the Jamroot's `<cxxstd>20`, and names `<cxxstd>23`.

The second run, on 2026-12-21, passed every check: 191 of them, with 3 skipped as on any pull
request (Pages, Publish and Prepare environments). `clang-darwin-21`, Apple Clang 21 on the
`macos-26` runner, built and ran every program. Its Clang 22 lane was cancelled once on a
misreading: the live log of a running job comes in blocks of about 2 MB, and in both attempts it
stopped at the same line for half an hour; run again, the lane passed.

On 2026-12-21 every branch was fast-forwarded into its main, so that each pull request reads as
merged and each gitlink names a commit of its library's main: the superproject to `b32bf0f`, the
site and the eighteen libraries to the commits it names. The superproject's CI on main passed all
192 of its jobs (Prepare environments skipped), Publish and Pages among them:
webcpporg.github.io serves the site built from `b32bf0f`, which says C++23. Each library's own CI
on main, which builds the library inside that main, passed too.
