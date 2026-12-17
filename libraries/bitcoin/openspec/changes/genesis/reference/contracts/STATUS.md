# C++20 type-contract reference prototype

Status: **partial compile-only prototype**, not the production `webcpp::bitcoin` library.

The code is intentionally isolated in `webcpp::bitcoin::reference`. All files use the Boost Software License 1.0; see `LICENSE_1_0.txt`.

## Scope

This prototype explores nominal domain types, named C++20 constraints, compile-time numeric bounds, and constructor access control. It uses only the C++ standard library so the contract checks can run without Boost or Bitcoin Core installed.

The future production specification requires the project's real `boost::system::result<T>` error model. This prototype does not implement a substitute `result`, does not declare a fake Boost type, and does not claim source or ABI compatibility with libbitcoinkernel.

The synthetic backend identifiers only model capability relations. They are not working backend adapters. Object classes are intentionally nonconstructible markers and contain no kernel handles. The private checked-evidence constructor is declared but has no definition. All `accept_*` functions are declarations without definitions; they exist solely to test overload availability and must not be linked or executed.

The only implemented value behavior is nominal storage of 32-byte digests and a constant-only, range-checked money factory. No Bitcoin parser, serializer, signature verification, script interpreter, consensus check, chainstate, storage, or networking implementation is included.

## Run

```sh
python3 run_contract_checks.py --compiler g++
```

The runner uses `-std=c++20 -fsyntax-only`, writes diagnostics under `diagnostics/`, and produces `verification_report.json`. It first compiles a positive control. Each negative translation unit must then fail with the named constraint or stable assertion identifier associated with that test. An unrelated compilation failure does not count as success.

This runner uses a GCC-specific diagnostic option and English GCC diagnostics. The recorded verification applies to the compiler named in the report. It makes no claim about Clang or MSVC support or exact cross-compiler wording.

## Recorded verification

Executed with **g++ (Debian 14.2.0-19) 14.2.0**, C++20, and syntax-only compilation. The positive control compiled successfully and all **12 negative translation units** were rejected for the expected constraint or assertion: **13/13 contract cases passed**. The money negative case checks both the lower and upper bound. The positive control also contains dependent `requires` checks, nominal conversion checks, and boundary-value assertions.

`verification_report.json` records the exit codes and required diagnostic tokens. Compiler diagnostics are preserved under `diagnostics/`. The runner sets the diagnostic locale to `C` for reproducibility. None of this verification links or executes a Bitcoin backend.

## Contract cases

| Case | Expected boundary |
| --- | --- |
| Positive control | Valid nominal combinations are available; invalid operations are also unavailable inside dependent `requires` expressions. |
| 01 | A `txid` cannot satisfy the `block_hash_type` contract. |
| 02 | A block and parameters with different synthetic backend families cannot be combined. |
| 03 | A parsed transaction cannot satisfy the checked-transaction contract. |
| 04 | A caller cannot directly invoke the checked-evidence constructor. |
| 05 | A mainnet chainstate marker cannot use regtest parameters. |
| 06 | Negative and over-limit money constants fail with distinct assertion identifiers. |
| 07 | A 79-byte static span cannot satisfy the 80-byte header extent contract. |
| 08 | A backend without the declared script capability cannot use the script-verification acceptance probe. |
| 09 | A `script_sig` cannot satisfy the nominal `script_pubkey` contract. |
| 10 | An integer cannot satisfy the nominal `money` contract. |
| 11 | Explicit backend diagnosis identifies an unknown backend with a stable assertion identifier. |
| 12 | A caller-defined type with copied aliases does not become checked evidence. |

The positive control also checks that raw block and transaction marker types have no network association. The same raw block marker can be supplied with either mainnet or regtest parameter markers without asserting that the block passes either network's consensus rules.

## What the checks do not establish

- They do not establish consensus validity, parsing correctness, actual backend capability, or semantic correctness of any backend implementation.
- They do not establish that dynamic money values or dynamic byte spans are valid; those require production runtime factories.
- They do not establish ownership, lifetime, synchronization, or safe use after move.
- A matching backend type does not establish identity of a backend instance.
- A matching network tag does not establish equality of runtime parameters, including custom Signet challenges.
- A named checked type only controls public construction paths. It is not a security boundary against undefined behavior or unsupported modifications or specializations in implementation namespaces.
- They do not establish the freshness of a chainstate observation or protect against reorganizations and check/use races.
- They do not prove that an id commits to every relevant byte: txid excludes witness and block hash identifies the header.
- They do not establish that caller-provided previous outputs come from an authoritative UTXO set.
- No proof object is actually minted in this prototype. A production transition must perform the backend operation, preserve the exact immutable representation and verification parameters, and return the project's real error/result type.

## Diagnostic design

Named concepts constrain the actual function signatures. No unconstrained fallback overload hides a `static_assert` in its body. This matters because `requires` expressions must observe the unavailability of an invalid operation without instantiating a function body.

`diagnose_backend<backend>()` is a separate, explicitly invoked diagnostic helper. It complements constraints and is not used to make unsupported operations appear callable.

The prototype deliberately does not define a runtime `verify`, `parse`, or `process_block` implementation. Successful syntax checking of an acceptance probe has no runtime interpretation.
