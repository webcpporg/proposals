# Direct decoding qualification

Implementation branch [wire/decode-into](https://github.com/webcpporg/codecs/tree/wire/decode-into).
The base is Codecs 9b98b9f1f0c97661f8cf8ff72c9808b5ec97cc3b at superproject
16a373ab9ceb012fd4167529ba007802ad18da2e, C++23 and Boost 1.93.0.

The new test failed to compile on the base because the public operation was absent.
The working implementation passed the targeted Apple Clang test with exceptions on
and off, including a non-movable PMR target, text input, configuration precedence,
a bounded input refusal, partial output and recovery. These runs do not qualify the
six adapters. The full matrix, documentation and release measurements are pending.
