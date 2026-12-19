# Lint qualification

Local evidence that the Bencode reference passes the lint of the pinned
WebCPP superproject (`16a373a`), on branch `wire/q2-bencode-lint`. Nothing
is pushed. Paths in the environment files start at `$WIRE`, the local
mission workspace.

## How the lint ran

- An overlay superproject built by the mission's overlay tool held copies
  of Config, Codecs, Secure and the Wire core of the proposals tree at
  `1bbded7`, and a copy of this reference that is its own git checkout.
  The superproject's `.clang-tidy`, `.clang-format` and `pyrightconfig.json`
  sat at its root, so every source took the nearest `.clang-tidy` as in the
  CI: `test/.clang-tidy`, `example/.clang-tidy` or the root's.
- The compilation database came from `tools/lint/compile_commands.py` of the
  superproject over B2 dry runs: its targets in order (native, wasip2,
  wasip3, emscripten), the twin of every command without exceptions and the
  aggregate of every public header. The request was limited to
  `libs/bencode/test` and `libs/bencode/example`, because the own lanes of
  Codecs and Secure need OpenSSL sources that the overlay does not hold.
  As in the previous qualification, each public header was also analysed
  alone, with and without exceptions. The module wrote 87 commands, one of
  them for the superproject's throw handler, and the header units added 54:
  68 translation units of the library, each analysed with every command it
  has.
- clang-tidy of wasi-sdk 34 (LLVM 23.1.0) ran with the arguments of
  `tools/lint/lint.sh` on this Mac: its header filters,
  `--target=arm64-apple-darwin27.0.0`, the SDK of `xcrun --show-sdk-path`,
  `-DBOOST_UNORDERED_DISABLE_NEON` and Apple Clang's resource headers after
  every other directory.
- clang-format of wasi-sdk 34 checked every C++ file. The pattern rules of
  `lint.sh` (io_context::run, fluent chains, returns `*this`, em dash, JSON
  literals, banned word in files, names and commits, clock, disk and
  network) and every rule of `tools/lint/rules.py` read every file of the
  library. Pyright 1.1.414 read its Python files with the root's
  configuration.

## Findings

At `1bbded7`, clang-tidy reported 951 distinct findings in 41 files of the
library, 874 once the example files that `test/baseline.cpp` includes are
counted under one spelling ([tidy-before.txt](tidy-before.txt)). The most
frequent checks were `readability-braces-around-statements` (224),
`misc-const-correctness` (166), `readability-named-parameter` (76),
`misc-use-internal-linkage` (70), `modernize-use-designated-initializers`
(64), `readability-trailing-comma` (63), `readability-implicit-bool-conversion`
(30), `readability-convert-member-functions-to-static` (29) and
`bugprone-signed-bitwise` (27); 32 other checks reported 125. The other
rules reported a changelog line that started with no listed verb, three
fluent chains (`test/borrowing.cpp`, `test/numeric.cpp` and
`test/pmr.cpp`), five Pyright errors in `tools/browser.py` and three
warnings in `tools/header_guide.py`.

At `69ddbdd` the library has no finding. Every rule ends clean and Pyright
reports nothing. clang-tidy still reports seven findings in headers of
other libraries that Bencode's translation units include:

| Header | Line | Check | Owner |
|---|---|---|---|
| `webcpp/config.hpp` | 75, 77, 79 | `readability-use-concise-preprocessor-directives` | Config; the `#elifdef` patch on `wire/config-lint` |
| `webcpp/secure/declassify.hpp` | 26, 48 | `readability-use-concise-preprocessor-directives` | Secure, pinned superproject |
| `webcpp/wire/event.hpp` | 183 | `readability-redundant-parentheses` | Wire core |
| `webcpp/wire/output.hpp` | 200 | `misc-const-correctness` | Wire core |

The two Wire findings appear only where Bencode instantiates the templates.
The first is the parentheses that keep the `windows.h` max macro out, which
needs the suppression the Bencode headers use; the second is the `less`
comparator of a sorted map output, which can be `auto const`.

