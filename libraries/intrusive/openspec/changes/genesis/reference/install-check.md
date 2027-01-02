# CUT-010. Build the examples separately from the library

The public target `/webcpp/intrusive//intrusive` provides the structural
headers. Clients can select a tree layout and traverse a linked tree using
only this target. Programs that calculate commitments also select WebCPP.Hash and add
`source/example` to their include search path. For instance,
`<intrusive/examples/bitcoin/merkle.hpp>` belongs to the examples and puts
its declarations in `webcpp::intrusive::examples::bitcoin`. These example
headers stay out of the library installation.

## Acceptance contract

* Given a fresh staging directory, copy all public structural headers
  and Config. Match every header against exactly one headers-alone pattern
  in the test Jamfile. Put the selected Hash headers and Secure dependencies under
  a separate provider root. Keep all source checkouts unchanged.
* When a consumer builds, copy just its source and required example headers
  to a private directory. Preserve the relative arrangement of fixtures.
  Every example header must be hidden if the example path is omitted,
  including when the provider path is present.
* When a consumer runs, require a successful exit and compare the SHA-256
  of its unmodified standard output with that of its expected file. Every
  documented example excerpt must be associated with an actual compiler
  dependency of the named program.
* Given a missing structural include or an accidental import of the
  unstaged Hash umbrella, require the corresponding missing-header diagnostic.
  Reject missing programs, duplicate rows, stale sources, incorrect outputs,
  undeclared example dependencies and incomplete visibility controls.

## Consumer matrix

The [example registrations](source/example/Jamfile) name sources under
`intrusive/examples/`. The table lists the example directories each
program uses in addition to the structural core. The driver copies only
the referenced files within those directories. The composition program
selects three independent implementations. Its combination is explicit
in its own source.

| Program | Example header directories | Hash |
| --- | --- | --- |
| `tree` | None | No |
| `radix_quick`, `ipv4`, `ipv6`, `prefix_search`, `radix_aos`, `radix_soa`, `radix_wasm` | None | No |
| `burst`, `hat`, `capacity`, `external` | None | No |
| `rank_select`, `louds`, `static_dictionary`, `constexpr`, `autocomplete` | None | No |
| `terminal`, `checkpoints` | None | No |
| `compact` | mssmt, support | Yes |
| `bitcoin`, `bitcoin_frontier`, `taproot`, `external_frontier` | bitcoin, support | Yes |
| `bittorrent` | torrent, support | Yes |
| `mls` | mls, support | Yes |
| `linked_mls` | None | No |
| `mssmt` | mssmt, support | Yes |
| `utreexo` | utreexo, support | Yes |
| `consistency` | ct, support | Yes |
| `merkle_profiles` | torrent, ct, utreexo, support | Yes |

Each of the 31 programs builds in four configurations on Linux x86-64.
GCC 14 and Clang 24 each check exceptions on and off. The driver compares
124 outputs per dependency configuration and checks the
[tagged listings](evidence/snippets.csv) against the guide and the compiled
files. Each listing keeps its full example-relative source path. The
program column uses the unique executable stem.

## Inputs and evidence

* [Results](evidence/install-results.csv) record a source, expected and
  observed output, executable and dependency SHA-256 for each client and
  mode. A binary hash identifies one build. Different toolchains and
  paths can legitimately change that hash.
* [Input manifest](evidence/install-manifest.csv) includes all public
  headers, the modular dependency set, 31 example sources and their expected
  files, the example headers, shared support, fixtures, Jamfile and
  exception handler. The manifest records each source once even when a
  shared header is copied into several client directories.
* [Dependencies](evidence/install-deps.csv) name the staged files used
  by each client. The dependency fingerprint covers sorted pairs of
  relative path and input hash joined by one space, with a newline
  between pairs. Native system and Boost files are checked for origin
  during compilation and omitted from the staged file list.
* [Compiler checks](evidence/install-check.log) record toolchains,
  isolation probes, exception modes and the three report checksums.
  [Control tests](evidence/install-tests.log) exercise the evidence
  checker independently.

