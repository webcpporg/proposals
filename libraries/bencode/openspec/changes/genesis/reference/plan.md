# Verifying the Bencode reference

## Task 1. Review the public contract

1. Compare [D1 to D9](../design.md) with the [umbrella header](source/include/webcpp/bencode.hpp).
   Confirm that raw handlers receive keys in wire order. Only strict consumers and the writer
   check key order. Application types own all edits.
2. Run `python3 -B trace.py` here. It checks all 21 requirement scenarios against
   [the feature](source/test/bencode.feature), resolves each executable in the
   [test Jamfile](source/test/Jamfile), checks example registrations and runs
   [the reporting tests](matrix_test.py). Execution of the C++ cases is separate.

## Task 2. Run the tests

1. Use a C++23 WebCPP superproject with Config, Secure and Codecs, the Wire source
   directory and an extracted Boost 1.93.0 release including B2. Point WEBCPP, WIRE and
   BOOST to their absolute paths. From this directory, choose a new directory for the
   isolated native build.

   ```sh
   python3 -B verify.py "$WEBCPP" "$BOOST" /tmp/webcpp-bencode-build --wire "$WIRE" --jobs 2
   ```

   Check numeric conversion, all partitions of the small event fixtures, truncations,
   failure and reset. The [allocation test](source/test/allocation.cpp) isolates calls
   to replaceable C++ allocation functions on one thread after the input and index exist.
2. Check the strict grammar, inspection warnings, original offsets and budget boundaries.
   [Protocol fixtures](source/test/interop.cpp) cover BEPs 3, 5, 9, 44 and 52. The
   [fuzz entry](source/test/fuzz.cpp) is also linked into a deterministic mutation run.
   The [forwarding fuzz entry](source/test/fuzz_forward.cpp) runs the same way over
   generated generic event sequences into the encoder.
3. Check the [application adapters](source/test/adapters.cpp) against independent bytes,
   a multi-index destination and bounded output. Verify Codecs size and write parity.
   Exercise [automatic mapping](source/test/mapping.cpp) at every input split
   and with one-byte serializer reads. Compare nested records, dynamic binary
   keys and renamed fields against independent wire bytes. Reject schema
   collisions at compile time. Verify the same overflow, insertion and field
   checks during projection and direct reading. Run the
   [manifest example](source/example/mapping.cpp) in both exception modes.
   B2 compiles headers in isolation and requires each negative example to fail compilation.

## Task 3. Qualify a revision

1. In a configured WebCPP tree with this [source](source/) under libs/bencode, run
   `b2 -a --dump-tests --out-xml=native.xml exception-handling=on,off libs/bencode/test libs/bencode/example`.
   Repeat with each configured toolset. Record each compiler in its own report.
   `python3 -B matrix.py "$WEBCPP" --lane native native.xml` marks incomplete configurations
   unverified. A targeted cross-platform check alone cannot qualify a complete lane.
2. Run the [benchmark procedure](source/bench/README.md) on an idle host, retaining raw
   batches and the compiler and input metadata. Keep output generation separate from
   borrowed parsing. Browser testing uses the [browser runner](source/tools/browser.py)
   on every portable Emscripten runtime test and example. Follow the
   [browser procedure](qualification/web/README.md) for separate, optimized timings.
   Verify the archive with `python3 -B qualification/web/driver/report.py`.
   Generate the interactive comparison with
   `python3 -B qualification/dashboard/chart.py /tmp/bencode.html` and check it with
   `CHROMIUM="$CHROME" python3 -B qualification/dashboard/verify.py /tmp/bencode.html`.
3. Run `python3 -B qualification/views/measurements.py check` to recompute the view
   benchmark chapter from archived measurements. Follow the [comparison procedure](qualification/views/experiments/README.md)
   to collect a new run or verify the reader policies without timing. Run the
   [cross-platform replay](qualification/workloads/README.md) to compare
   complete view traces at `-O3` across native and Wasm builds.
4. Run `b2 libs/bencode/doc` with the WebCPP documentation toolchain. Check the seven
   example transcripts, guide and MrDocs reference. Publish only after maintainer acceptance
   and independent CI verification. [Historical measurements](baseline/measurements/)
   have different ownership and validation profiles.

## Local tools

Use `-a` with `--dump-tests` and `--out-xml` to include checks that would
otherwise be cached. Use GCC for the isolated `verify.py` driver. An explicitly
forced-off configuration test is counted only in the off row. The allocation
probe applies only to native builds. A second compiler needs a separate XML
and a separate report.

The optional offline source tour requires Python 3 and Pygments. Generate it with
`python3 -B source/tools/header_guide.py /tmp/headers.html`. It fails if any
header in the include tree lacks a chapter. The manual is independent of this tour.

On Linux, run `bash qualification/sanitize.sh "$(mktemp -d)"` with WEBCPP and
BOOST exported. GCC checks eight programs and a seeded record generator under
AddressSanitizer, leak detection and UndefinedBehaviorSanitizer.

For a browser run, install Python Playwright, Chrome for Testing and Playwright Firefox. In an
Emscripten build with both exception settings, let BUILD point at the isolated
superproject root. Supply the same em++ used by B2 when the Node.js build uses
NODERAWFS. The script relinks the existing C++ objects with web settings and
records hashes and per-browser results.

```sh
python3 -B source/tools/browser.py "$BUILD/bin/libs/bencode/test/all.test" \
    --suite "$BUILD/results.xml" --chromium "$CHROME" --firefox "$FIREFOX" \
    --emxx "$(command -v em++)" --web-dir "$BUILD/web" --output "$BUILD/browser.json"
```

Point CHROME and FIREFOX at the respective executables. Use the XML produced
with `--dump-tests --out-xml=results.xml` in this build. The browser runner
checks program exits and example transcripts for both exception settings.
Omitting `--suite` selects only the integration program. Compile checks and
the native allocation test have no browser executable.