Pyright reports `tables` unresolved in `bench/guide.py` only when the file
lies outside the project root. In the superproject's layout it resolves the
module beside `guide.py`, as it does for Cobalt's `bench/plot.py`, so that
file is unchanged.

## What changed

The commits fix each finding in the code and keep every public name,
signature, error code, registration and result. A suppression remains, with
its reason above it, only where the check is wrong for this code: string
literals and caller arrays taken by array reference (16), the parentheses
that keep the `windows.h` max macro out (6), optionals that a builder or
the first parser event always engages (4), the 64 reader frames written
before they are read (3), the Codecs cursor whose call operator may be
non-const and `main`'s `char** argv` (2), the `enable_borrowed_range`
specializations (1), and, in tests, the allocation counter, the recursion
over a contract vector, two deliberate copies, the reproducible seed, two
`int` exceptions and two deleted callbacks that hide the recorder's (9).

`misc-const-correctness` would also have made the error code of
`named_events::start_key` const, which turns the requires-expression that
detects `on_key_size` false and silently skips a handler's callback. The
error code is now declared inside the branch that calls it.
`readability-trailing-comma` reads an empty brace followed by a comma as a
trailing comma, so those arguments are spelled `parse_options()`,
`limits()`, `serialize_options()` and `format()`.

## Release comparison

`compare.sh` built the benchmark of three trees with Apple Clang 21.0.0,
`-std=c++23 -O3 -DNDEBUG`, section garbage collection, Boost 1.93.0, the
same inputs and the same Wire headers, verified every build, and ran the
timing program of each tree once per round in rotating order, one process
at a time:

| Comparison | Trees | Rounds | One-minute load |
|---|---|---:|---|
| [1](comparison-1.md) | base `1bbded7`, unit `57deabf`, base2 `1bbded7` | 9 | 9.35 to 9.72 |
| [2](comparison-2.md) | base `1bbded7`, unit `57deabf`, base2 `1bbded7` | 15 | 9.06 |
| [3](comparison-3.md) | base `1bbded7`, final `69ddbdd`, base2 `1bbded7` | 15 | 14.30 to 14.85 |

base2 is a second copy of the base tree, built and run as a separate
program, so its ratios show the noise of the host: an Apple M5 Max with
macOS 27.0 shared with a virtual machine and other builds. Every row of
every comparison, for all 46 operations on the three inputs, is within
noise by `compare.py`'s rule: no row differs by more than 3% in the same
direction in every round. The overall ratios of the changed tree range from
0.963 to 1.069, 0.968 to 1.045 and 0.977 to 1.021 in the three comparisons;
those of base2, the same code, from 0.959 to 1.034, 0.980 to 1.067 and
0.980 to 1.022. Heap calls and peak bytes are identical in every row.

The release programs of the base and the final tree also have the same 342
functions, and all but seven have the same instructions. Six are
instantiations of `integer_projection`, whose decimal scratch is now a
`std::array` written with `std::ranges::copy`: they differ in register
choice and block order, by one or two instructions. In `serializer::read`
one conditional select tests `n == 0` instead of `n != 0` with its two
error codes swapped, the spelling of `n != 0 ? ... : ...`. The final tree
and `57deabf` produce identical code.

## Lanes

[lanes.csv](lanes.csv) lists every B2 lane run on `69ddbdd`: debug builds of
the Bencode tests and examples in both exception modes, against the Wire
headers of `1bbded7`. Every lane passes every applicable registration; the
WebAssembly lanes have one registration less per mode because the
allocation test is native only. Apple Clang also passed at `89bd49d`,
`3428d66` and `1134c93`, the intermediate commits that change tests or
headers alone. At `57deabf` every lane passed except GCC 14, which refused
a possibly dangling reference in `test/numeric.cpp`; `d23e374` keeps the
error code by value.