The primary baseline is a clean Git export of the superproject's
`d35ce63` dependency selections. These select Config at `e2b883a`,
Secure at `08ac734` and Hash at `d60c592`. The
[working-copy control](evidence/install-local/install-results.csv)
uses the same modular selection with the local dependency versions.
Compare the [two manifests](evidence/install-local/install-manifest.csv)
and each compiler's dependency paths before comparing binary checksums.
The acceptance audit counts identical binaries within each configuration.

## Repeat the control

Run this Bash recipe from the Genesis reference directory on x86-64 Linux.
Set `W` to the superproject, `BOOST_INCLUDE` to the root of the Boost 1.93
headers, and `CLANGXX` to the Clang 24 C++ driver. GCC 14 defaults to
`/usr/bin/g++`. Clang uses the native GCC toolchain and system linker. The
Git object databases must contain the recorded revisions. This procedure
uses an external scratch directory and leaves all checkouts unchanged.

```bash
set -eu -o pipefail
scratch=$(mktemp -d)
base=d35ce63d8a9aa7797c204a83a7289ce2a5862759
deps="$scratch/deps"
mkdir "$deps"
git -C "$W" archive "$base" tools/throw_exception.cpp | tar -x -C "$deps"
for lib in config secure hash; do
    rev=$(git -C "$W" rev-parse "$base:libs/$lib")
    mkdir -p "$deps/libs/$lib"
    git -C "$W/libs/$lib" archive "$rev" include | tar -x -C "$deps/libs/$lib"
done
python3 -B controls/install_check.py --webcpp "$deps" --boost "$BOOST_INCLUDE" \
    --clang "$CLANGXX" --work "$scratch/clients"
python3 -B controls/install_check.py --verify --webcpp "$deps"
python3 -B controls/install_check.py --verify --reports evidence/install-local
python3 -B controls/install_test.py -v
```

The build requires a new work directory and writes its results under
`$scratch/clients/reports`. A failure during compilation, execution or
verification returns a nonzero exit code. Run the same command with
`--webcpp "$W"` and a new work directory to measure the current working
copy. Use `--verify --reports <directory>` to review another report set.

For a review without compilers or the superproject, run
`python3 -B controls/install_check.py --verify`. This checks the local
candidate and example bytes, guide excerpts, matrix, controls, expected
output and file checksums. Adding `--webcpp` also checks the external
dependency bytes. An offline review cannot attest to the execution of a
binary. Repeat the build for fresh execution evidence.

## What the control establishes

The [driver](controls/install_check.py) checks the single structural
library target and each example's explicit Jamfile requirements. It stages
the structural headers at `include/`. Each client receives a private
`clients/<program>/consumer/` directory containing its source and the
example headers reachable through its literal includes. The driver follows
quoted relative paths as well as `<intrusive/examples/...>` includes.
A header can use its own directory and shared support. Shared support
cannot depend on a particular example.

A client using Hash adds `providers/include/` and its private consumer root
to the compiler search path. The tree configuration and linked traversal
examples use only the core include path. Each compiler must parse the
structural umbrella in isolation, find `basic_tree.hpp`, `frontier.hpp`,
`trees/operations.hpp` and `trees/slots.hpp` only with the core prefix,
and fail to find the Hash umbrella even
with the modular provider root. Preprocessor checks with `__has_include`
test all 31 client configurations and one more with Hash but no example
path. The driver checks the exception mode through a compiler feature
macro. The builds without exceptions link the superproject's Boost
exception handler.

Each compiler emits dependency files with `-MD`. The driver resolves paths,
checks external header origins and removes only the matching
`clients/<program>/` prefix when recording relative paths. The compiler
must use exactly the selected example files. A fixed process environment
keeps inherited include and compiler flags out of the build. The
[negative controls](controls/install_test.py) cover incorrect requirements,
unexpected targets, missing and duplicate clients, failed programs, source
and dependency drift, ambient includes, cross-example leakage and missing
log entries.

The provider prefix includes nine digest-related headers, selected explicitly
by the driver. Package manager integration and deployment of a complete
distribution remain separate checks.
