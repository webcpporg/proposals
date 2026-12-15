# Reference status

## Implementation in WebCpp 0.1.0

On 2026-12-15, [WebCpp](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e)
recorded [hash at `719948c9`](https://github.com/webcpporg/hash/tree/719948c9bf46577109b818af68e6156d67597b99).
CI passed on [the library's main branch](https://github.com/webcpporg/hash/actions/runs/49465558455)
and [the superproject's main branch](https://github.com/webcpporg/webcpp/actions/runs/49465602917).
The native provider builds ran on Linux x86-64 and macOS arm64. On macOS arm64, the
19 upstream crypto and hash tests passed with Core 31.1. The link checks covered both
standalone and kernel-owned static builds.

## Pull request checks

The [implementation](https://github.com/webcpporg/hash/pull/23) at
[`719948c9bf46577109b818af68e6156d67597b99`](https://github.com/webcpporg/hash/commit/719948c9bf46577109b818af68e6156d67597b99) passed
[the library checks](https://github.com/webcpporg/hash/actions/runs/49349176529) and
[the integrated checks](https://github.com/webcpporg/webcpp/actions/runs/49349183856)
in [webcpp#81](https://github.com/webcpporg/webcpp/pull/81). These are pull request results.
The build uses the existing Core 31.1 pin and supports a static provider on native macOS
and Linux. Core 32.1 and the shared provider remain reference experiments.

## Original reference

2026-12-14. At the time of the reference tests, the proposal was a draft. The [reference implementation](source/) and
[tests](source/test.cpp) run against the real WebCpp headers and locally built Bitcoin Core
archives. No code had been installed in WebCpp Hash or the superproject. No public API had
shipped. The [task list](../tasks.md) tracks production work after acceptance.

## Local evidence

The host was an arm64 Apple M5 Max with Apple Clang 21, C++20, B2 5.5.3 and Boost 1.92.
The reference used these existing WebCpp submodule revisions.

| Module | Commit |
| --- | --- |
| Hash | `2663d29e081ac60644d50aad434e2d456d5e2aa1` |
| Secure | `92de982fdf03f8f15f50ed753b07f0aee9392cc7` |
| Config | `9fb4210bdd9099d0f825732daf9b34afa9f5e6e8` |
| Bitcoin Core 31.1 | `9be056a8a72b624dae9623b2f7bded92c2a21c91` |

The additional [Core 32.1 source archive](https://bitcoincore.org/bin/bitcoin-core-32.1/)
matched the [published checksum](https://bitcoincore.org/bin/bitcoin-core-32.1/SHA256SUMS)
`a5f2f61e32cf7f790641c9ec306a3c88ca7b5a556946956b1f35ffd7e27813f9`. The repository pin stays
at 31.1.

| Test | Core 31.1 | Core 32.1 |
| --- | --- | --- |
| Standalone Hash with static crypto archive | Pass | Pass |
| Hash with static kernel | Pass | Pass |
| One combined shared provider and a separate client | Pass | Pass |
| Eight concurrent SHA-256 callers per program | Pass | Pass |
| Link maps, shared exports, unused engines stripped from the SHA-256-only executable | Pass | Pass |
| Missing-target diagnostic and ctaes symbol coexistence with the static kernel | Pass | Pass |
| Timing guard entry and WebCpp-owned buffer wipe checks | Pass | Pass |
| Standalone MuHash3072, snapshots and partition arithmetic | Pass | Pass |
| Consumer without exceptions or RTTI | Pass | Pass |
| AddressSanitizer and UndefinedBehaviorSanitizer on the reference code | Pass | Pass |

Each of the three link profiles ran 15 digest known answers and 10,245 differential cases
across five algorithms, including unaligned spans, moves and fragmented updates. The [keyed
tests](source/keyed_test.cpp) checked [RFC 4231](https://www.rfc-editor.org/rfc/rfc4231)
case 1 and accepted HMAC prefixes, SipHash message lengths 0 through 257, [RFC 5869](https://www.rfc-editor.org/rfc/rfc5869)
case A.1, both HKDF families through 255 blocks, guard failures and 32,769-byte fragmented info.
The same inputs are reused across builds. These counts describe cases per run.

The standalone adapter selects SHA dispatch on first use. The kernel initializes its context
before main in the combined cases. The map checks found one copy of every selected crypto
object and no Core AES translation unit. A separate static link kept the AES256_init symbol
from the standalone ctaes object and verified a single definition. This checks symbol ownership,
without exercising WebCpp Crypto encryption. The [guard program](source/guard_test.cpp) uses Hash's
test hooks in a separate process. It checks MAC calls and combined HKDF with both input forms.
It observes zeroed adapter storage and entry into guards, without measuring timing leakage or
upstream stack erasure. The consumer-only no-exception profile links an exception-enabled
bridge. The sanitizer run linked normal release Core objects.

The [MuHash3072 program](source/muhash3072_test.cpp) checks three raw results,
negative contributions, repeated elements, snapshots, self-combination and `std::reduce`.
The combined provider fixture also exercises this type in the same process as Crypto, Bitcoin
Merkle reduction, BIP 324 and the kernel. The Hash-only shared library exports its eight
original tables. The combined experiment additionally exports the WebCpp consumer methods.

## Reproduce on macOS arm64

Use a populated WebCpp checkout with the revisions above. Set `CORE_SOURCE` to its Bitcoin
submodule or to the separate 32.1 source tree for a second run. Run these commands in
`reference/source` with CMake, Ninja, Boost 1.92 and B2 available.

```bash
set -eu
export WEBCPP_ROOT=/absolute/path/to/webcpp
export CORE_SOURCE="$WEBCPP_ROOT/third_party/libs/bitcoin"
export BOOST_INCLUDE=/opt/homebrew/opt/boost/include
out=$(mktemp -d)
cmake -S "$CORE_SOURCE" -B "$out/build" -G Ninja \
    -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE=-O2 -DCMAKE_C_FLAGS_RELEASE=-O2 \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_KERNEL_LIB=ON -DBUILD_KERNEL_TEST=OFF \
    -DBUILD_TESTS=OFF -DBUILD_DAEMON=OFF -DBUILD_CLI=OFF -DBUILD_TX=OFF \
    -DBUILD_UTIL=OFF -DENABLE_WALLET=OFF -DENABLE_IPC=OFF -DBUILD_GUI=OFF \
    -DBUILD_FUZZ_BINARY=OFF -DBUILD_BENCH=OFF
cmake --build "$out/build" --target bitcoin_crypto bitcoinkernel --parallel 8
export CORE_CRYPTO_ARCHIVE="$out/build/lib/libbitcoin_crypto.a"
export KERNEL_ARCHIVE="$out/build/lib/libbitcoinkernel.a"
EXTRA_CHECKS=1 bash run.sh
```

The [runner](source/run.sh) prints a temporary output directory. It requires both archives to
exercise all configurations. The standalone executable links only the crypto archive. The
fixture's [third-party Jamfile](source/third_party/Jamfile) consumes those archives, and its
[Jamroot](source/Jamroot) models ownership selection. The shared profile uses a temporary
loader path and Mach-O-specific symbol inspection.

## Release considerations

The provider is opt-in. WebCpp wipes its own state, but Core 31.1 leaves temporary HMAC
arrays outside the adapter's control. Review [D5](../design.md#d5-hkdf-and-sensitive-data)
before promoting keyed support or changing the pin. The [inventory](inventory.md)
records the algorithms evaluated for this implementation.
