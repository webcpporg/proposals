# Validate WebCPP.Intrusive and clang-tidy 24 on macOS and Windows

Run this review on **one native host at a time**. Use Apple Clang on macOS and MSVC
on Windows. Keep the results separate. Report progress in Portuguese every ten minutes
during long jobs and write project files in English.

This directory is self-contained. Use all files from the same GitHub commit.
No previous cloud workspace, archive or chat transcript is required.

| File | Purpose |
|---|---|
| [checkout.py](checkout.py) | Prepare isolated checkouts in a new directory. |
| [commits.csv](commits.csv) | Identify the exact 17 revisions across 16 repositories. |
| [check-native.py](check-native.py) | Check each B2 report against the Genesis target inventory. |
| [validation-linux.json](validation-linux.json) | Compare with the previous Linux measurements and unresolved diagnostics. |
| [files.txt](files.txt) | Locate the 694 changed paths in the original review. |
| [SHA256SUMS](SHA256SUMS) | Verify this guide, scripts, manifest, inventory and results as downloaded. |

## Protect the review

Keep personal checkouts untouched. Work in a new, short path without spaces. Store logs
and reports outside the repositories in a directory named for the host, compiler and date.
Keep credentials and private environment variables out of reports. Preserve the original
diagnostics and failing input before trying a fix in a separate copy. Rerun the affected check
and distinguish both results. Never weaken a check, suppress a warning, add or move a
`NOLINT` or change an ABI to make a diagnostic disappear.

Keep the historical evidence intact. Leave submodule pins, the main branches, submission,
approval, pushes, merges and releases to the maintainers. Container and Virtio are out of scope.

## Prepare the sources

1. Record OS, architecture, SDK, compiler, Git and Python versions. Use Python 3.9 or newer.
   On macOS check `xcrun clang++ --version` and `xcrun --show-sdk-path`. The project matrix
   targets macOS 26 and Apple Clang 21. On Windows use native Python, Git for Windows,
   the Windows SDK and Visual Studio 2026 x64 Developer PowerShell with MSVC 14.5.
   Run Windows jobs on native Windows. Record any toolchain difference.
2. Set `KIT` to the absolute path of this directory. Verify the six hashes in `SHA256SUMS`
   on the original LF files. Review the two Python helpers. From this directory, run
   `python3 -B checkout.py "$HOME/wcp-review"` on macOS or `py -3 -B checkout.py C:/wcp`
   on Windows. Choose a fresh destination if the example path exists. Allow several GiB
   for the checkouts and additional space for Boost, LLVM and build outputs.
3. The script checks out `w` (superproject), `p` (Intrusive Genesis) and `o` (organization
   proposal) separately. It verifies each detached HEAD against [commits.csv](commits.csv).
   The workflow uses the library and third-party submodules and four nested transport
   sources. It skips the unrelated SSH site checkout and the benchmark's nested fixtures.
   Fourteen libraries use the reviewed commits locally. Never stage those gitlinks.
4. Set `REF` to the absolute path of `p/libraries/intrusive/openspec/changes/genesis/reference`.
   Verify that the new `w/libs/intrusive` copy matches `REF/source` before building.
   Read the applicable `AGENTS.md`, `CODING-GUIDELINES.md`, README, contribution rules,
   Jamfiles, `w/tools/ci/matrix.py` and both proposal status files. Keep the two proposal
   indices separate. Run the following steps from `w` unless specified otherwise.

## Build and check the native targets

Use Boost 1.93.0 with the project's patches and matching sources, and B2 5.6.2.
Inspect `tools/ci/actions/boost/install.sh` first. Use a dedicated absolute `PREFIX`
(such as `C:/wcp/b`) and an empty, disposable `RUNNER_TEMP` directory. The installer
recreates `boost-source` inside it. Export `RUNNER_OS` (`macOS` or `Windows`),
`RUNNER_ARCH` (`ARM64` or `X64`), `PREFIX`, `RUNNER_TEMP` and absolute paths to two
temporary files for `GITHUB_PATH` and `GITHUB_OUTPUT`. Use Bash on macOS or Git Bash
inheriting the Visual Studio development environment. If starting from scratch, run

```bash
bash tools/ci/actions/boost/install.sh install "$PREFIX"
bash tools/ci/actions/boost/install.sh configure "$PREFIX"
```

Configuration writes `.local/user-config.jam`. Add the prefix's `bin` directory to the
build shell's PATH and check `b2 --version`. Clear `CPATH`, `CPLUS_INCLUDE_PATH` and
`C_INCLUDE_PATH` for this process only. Keep MSVC's `INCLUDE` and `LIB`. Make sure
`KIT` and `REF` are set in the build shell. Capture each command, output and exit code.
Use a fresh XML path for every run. Retain all XML files, including failures.

### macOS

Run the block as a Bash script.

