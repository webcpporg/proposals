# webcpp::crypto formats (and hash's base58-with-checksum): where the implementation stands

2026-11-30: implementation started. The stream runs hash's Tasks H1 and H2
(`libraries/hash/openspec/changes/base58-with-checksum/reference/plan.md`) first, then crypto's
Tasks 1 to 14 (`plan.md`).

## The bases

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/webcpp | `crypto/formats` | `ef5f0b7` (`origin/main` after codecs' merge) |
| webcpporg/crypto (`libs/crypto`) | `crypto/formats` | `7b2c776`, its `main` |
| webcpporg/hash (`libs/hash`) | `hash/base58-with-checksum` | `d4d0119`, its `main` |
| webcpporg/codecs | (read only) | `80d90d0`, its merged `main` |
| webcpporg/secure | (read only) | `951401a`, its merged `main` |
| webcpporg/config | (read only) | `9fb4210`, the superproject's gitlink |
| webcpporg/proposals | `crypto/formats-plan` | `e2234a1`'s parent, `origin/main` `eb2b4c7` merged in at `c210f60` |
