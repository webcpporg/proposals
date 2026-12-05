# webcpp::crypto primitives: where the implementation stands

2026-12-05: implementation started from the merged mains below. hpke merged first, so
`error::counter_overflow` takes 22 as the design says (R12). Every file and helper the plan names
exists on these heads; the plan needed no change of substance.

## The bases

| Repository | Base |
| --- | --- |
| webcpporg/webcpp | `cb0bf50` (webcpp#65's merge) |
| webcpporg/crypto | `36d1279` (crypto#27's merge) |
| webcpporg/hash | `d7ea49c` |
| webcpporg/codecs | `85061b2` |
| webcpporg/secure | `a88fc50` |
| webcpporg/config | `9fb4210` |
| BearSSL pin | `f8a2f3d` (our fork, bits2int and check_scalar patches) |

## Rulings made while building

- **The plan is executed inline by one worker, not by a subagent per task:** the stream runs as a
  worker that may not dispatch subagents; each task still gets its own review pass and the final
  head every lane. Cost: less independence in the per-task review.
- **The NIP-44 vectors' licence (Task 1):** paulmillr/nip44 at `671a1f0` has no licence at its
  root. Its `nip44.vectors.json` is byte-identical to `javascript/test/nip44.vectors.json`, whose
  directory is under the Unlicense, so the vectors are taken as Unlicense. The checkout also holds
  GPL subtrees (`fsharp`, `haskell`); they are never compiled or redistributed: only the JSON is
  read, as test data.
