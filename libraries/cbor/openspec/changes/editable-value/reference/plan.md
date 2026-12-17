# Reference implementation plan

1. Pin the existing wire engine and the Boost.JSON comparison. Resolve typed keys, temporary lifetimes, sign and precision before storage choices.
2. Establish tests for independent copies, negative labels, UTF-8 mutation and malformed input. Introduce the optional native value family with separate wire and document kinds.
3. Build an owner from the same events as the cursor. Compare full input with single-byte fragments across the pinned acceptance corpus. Exercise deterministic output and resource limits.
4. Check cross-domain movement with PMR and an actual relocatable segment. Run the portable API with exceptions enabled and disabled. Keep Boost.Interprocess on exception-enabled native builds.
5. Add a bounded editable-tree round trip to the existing DOM fuzzer. Exercise the new API in sanitizer builds.
6. Compile and run the documented examples for every target. Compare real Chrome and Firefox builds with pure JavaScript. Keep timing, allocation and retained-memory definitions separate.
7. Reproduce the generated benchmark tables, render and check the entire page and verify both proposal validation tools. Freeze the tested files and CI integration as a reference for public review.
