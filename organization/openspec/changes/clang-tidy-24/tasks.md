## 1. Regression controls

- [x] 1.1 Reproduce both incorrect diagnostics on the SDK analyser with the [reference probe](reference/probe.cpp).
- [x] 1.2 Add failing tests for a wrong version, either missing fix and loss of either real diagnostic.
- [x] 1.3 Add tests with the analyser and SDK in different directories, checking native, WASIp2, WASIp3 and Emscripten commands.

## 2. Tool selection

- [x] 2.1 Pin the Linux packages, verify their SHA-256 values and test refusal of mismatched content.
- [ ] 2.2 Build clang-tidy from the matching revision on hosts without those packages.
- [x] 2.3 Locate clang++ from the formatter, retain separate sysroots and test exception-enabled and exception-disabled commands.
- [x] 2.4 Select the analyser in every lint shard and the tools job, and update local setup and reproduction instructions.

## 3. Verification and review

- [ ] 3.1 Check the workflow with actionlint and run the lint integration and tool tests.
- [ ] 3.2 Run the shared lint for all libraries. Record failures separately from probe results.
- [ ] 3.3 Rehearse local builds on macOS and Windows, recording versions and execution counts.
- [ ] 3.4 Validate the OpenSpec delta, regenerated proposal index and proposal checks. Submit evidence for maintainer review.
