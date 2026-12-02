# webcpp::codecs one-verb (and crypto's one-verb): where the implementation stands

2026-12-02: started. codecs' Tasks 1 to 6, crypto's Tasks C1 to C4
(`libraries/crypto/openspec/changes/one-verb/reference/plan.md`), then codecs' Tasks 7 (the
superproject) and 8 (the delivery). crypto's change keeps a short status pointing here.

## The bases

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/webcpp | `one-verb` | `b248bdc`, its `main` (crypto's formats merged, webcpp#62) |
| webcpporg/codecs (`libs/codecs`) | `codecs/one-verb` | `80d90d0`, its `main` |
| webcpporg/crypto (`libs/crypto`) | `crypto/one-verb` | `6052c7c`, its `main` (crypto#20) |
| webcpporg/hash (`libs/hash`) | (read only) | `33b8f9e`, its `main` |
| webcpporg/secure (`libs/secure`) | (read only) | `951401a`, its `main` |
| webcpporg/config (`libs/config`) | (read only) | `9fb4210`, the superproject's gitlink |
| webcpporg/proposals | `codecs/one-verb` | `6e4e94d` (the plan's commits on `b9f0233`, `origin/main`) |

OpenSpec 1.10.0 (`openspec validate --all --strict --no-interactive`): `libraries/codecs` 2
passed, `libraries/crypto` 10 passed, on `6e4e94d`.

## Names as built

(Recorded by the preflight: a name of the plans that differs from the merged code.)
