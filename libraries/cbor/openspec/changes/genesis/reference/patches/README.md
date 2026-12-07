# Dependency integration

Apply 0001-codecs-operation-entry.patch to webcpporg/codecs at base commit 8535c31c9dc5456b5166b2a3738e1c7d752379d0. The verified patched commit is 4dcb548cfd7f4f569b798695ccd2dc794f4427ae.

The patch adds the generic noexcept operation_entry hook at public encode/decode boundaries and forwards it through compositions. Exact composed size queries use an optional encode_for_size intermediate write so a size query cannot publish a native conversion diagnostic. Existing codecs retain their behavior when the optional operation is absent.

Verified natively with exceptions on/off: operation_entry, sizes, default_result, typed_decode, value_codec, value_formats, tokens, over, secret_operation and noexcept; plus CBOR bridge tests with ASan/UBSan. No remote branch or release is created.

Apply 0002-build-compile-diagnostic-alone.patch to webcpporg/webcpp at base 2ba5116d2d6827b0afbb383bca14ea73fa77fdc7. The isolated reference uses secure at 44b15570ef99b0584d5237ff481dbfb1d29299b8; its diagnostic tests require the optional fifth argument alone. The patch preserves existing calls and passes only the note-ignore mode when alone is selected. This enables the required whole-tree lint database to load those tests. The application core does not depend on this build change.

The same superproject patch registers the Bitcoin Core base58 test-data target required by the pinned codecs suite. Place Bitcoin Core at third_party/libs/bitcoin at commit 9be056a8a72b624dae9623b2f7bded92c2a21c91. The declaration is copied from the corresponding one-verb superproject integration; no Bitcoin code is linked. Whole-tree lint also needs the baseline nativejson-benchmark and OpenSSL submodules checked out, as the superproject documents.

The superproject patch also preserves native compiler runtime-header discovery when the pinned WASI clang-tidy analyzes host commands. Its native resource directory is searched with -idirafter, after the analyzer builtins; WASI commands receive no host fallback. The public lint regression first failed on sanitizer/msan_interface.h, then passed alongside the clean-tree and WASI-only cases. The OpenSSL fixture base is 45e844fa2a14ec92d146bd8f5778ac130b6625fb.
