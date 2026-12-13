# Diagnostic material

These are standalone research programs. They do not implement sequential AEAD. Use
synthetic inputs only and leave assertions enabled. Some scenarios deliberately
exercise incorrect borrowing. They must never serve as application examples.

| File | What to inspect |
| --- | --- |
| [composition.cpp](composition.cpp) | Two nested Asio operations. The old view sees zero after its owner moves. A local independent of the handler preserves decimal 19. |
| [key-import.cpp](key-import.cpp) | The real AES-GCM factory. Scenario 0 borrows a movable member, 1 uses a local during initiation and 2 keeps a separate owner. Tokens 0, 1 and 2 mean callback, deferred and awaitable. Check the tag, including the unexpected ZERO in scenario 0 on WebCrypto. |
| [browser-start.cpp](browser-start.cpp) | Emscripten only. A move-only callable owns the key and forms the view inside the existing browser start step. All three tokens must produce A. Dropping a lazy operation starts no import. |
| [engine-check.cpp](engine-check.cpp) | Compile-only. A stand-in uses a hypothetical member to exercise the lookup mechanics. It has no production meaning. Define `EXPECT_REFUSAL` for the negative build, which must report that sodium has no AES-GCM. |
| [storage.cpp](storage.cpp) | Compare borrowed input, a moved local and a separate 32-byte allocation at initiation. The counting allocator measures requests made through it. The benchmark assumes successful allocation. |

## Reproduction

Use the [recorded revisions](../README.md#source-snapshots) and matching Boost headers.
The diagnostic translation units need C++20. Build outside the checkout. The following
example assumes a populated superproject, a Boost include root, a directory for output and
the project's static BearSSL archive including its crypto canary. Point `NOTES` at this
research folder in the proposals checkout. The project Jamfiles remain authoritative for
target-specific flags.

```sh
c++ -std=c++20 -O3 -pthread \
  -I"$BOOST" -I"$WEBCPP/libs/crypto/include" -I"$WEBCPP/libs/config/include" \
  -I"$WEBCPP/libs/asio/include" -I"$WEBCPP/libs/secure/include" \
  -I"$WEBCPP/libs/hash/include" -I"$WEBCPP/libs/codecs/include" \
  -I"$WEBCPP/third_party/libs/bearssl/inc" \
  -DWEBCPP_CRYPTO_HAS_BEARSSL=1 -DWEBCPP_CRYPTO_DETAIL_BEARSSL_PORTABLE=1 \
  "$NOTES/probes/key-import.cpp" "$BEARSSL_ARCHIVE" -o "$OUT/key-import"
"$OUT/key-import"
```

- Substitute `composition.cpp` or `storage.cpp` for other native checks. For the OpenSSL
  import comparison add `-DOSSL -DWEBCPP_CRYPTO_HAS_OPENSSL=1` and link `-lcrypto`.
  The compile-only probe also needs sodium headers, `SODIUM_STATIC`,
  `WEBCPP_CRYPTO_HAS_SODIUM=1` and the version header from the WebCPP build.
- For WASI use the matching P2 or P3 compiler, target libraries and Asio runtime from
  [asio/src/Jamfile](https://github.com/webcpporg/asio/blob/30d35b8/src/Jamfile).
  Link `tools/throw_exception.cpp` for builds with exceptions disabled. Use Wasmtime
  with `-S p3` for Preview 3.
- For WebCrypto, build `key-import.cpp` or `browser-start.cpp` with `em++`,
  `-O2 -fno-exceptions -DWEBCPP_CRYPTO_HAS_BROWSER=1`, `asio/src/browser_src.cpp`,
  `tools/throw_exception.cpp` and `-lembind`. Include the three `--js-library` inputs
  listed in [experiments.md](../experiments.md). Use the stack exports in
  [asio/build.jam](https://github.com/webcpporg/asio/blob/30d35b8/build.jam#L96-L114)
  and [crypto/build.jam](https://github.com/webcpporg/crypto/blob/4ba903fb/build.jam#L63-L76).
  Run once with `-sJSPI` and once with `-sASYNCIFY -sASYNCIFY_STACK_SIZE=8192`.
  The recorded runtime was Node with WebCrypto and Wasm stack switching enabled.

## Data

[results](results/) contains the two WebCrypto comparisons and the follow-up import
checks. The three timing logs use the following space-separated fields.

```text
algorithm mode round cipher_bytes deferred_bytes allocations allocated_bytes peak_live_bytes ns_per_iteration
```

`aes` is AES-256-GCM. `cha` is IETF ChaCha20-Poly1305. Modes 0, 1 and 2 are the three
storage choices in table order. Discard warm-up round -1. For timing use `-O3` and the
default `MODE=-1`, with `LOOPS=25000` on native and `LOOPS=3500` on WASI. For each
round and cipher compute `100 * (time_2 / time_1 - 1)`, then take the median across
the eleven rounds. For size, compile separate AES-only modules with `-DMODE=0`,
`-DMODE=1` and `-DMODE=2` and strip with `-Wl,--strip-all`. The archived measurements
precede source formatting. Compiler, build flags and harness shape affect these numbers.
Treat them as exploratory observations.
