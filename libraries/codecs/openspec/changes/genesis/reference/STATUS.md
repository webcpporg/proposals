# webcpp::codecs: where the implementation stands, and what to start from

Written 2026-11-26, with the plan. Nothing is built in codecs' name yet. The owner created the
repository `webcpporg/codecs` (public, empty); the submodule `libs/codecs` is added by the plan's
preflight, from a local repository whose first commit holds the repository's files. The plan is
`plan.md`, beside this file; its execution method is subagent-driven development.

## What the implementation waits for

- **webcpp::secure merged** into its repository's `main` and the superproject's (expected on
  2026-11-26). codecs builds on its merged headers: `timing_guard`, `erase_secret`, `secret<N>`,
  `declassify`, the blocks of `secure::constant_time` and the test seams
  `WEBCPP_SECURE_TIMING_ENTERED` and `WEBCPP_SECURE_TEST_WIPE_RECORD`. The plan's preflight checks
  it before Task 1.

The owner answered Q1 (base58's ceiling, plan ruling R6) on 2026-11-26, owner decisions 25 and 26:
base58 is a template over its bound, its alphabet and its checksum, 100 bytes for
`formats::base58`; the design, the spec and the plan's Task 19 say so, and Task 19 waits for
nothing more.

## What to start from

| Source | What it gives |
| --- | --- |
| `libs/secure` at its merged `main` | The freshest skeleton of a new library (`build.jam`, `meta/`, `config.hpp`, the test rules, the messages, `test/support/` with the seam recorder, the DIT helper, the counting `operator new` and the checkers' marks), and the constant-time lane (memcheck, MemorySanitizer, dudect, its judge and drivers) that codecs copies with its names. |
| `libs/hash/include/webcpp/hash/error.hpp` | The form of an error category with a fixed identity. |
| `libs/lexical/build.jam` | How a library names `/webcpp//boost_url`. |
| `third_party/Jamfile`'s `blake3_vectors` | The form of a test-data target over an existing submodule (`bitcoin_base58_vectors`, plan Task 19). |
| `libs/trystero/include/webcpp/trystero/protocol/text.hpp`, `libs/document/include/webcpp/document/traits.hpp` | The encoders codecs replaces later (follow-ups, not this change): read only. |

## Base commits (filled by the preflight)

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/webcpp | `codecs/genesis` | `601de5c` (`origin/main` after secure's merge); `6efd821` adds the submodule |
| webcpporg/secure | (read only) | `951401a`, its merged `main` |
| webcpporg/config | (read only) | `9fb4210`, the superproject's gitlink |
| webcpporg/codecs | `codecs/genesis` | `9da1249`, its first commit, the repository's files |