```bash
set -eu
python3 tools/ci/matrix.py register apple-clang
major=$(clang++ -dumpversion | cut -d. -f1)
failed=0
for mode in debug release; do
  xml="mac-$mode.xml"
  b2 -a --user-config="$PWD/.local/user-config.jam" --dump-tests \
    --build-dir="bin/mac-$mode" --out-xml="$xml" \
    "toolset=clang-$major" "variant=$mode" libs/intrusive/test libs/intrusive/example || failed=1
  python3 tools/report/report.py --lane "native=$xml" --out "bin/report-mac-$mode" || failed=1
  python3 -B "$KIT/check-native.py" "$REF" "$xml" "$mode" "clang-darwin-$major" || failed=1
done
exit "$failed"
```

### Windows

Switch back to Developer PowerShell. Set `$KIT` and `$REF` in that shell.

```powershell
$ErrorActionPreference = "Stop"
$env:PYTHONUTF8 = "1"
if (Test-Path Variable:PSNativeCommandUseErrorActionPreference) {
    $PSNativeCommandUseErrorActionPreference = $false
}
py -3 tools/ci/matrix.py register msvc-14.5
if ($LASTEXITCODE) { throw "MSVC registration failed" }
$failures = @()
foreach ($mode in "debug", "release") {
    $opts = @("-a", "--user-config=.local/user-config.jam", "--dump-tests",
        "--build-dir=bin/win-$mode", "--out-xml=win-$mode.xml",
        "toolset=msvc-14.5", "variant=$mode", "address-model=64",
        "embed-manifest-via=linker", "--abbreviate-paths",
        "libs/intrusive/test", "libs/intrusive/example")
    b2 @opts
    $buildCode = $LASTEXITCODE
    py -3 tools/report/report.py --lane "native=win-$mode.xml" --out "bin/report-win-$mode"
    $reportCode = $LASTEXITCODE
    py -3 -B "$KIT/check-native.py" "$REF" "win-$mode.xml" $mode "msvc-14.5"
    $checkCode = $LASTEXITCODE
    if ($buildCode -or $reportCode -or $checkCode) {
        $failures += "$mode (build $buildCode, report $reportCode, check $checkCode)"
    }
}
if ($failures.Count) { throw ($failures -join ", ") }
```

B2 can return zero with failing tests when XML output is enabled. Require a clean
official report and a successful inventory check for each variant. Expect **63 isolated
header compilations, 106 test runs and 31 examples**. Count compilations separately.
Verify the toolset, variant, target names and types. The Windows build abbreviates
`debug` to `dbg` and `release` to `rls`. Treat missing, duplicate or empty lanes as failures.

Run the affected libraries in separate reports. Check the Jamfiles for target names.
Start with the 13 targets in `migration.built_and_passed` in the Linux results, including
Hash and Crypto error tests in both exception modes. Exercise the changed Beast and
Codecs paths, Wire schemas, CSV, MessagePack and UBJSON mappings, and Trystero's room
and protocol targets. Record provider or SDK requirements that block individual tests.

## Check the standalone analyzer

Use the LLVM 24.0.0 development snapshot `f11cb31a3155f587beacc7903020b8e565d7b01f`.
The formatter and WASI compiler stay on WASI SDK 34. The SDK's clang-tidy 23 and a
different system binary cannot establish the new analyzer's result. The source build
requires CMake 3.31 or newer, Ninja, a configured native compiler, time and disk space.
On Windows run Git Bash inside the Visual Studio environment.

```bash
bash tools/ci/actions/clang-tidy/install.sh --source
.local/clang-tidy/bin/clang-tidy --version
cat .local/clang-tidy/.webcpp-clang-tidy
```

From `w` run `../o/organization/openspec/changes/clang-tidy-24/reference/check.py`
with native Python. Pass `.` and the absolute path to the installed clang-tidy binary,
including the `.exe` suffix on Windows. Require six PASS results across both exception
modes. Verify the two clean cases and the four intentional failures, including expected
rule and exit status. Preserve the two `explicit(false)` conversions and `static_trie` semantics.

Analyze Intrusive with the actual native compile arguments, headers and `w/.clang-tidy`.
Use `REF/analyzer.md` and `REF/controls/analyzer.py` for the inventory. Replace Linux
compiler arguments with the Xcode SDK on macOS or clang-cl mode and the Visual Studio
and Windows SDK includes on Windows. Record the MSVC builds separately from the analysis.
Compare the two exception modes for 58 test sources, 31 examples, six benchmarks and
one translation unit covering 63 headers. List the actual units analyzed. Never import
local runs into the historical records with `verify.py --import-lanes`.

When WASI, WIT, wit-bindgen, Emscripten and the other prerequisites are available, run
the full lint workflow and account for all 12 shards. The Linux evidence covers a subset.
Investigate the open `cppcoreguidelines-virtual-class-destructor` finding on `binding`
in `libs/trystero/include/webcpp/trystero/detail/connection.hpp` at line 342.
Preserve the vtable layout and all warning settings. Check whether results vary by host.

## Close the review

