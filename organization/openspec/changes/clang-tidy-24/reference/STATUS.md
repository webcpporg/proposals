# Standalone clang-tidy review

Draft, 2027-01-02. No acceptance, release or project-wide lint verdict is
claimed. Checked tasks describe the candidate. Review and integration remain open. The probe is an independent way to reproduce TIDY-008 through
TIDY-010 with the shared configuration.

## Reproduce the probe

Set `WEBROOT` to a WebCPP checkout and `TIDY` to the executable to test.
From this directory run the following command.

```sh
python3 -B check.py "$WEBROOT" "$TIDY"
```

The driver uses the checkout's `.clang-tidy` with C++23, `-Wall`, `-Wextra`
and `-Werror`. It checks the exit status and the rule behind each expected
diagnostic. It requires six passes. A bad option, missing include, crash,
unexpected warning or unrelated diagnostic cannot pass a negative test.

| Input | Expected result in each exception mode |
| --- | --- |
| [probe.cpp](probe.cpp) | Success |
| `IMPLICIT_CONVERSION` defined | Error from `misc-explicit-constructor` |
| `EXTRA_PARENTHESES` defined | Error from `readability-redundant-parentheses` |

## Recorded runs

- Linux x86-64, WASI SDK 34 clang-tidy 23.1.0. The ordinary probe with
  exceptions enabled failed with one conversion finding and two synthetic
  parentheses findings. The driver stopped on this unexpected failure.
- Linux x86-64, Ubuntu LLVM 24.0.0 development packages for Noble, revision
  `f11cb31a3155f587beacc7903020b8e565d7b01f`. Both clean runs and all
  four rejection checks passed. The SHA-256 of the extracted executable
  was `5445739e1aa0d5bbbceb1baa86eb8bd03543dbbc9ef797ddeb5ad0d233cfdabd`.
  This identifies the tested executable, independent of the installer's
  per-package archive checks.
- The configuration used for this comparison had SHA-256
  `f6ba9b1d72f3c7e04b2aae169be0f48274e99be39ba5293ed9983536fa72cd44`.

## Candidate integration checks

The Linux x86-64 installer passed clean and cached installations and
rejected a corrupt package. The arm64 package hashes were verified without
running an arm64 executable. The lint integration checked the LLVM major,
the two corrected rules, a clean fixture, explicit WASI sysroots, a WASI-only
program, Emscripten JavaScript exceptions, Boost.Unordered and native
sanitizer headers. The shared workflow passed actionlint 1.7.12.
The source installation path still needs a real native build on macOS
and Windows. An isolated probe does not establish a project-wide verdict.

## How to resume

Use [the task list](../tasks.md) to track installer checks, mixed-target
database tests and the full shared workflow. For the local lint command
pass the SDK formatter with `--clang-format` and the independent analyser
with `--clang-tidy`. New diagnostics in a library need their own triage.
Record macOS and Windows results on those hosts.
