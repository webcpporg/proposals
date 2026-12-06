# Dependency integration

Apply 0001-codecs-operation-entry.patch to webcpporg/codecs at base commit 8535c31c9dc5456b5166b2a3738e1c7d752379d0. The verified patched commit is 61a89e925963caca43cde2cd448eed6bdf305497.

The patch adds the generic noexcept operation_entry hook at public encode/decode boundaries and forwards it through compositions. Exact composed size queries use an optional encode_for_size intermediate write so a size query cannot publish a native conversion diagnostic. Existing codecs retain their behavior when the optional operation is absent.

Verified natively with exceptions on/off: operation_entry, sizes, default_result, typed_decode, value_codec, value_formats, tokens, over, secret_operation and noexcept; plus CBOR bridge tests with ASan/UBSan. No remote branch or release is created.