Use OpenSpec 1.10.0. Run `openspec validate --all --strict --no-interactive` in
`p/libraries/intrusive` and `o/organization`. From both proposal roots (`p` and `o`)
run `python3 -B tools/proposals.py check` and `python3 -B tools/proposals_test.py`,
using `py -3` on Windows. Check `git status`, `git diff --check` and `git diff --stat`
in each relevant checkout. Retain logs, SHAs, report paths and XML checksums.

Report in Portuguese by platform, compiler and variant. Count passed, failed,
blocked and unexecuted checks separately. Give the diagnostic, file, line and next
safe step for each issue. Leave submission and approval pending.

## Review revisions

These were the GitHub branch tips when the Linux run was recorded. Keep the exact SHAs
even if branch tips advance.

| Repository | Branch | Commit |
|---|---|---|
| webcpporg/webcpp | `clang-tidy-24` | [`c4995ac9700bc932903ce80138030566b1e59f41`](https://github.com/webcpporg/webcpp/commit/c4995ac9700bc932903ce80138030566b1e59f41) |
| webcpporg/proposals | `intrusive-genesis` | [`dc017a58de9e14c7946157670879b20c6fe7f2a6`](https://github.com/webcpporg/proposals/commit/dc017a58de9e14c7946157670879b20c6fe7f2a6) |
| webcpporg/proposals | `clang-tidy-24` | [`213c1e943a656ef75ad2dc1f8f7133bb0f8016ba`](https://github.com/webcpporg/proposals/commit/213c1e943a656ef75ad2dc1f8f7133bb0f8016ba) |
| webcpporg/hash | `clang-tidy-24` | [`f658e85e85b71c47925447bbba7038f2d2e5658e`](https://github.com/webcpporg/hash/commit/f658e85e85b71c47925447bbba7038f2d2e5658e) |
| webcpporg/asio | `clang-tidy-24` | [`8d9e7027e2810c9d6b1edd69fe57b52517fdbb3c`](https://github.com/webcpporg/asio/commit/8d9e7027e2810c9d6b1edd69fe57b52517fdbb3c) |
| webcpporg/beast | `clang-tidy-24` | [`6f294e15348127389ed16b36c048b03b1288010c`](https://github.com/webcpporg/beast/commit/6f294e15348127389ed16b36c048b03b1288010c) |
| webcpporg/codecs | `clang-tidy-24` | [`749fcb191161266e3891f85039155cad8505b388`](https://github.com/webcpporg/codecs/commit/749fcb191161266e3891f85039155cad8505b388) |
| webcpporg/crypto | `clang-tidy-24` | [`9a61da1654e2045997bd3ae8a6666d3a306d85ad`](https://github.com/webcpporg/crypto/commit/9a61da1654e2045997bd3ae8a6666d3a306d85ad) |
| webcpporg/data_formats | `clang-tidy-24` | [`14280f21dc3778b0874bb59e62ced2ffa455bc1f`](https://github.com/webcpporg/data_formats/commit/14280f21dc3778b0874bb59e62ced2ffa455bc1f) |
| webcpporg/document | `clang-tidy-24` | [`6a0088879c516cf988ab438f5c295a4dc9bf8166`](https://github.com/webcpporg/document/commit/6a0088879c516cf988ab438f5c295a4dc9bf8166) |
| webcpporg/idna | `clang-tidy-24` | [`582e59779d80a02d6ed11f7b63ca9403ae905c31`](https://github.com/webcpporg/idna/commit/582e59779d80a02d6ed11f7b63ca9403ae905c31) |
| webcpporg/pratt | `clang-tidy-24` | [`4ad979de063a234b38ec302f9f0a08129eba735b`](https://github.com/webcpporg/pratt/commit/4ad979de063a234b38ec302f9f0a08129eba735b) |
| webcpporg/trystero | `clang-tidy-24` | [`a71e70a615d9e46dfbb5e6cc22523e50f086777b`](https://github.com/webcpporg/trystero/commit/a71e70a615d9e46dfbb5e6cc22523e50f086777b) |
| webcpporg/webrtc | `clang-tidy-24` | [`44c9972330646acff9d4f2cd491148dd0a3b7894`](https://github.com/webcpporg/webrtc/commit/44c9972330646acff9d4f2cd491148dd0a3b7894) |
| webcpporg/wire | `clang-tidy-24` | [`6fd10945058b073150e5b8e6e97c9e5fc5347ca9`](https://github.com/webcpporg/wire/commit/6fd10945058b073150e5b8e6e97c9e5fc5347ca9) |
| webcpporg/xactor | `clang-tidy-24` | [`b57092252082ec93ad82299a230a2deba81a2482`](https://github.com/webcpporg/xactor/commit/b57092252082ec93ad82299a230a2deba81a2482) |
| webcpporg/xstate | `clang-tidy-24` | [`290e7bc8aa589ff5c07152249d9167f2cd83e3c7`](https://github.com/webcpporg/xstate/commit/290e7bc8aa589ff5c07152249d9167f2cd83e3c7) |

The superproject includes the [iterator and contract guidelines](https://github.com/webcpporg/webcpp/commit/fc36b52dc0307dc018efc6f308a0d7c8aca326e7).
