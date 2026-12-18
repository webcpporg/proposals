# Reference status, 2026-12-18

The organization change is a draft. Its starting point is the superproject at
[385c873](https://github.com/webcpporg/webcpp/commit/385c873).
The probe and the baseline changes are local. No integration, release or remote CI result is
claimed. Local superproject commit `9204ae599b5d64b62dc05633e0d7c7344831272a`
on `feature/boost-193-cxx23` pins the candidate revisions of the 18 libraries
and site. These local pins still require review and integration upstream.

## Reproduce the allocator check

Use Linux with GCC 14.2 and the unpacked official Boost distributions. Run from this
directory, with `OLD` and `BOOST` pointing to the roots of Boost 1.92.0 and 1.93.0 respectively.
Set `WEBCPP` to the root of the superproject. The probe includes the JSON implementation in
one translation unit for this isolated check. Library consumers use `/webcpp//boost_json`.

```sh
set -eu
out=$(mktemp -d)
g++ -std=c++23 -Wall -Wextra -Werror -isystem "$OLD" resource.cpp -o "$out/old"
status=0
"$out/old" || status=$?
test "$status" -eq 1

g++ -std=c++23 -Wall -Wextra -Werror -isystem "$BOOST" -c resource.cpp -o "$out/resource.o"
g++ -std=c++23 -DBOOST_CHARCONV_SOURCE=1 -isystem "$BOOST" "$out/resource.o" \
    "$BOOST/libs/charconv/src/from_chars.cpp" "$BOOST/libs/charconv/src/to_chars.cpp" \
    -o "$out/new"
"$out/new"

g++ -std=c++23 -fno-exceptions -DBOOST_CHARCONV_SOURCE=1 -isystem "$BOOST" \
    resource.cpp "$WEBCPP/tools/throw_exception.cpp" "$BOOST/libs/charconv/src/from_chars.cpp" \
    "$BOOST/libs/charconv/src/to_chars.cpp" -o "$out/noexcept"
"$out/noexcept"
```

The 1.92.0 build is a negative control. Exit code 1 identifies a mismatch between allocation
and deallocation. Codes 2 and 3 identify failures to parse or round-trip the number.
The observed sizes on x86-64 Linux with GCC 14.2 are in bytes.

| Boost | Upstream allocation | Upstream deallocation | Exit code |
| --- | ---: | ---: | ---: |
| 1.92.0 | 1056 | 1024 | 1 |
| 1.93.0 | 1056 | 1056 | 0 |
| 1.93.0 with `-fno-exceptions` | 1056 | 1056 | 0 |

Compiling the 1.93.0 probe with `-std=c++20` fails the language assertion. Linking
`resource.o` alone fails to resolve `boost::charconv::to_chars`. These negative controls
distinguish the language gate and the new link dependency from the allocator regression.

## Check installed-header consumers

The local candidate of `webcpp::config` rejected both old modes independently. Including
`<webcpp/config.hpp>` with GCC 14.2 and Clang 19.1.7, with and without exceptions, failed
with Boost 1.92.0 in C++20 and C++23 mode and with Boost 1.93.0 in C++20 mode. Boost 1.93.0 in C++23 mode passed. Recheck an individual
combination by selecting the mode and Boost include directory in this command.

```sh
g++ -fsyntax-only -std=c++23 -I"$WEBCPP/libs/config/include" -isystem "$BOOST" \
    -include webcpp/config.hpp -x c++ /dev/null
```

## Local integration checks

The Linux action installed unpatched Boost 1.93.0 with b2 5.6.2 from the verified archive.
The configuration header tests and the quick start passed on GCC 14, Clang 19, WASIp2,
WASIp3 and Emscripten. All three Wasm targets used that action's split installation
with exceptions enabled and disabled. A JSON
consumer linking through the WebCPP target passed on GCC with and without exceptions and
on both WASI previews. Emscripten compiled the shared document module with both JSON and
Charconv using pthreads. Its 14 Node tests passed.

The Asio, Beast and Cobalt importers verified the regenerated 1.93.0 sources. Native tests
covered UDP over IPv6, composed cancellation and channel identity. The historical owning Bencode reference passed 83 native test
and example targets in each GCC exception mode during the migration.
The [current Bencode reference](../../../../../libraries/bencode/openspec/changes/genesis/reference/STATUS.md)
uses borrowed views and has a separate matrix. These checks are independent of historical benchmark data.

The MSVC command was inspected in a dry run. Native Windows and macOS execution, the
browser matrix and the complete multi-library test suite remain unverified.

## How to resume

1. Recheck tasks 1.1 through 1.3 against the candidate revisions and record their commits.
   The probe isolates the Boost dependency. Exercise the actual consumer target through b2.
2. Verify every migrated tool and checked-out library in tasks 2.1 through 2.4. Do not apply
   mechanical substitutions to recorded sources or results in other proposals.
3. Complete tasks 3.1 through 3.5 with the publication checks in `CONTRIBUTING.md`. The
   active organization specification and its purpose text change upon adoption.
