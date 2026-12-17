# WebCPP Bencode reference

WebCPP Bencode reads and writes the binary format used in torrent files
and Mainline DHT messages. It represents byte strings, exact decimal
integers, lists and dictionaries. A dictionary such as `d4:name3:cate`
maps the key `name` to the three bytes `cat`.

Use `views::find_view` for the encoded bytes of one top-level dictionary
field and `views::parse_view` for repeated navigation of a stable buffer.
Its index gives you the original wire bytes, including the length prefix.
Use `parse` to keep an editable document after reusing that buffer.
For a stream you can also handle events as the bytes arrive.

This header-only C++20 reference accompanies the Genesis proposal. It awaits
project review and integration.

- [Introduction with a complete program](doc/introduction.adoc) and [view and DOM measurements](doc/benchmarks.adoc)
- [Guide](doc/guide.adoc) and [16 complete programs](example/README.md)
- [Entry header](include/webcpp/bencode.hpp), [optional adapter](include/webcpp/bencode/codecs.hpp)
- [Bencode contract](../spec.md), [concepts and costs](../contracts.md), [execution record](../STATUS.md)
- [Platform reports, corpus and extended checks](../measurements/qualification/README.md)
- [External comparisons](test/external/README.md), [benchmarks](bench/README.md)

## Read a field without rebuilding it

<!-- include::example/guide.hpp[tags=core;array;readme] -->
```cpp
#include <webcpp/bencode.hpp>
#include <array>

inline int read_field() {
    namespace bc = webcpp::bencode;
    auto original = bc::as_bytes("d4:infod4:name1:xee");
    std::array<bc::views::index_record, 5> slots{};
    auto doc = bc::views::parse_view(original, slots);
    if (!doc)
        return 1;
    auto info = doc->root().at("info");
    if (!info)
        return 2;
    if (bc::as_text(info->encoded_bytes()) != "d4:name1:xe")
        return 3;

    auto encoded = bc::serialize(bc::value{});
    return encoded && bc::as_text(*encoded) == "i0e" ? 0 : 4;
}
```

To run this example, add `int main() { return read_field(); }`.

Keep the named result, slots and original bytes alive while navigating.
The extracted span alone depends only on the original input. For an owned
tree use `bc::parse`. For an input fragment use `bc::stream_parser`.
The default grammar checks a single canonical document, including end of input.

## Reproduce the native review

The following commands assume Linux, GCC, Python 3.10 or later, the
[WebCPP checkout used for this proposal](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e)
with `libs/config`, `libs/codecs` and `libs/secure` initialized, and the
Boost 1.92.0 source archive with `./bootstrap.sh` completed. Run from this
source directory and choose a new output path outside the checkouts.

```sh
export WEBCPP_ROOT=/absolute/path/to/webcpp
export BOOST_ROOT=/absolute/path/to/boost_1_92_0
export BUILD_ROOT="$(mktemp -d)/native"
python3 ../verify.py "$WEBCPP_ROOT" "$BOOST_ROOT" "$BUILD_ROOT" --jobs 4
```

The verifier checks B01-B17 bindings, tests B18 reporting, creates a build
root with symlinks, invokes the actual WebCPP b2 rules with `-a` and both
exception modes, and reads the XML with `tools/report/report.py`. See
`$BUILD_ROOT/report/bencode.html`. b2 alone cannot establish success.
Use `--exceptions on` or `--exceptions off` to narrow the run.
Each negative translation unit is a separate `webcpp.compile-fail` target.
Inspect its diagnostic when changing a constraint. Missing prerequisites
must also fail the corresponding positive builds.

For individual programs the core requires only Config and Boost headers.
To build the preceding function and its `main` entry point in `main.cpp`, run

```sh
g++ -std=c++20 -Iinclude -I"$WEBCPP_ROOT/libs/config/include" \
    -isystem "$BOOST_ROOT" main.cpp -o check-example
./check-example
```

For `codecs.hpp` provide the Codecs and Secure include directories as well.
For GCC without exceptions use `-fno-exceptions` and link the superproject's
`tools/throw_exception.cpp` as the b2 rules do.

## Additional checks

The [feature file](test/acceptance/bencode.feature) documents the Given,
When and Then steps. [trace.py](../trace.py) checks their correspondence
and records which C++ cases implement their assertions. A Cucumber runtime
is unnecessary. The independent property generator uses seed 0xbed1.
The repeatable smoke driver executes the fuzzer entry on seven fixed seeds
and 2,800 seeded mutations. The same entry accepts a libFuzzer harness.

```sh
g++ -std=c++20 -Iinclude -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
    -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all \
    -no-pie test/fuzz.cpp test/fuzz_smoke.cpp -o smoke
./smoke
clang++ -std=c++20 -Iinclude -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
    -fsanitize=fuzzer,address,undefined -O1 test/fuzz.cpp -o bencode-fuzz
./bencode-fuzz -max_len=65536 -runs=10000
```

The second command pair requires a native Clang with libFuzzer installed.
Read [STATUS](../STATUS.md) for what was actually run. Test helpers,
external comparison packages and benchmark code are outside the library.
The library source is under the [Boost Software License 1.0](LICENSE_1_0.txt).
