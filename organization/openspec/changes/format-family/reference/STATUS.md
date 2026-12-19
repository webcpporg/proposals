# Format family reference status

19 December 2026. Local draft, not proposed. `tools/family.py` generates the facade in
`source/` with the family `data_formats` and the entry `ubjson`, both the owner's choices of
2026-12-19. On
Apple Clang 21 (Xcode SDK 27.3), C++23 and Boost 1.93.0, with exceptions on and off, all eight
registrations pass: `alias_bencode`, `alias_cbor`, `alias_message_pack`, `alias_bson`,
`alias_ubjson`, `alias_csv` (each also checks that no other format's configuration header was
included), `bencode_units` (a specialization through the alias, two translation units) and the
expected failure `negative_reopen_alias`. The libraries were the local references of the Wire
work units.
