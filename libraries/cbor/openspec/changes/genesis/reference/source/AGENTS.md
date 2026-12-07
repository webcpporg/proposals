# Working on cbor

Read the superproject's [AGENTS.md](../../AGENTS.md) and [CODING-GUIDELINES.md](../../CODING-GUIDELINES.md). This is an own, header-only C++20 implementation, not a port or a backend wrapper.

- Keep all view types and factories in webcpp::cbor::views and adapters in webcpp::cbor::adapters.
- Keep core headers free of codecs and DOM dependencies.
- Never introduce recursion, hidden allocation or borrowed diagnostic metadata into bounded core paths.
- Test lazy error timing separately from complete validation and strict materialization.
- Preserve exact raw float bits and physical source offsets.
- Follow the approved reference specification; do not silently narrow its acceptance scope.
