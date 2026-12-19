# Verifying the BSON reference

## Task 1. Review the public contract

1. Compare [D1 to D13](../design.md) with the [umbrella header](source/include/webcpp/bson.hpp)
   and the [requirements](../specs/bson/spec.md). Each scenario names the test that checks it.
2. Read [the guide](source/doc/guide.adoc) and its pages: the error table, the capability matrix,
   the specification checklist and the decisions.

## Task 2. Run the tests and examples

1. Use a C++23 WebCPP superproject with Config, Wire, Codecs and Secure and an extracted Boost
   1.93.0 release including B2, with this reference at `libs/bson`. From the superproject root:

   ```sh
   b2 exception-handling=on,off libs/bson/test libs/bson/example
   ```

2. Repeat with `toolset=` set to a Linux GCC 14 and a Clang 18, and with the `wasip2`, `wasip3` and
   `emscripten` toolsets of the superproject. The allocation and corpus tests run natively only.
3. Optional oracle: point `WEBCPP_BSON_CORPUS` at the `source/bson-corpus/tests` directory of
   mongodb/specifications at commit `49d9ac24315a5d4b3d0ab367bdc42b4374dd5e6d` and run the test
   `corpus`. Expect 731 valid cases, 4 degenerate, 11 converted and 75 decode errors, all agreeing
   between the parser, the cursor and the views. Never copy the corpus into the tree: it is
   CC BY-NC-SA 3.0 US.

## Task 3. Check the mapping

1. The test `mapping` checks the shared `file_entry` and `manifest` through parse_into, the
   streaming typed parser, the generic cursor path, views with project and serialize, with exact
   bytes, closed records, integer ranges, text and bytes, native leaves, a Boost.Container vector
   and a Boost.MultiIndex destination.
2. The tests `serializer`, `bridge`, `property` and `codecs` check the pull serializer, the event
   writer, random values with the recorded seed and the Codecs adapter.

## Task 4. Measure

1. Run [the benchmark](source/bench/README.md) in release mode on an idle machine and compare
   with the recorded results. Never measure debug builds.

## Task 5. Documentation

1. Build `libs/bson/doc` with MrDocs available; every public declaration has a doc comment and
   every example appears with its transcript.
