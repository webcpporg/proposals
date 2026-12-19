# Format family reference status

18 December 2026. Local draft, not proposed. `tools/family.py` generates the facade in
`source/` with the family `grammars` and the entry `ubson`. On Apple Clang 21 (Xcode SDK 27.3),
C++23 and Boost 1.93.0, with exceptions on and off: `alias_bencode`, `alias_cbor`,
`bencode_units` and the expected failure `negative_reopen_alias` pass. The other four entries
wait for their libraries' references.
