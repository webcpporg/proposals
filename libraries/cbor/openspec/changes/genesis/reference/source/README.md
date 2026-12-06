# webcpp::cbor

Native header-only C++20 CBOR with explicit storage, owned diagnostics, borrowed views, event parsing and optional codecs/DOM integration.

This reference tree is under development. Only the capabilities listed as verified in the enclosing reference/STATUS.md are implemented and measured.

Place this tree at libs/cbor in the webcpp superproject. Run `b2 -a libs/cbor/test` for its registered tests. During development, `python3 tools/verify.py --webcpp <superproject> all` compiles the actual tests directly; add `--no-exceptions` or `--sanitize` for those native variants.

The final library guide is published at https://webcpp.org/cbor.html. The approved API contract and execution plan are preserved beside this source tree.

Distributed under the Boost Software License, Version 1.0. See LICENSE_1_0.txt.
