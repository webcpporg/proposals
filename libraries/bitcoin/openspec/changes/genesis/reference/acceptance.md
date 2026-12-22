# Acceptance evidence

Each row corresponds to one scenario in specs/bitcoin/spec.md. A is source/test/acceptance.cpp,
C is source/test/contracts.cpp, U is source/test/unit.cpp, P is reference_tests.py.
The check column names the observation. A document check is a review obligation.
The policy and configuration tests do not imply a build of an unavailable target.

| Scenario | Check | Evidence type |
|---|---|---|
| Independent value headers | verify.sh isolated headers and U with no kernel search path | Compile and run |
| Identifier and index confusion | C can_lookup, can_index, U convertibility | Compile |
| Negative decoded amount | A transactions, negative vector, raw signed output and money refinement | Native |
| Invalid constant | P both range limits and valid control | Compile rejection |
| Wrong header size | C fixed array, P deleted function, A dynamic 81 | Compile and native |
| Trailing or normalized input | A transactions, simple with one trailing byte | Native |
| Released visible parent | A lifetime, output and transaction escape parent scope | Native |
| Retention does not own a raw resource reference | A lifetime compares the actual allocator with the caller pool, doc/bitcoin.adoc gives scope | Native and review |
| Equal identifier with different bytes | A w1/w2 and changed block body under one header | Native |
| Forged structural marker | C forged and private constructor, P constructor refusal | Compile |
| Successful operation with rejected data | A duplicate inputs compared to direct C validation state | Differential |
| Missing operation in generic code | C can_prepare with kernel and void | Compile |
| Optional newer native getters | U unsupported wtxid, capability queries | Compile |
| Incompatible runtime flags | A unknown bits and witness without P2SH, C permitted | Both |
| Correct count with wrong association | A prepare before replacing the outpoint | Native |
| Mixing transaction and cache | C can_mix and A verify index 1 on a one-input fixture | Both |
| Different custom Signets | A signets, shared genesis and rejected foreign evidence | Native |
| Two regtest databases | A chains, cross-instance and post-restart reads | Native |
| Undetermined block-read failure | A chains, indexed header without stored body | Native |
| Side-chain or unsuccessful submission | A chains, equal-work side branch and repeated block | Native |
| Reorganization between observation and action | A chains and atomic_follow_up with two threads | Native |
| First undo entry | A chains, coinbase at 1 spent at 101, index zero refused | Native |
| Reorganization delivers several block events | A chains, disconnect old tip and connect new tip | Native |
| Overflow during shutdown | A fills queue, checks receipt, closes manager and drains retained queue | Native, no promise of a native callback at a specific instant |
| Unknown previous mock time | P opt-in, A explicit set and reset, no restoration API | Native and API review |
| Facade built without exceptions | verify.sh separate application flags and build_kernel.sh separate Core flags | Build and run |
| Well-typed but structurally rejected draft | A materialize_fixed positive bytes and dynamic duplicate | Native |
| Logging API changes upstream | P changes the logging signature in a temporary header | Build rejection |
| Wrong kernel archive | P changes the ELF while preserving its exports and verifies mismatch | Build rejection |
| Portable types without a portable kernel | U and isolated headers with no library, P umbrella boundary | Host-only build, no WASM result |
| False compile-fail success | P deliberate missing header versus intended static assertion | Harness fault injection |
| Draft with reference checks | P checks the snapshot status and uncommitted task list | Document control |
