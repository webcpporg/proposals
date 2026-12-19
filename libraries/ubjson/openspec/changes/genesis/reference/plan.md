# Verifying the UBJSON reference

## Task 1. Review the contract

1. Read [the proposal](../proposal.md), [D1 to D14](../design.md) and the
   [requirements U01 to U25](../specs/ubjson/spec.md). Each scenario names the
   test that checks it.
2. Compare the decisions with the checklist of the research note (no-op
   matrix, `$N`, framing, limits, non-finite values) and with the
   [specification status](source/doc/specification.adoc), which lists every
   difference from jsoncons 1.10.0.

## Task 2. Run the tests

1. Use a C++23 WebCPP superproject with Config, Wire, Codecs and Secure and an
   extracted Boost 1.93.0. Place the [reference](source/) at `libs/ubjson`.
   From the superproject root run

   ```sh
   b2 exception-handling=on,off libs/ubjson/test libs/ubjson/example
   b2 toolset=clang-wasip2 testing.launcher=wasmtime exception-handling=on,off libs/ubjson/test libs/ubjson/example
   b2 toolset=emscripten exception-handling=on,off libs/ubjson/test libs/ubjson/example
   b2 libs/ubjson/doc
   ```

2. Check the grammar (`grammar`), every split and truncation (`streaming`),
   the cursor (`cursor`), the views and their storage (`views`,
   `allocation`, native only), the encoder (`encoder`, `fuzz_encoder`) and
   the serializer (`serializer`).
3. Check the mapping (`mapping`), the bridge (`bridge`), the typed property
   suite (`property`, seed 20261219), the native differential suite
   (`differential`, seed 20261219), the fuzz smoke run (`fuzz_smoke`) and
   Codecs (`codecs`). Negative compile tests reject temporary inputs, rvalue
   documents, bool and char conversions, char members, colliding names and
   multimaps.
4. Optionally run `test/fuzz.cpp` under libFuzzer with AddressSanitizer and
   UndefinedBehaviorSanitizer.

## Task 3. Measure

Run `bench/run.sh` in release mode as [its README](source/bench/README.md)
says and compare with the recorded table; record the load of the machine.

## Task 4. After approval

Create the repository, register it in the superproject, run the lint and CI,
and add the WASIp3, MSVC and browser lanes.
