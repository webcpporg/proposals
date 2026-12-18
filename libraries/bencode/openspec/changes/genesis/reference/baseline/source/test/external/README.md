# Differential checks

Run from the reference source directory. Use the same paths as in the
[native instructions](../../README.md). Read the [driver requirements](../../../research/probes/README.md)
first. The peer setup creates a new directory and downloads the pinned upstream
projects. No upstream code is linked into the Bencode library.

```sh
g++ -std=c++23 -Iinclude -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
    test/external/observe.cpp -o observe
BOOST_INCLUDE="$BOOST_ROOT" bash ../research/probes/run.sh
# Use the new codec-run directory printed by that command.
python3 test/external/compare.py ./observe /absolute/path/to/codec-run.XXXXXXXX
```

The [recorded JSON](../../../measurements/differential.json) compares the
owning round trips in the common domain of the draft, libtorrent 2.1.3,
fbdtemme/bencode 1.0.1 and npm bencode 4.0.1. Every accepted common case
must exactly reproduce the independently constructed input. The small
line-oriented driver handles ASCII fixtures only. The separate protocol,
binary and source interval tests cover other domains.

Seven intentionally rejected inputs and two exact wide integers are shown
separately. A peer disagreement on these inputs is an observation. An
incorrect reference result fails the script. An exit of -6 on this Linux
host denotes a peer child process ending with SIGABRT. See the [source
analysis](../../../research/codecs.md) for the release options and limitations.

## Native offsets above 4 GiB

The optional 64-bit Linux probe reserves a sparse mapping of 4 GiB plus
17 bytes. It writes only the prefix and suffix. The probe requires enough
virtual address space for the mapping and raises the document and string
limits explicitly. Both dynamic and fixed indexes must report the first
nonminimal length at byte 4,294,967,308 and recover the final payload.

```sh
g++ -std=c++23 -O2 -Iinclude -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
    test/external/wide_offsets.cpp -o wide_offsets
./wide_offsets
```

## Event and index parity

The longer native check compares both index storage modes with the event
reader on 200,000 seeded inputs. It varies the input bytes, parsing policy
and limits. It checks successful consumption, original byte ranges, token
counts and warnings, or each field of the diagnostic on a failure. The
readers share grammar code, so agreement tests the optimized transitions
and index publication. The external readers provide a separate check.

Run the following command from the source directory on Linux with GCC,
the same initialized WebCPP checkout and an absolute Boost include path.
It runs this check, all unit programs and the property test under ASan
with leak detection and UBSan. It prints the new build directory.

```sh
WEBCPP_ROOT="$WEBCPP_ROOT" BOOST_INCLUDE="$BOOST_ROOT" bash test/external/sanitize.sh
```

## Comparing fragment behavior between revisions

The [cross-version probe](stream_compare.cpp) records the exact event
contents, pauses, consumption and diagnostics from the event reader. It
uses both policies, variable split positions, limits, injected callback
failures and resets. The recorded [415,048 scenarios](../../../measurements/stream-parity.txt)
produced identical traces in the previous and revised builds. Many inputs
are intentionally invalid. These comparisons check behavior against the
previous version and complement the independent peer checks.

From the source directory, set `OLD` to the previous source root and use
the same Config and Boost headers for both versions. The two full traces
require about 200 MiB of temporary disk space. The script retains them
in a new directory. Run with Bash and GCC 14.2 on Linux.

```sh
set -eu
out=$(mktemp -d)
echo "$out"
for version in before after; do
    src=$OLD
    if [ "$version" = after ]; then src=$PWD; fi
    g++ -std=c++23 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
        -I"$src/include" -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
        test/external/stream_compare.cpp -o "$out/$version"
    "$out/$version" "$out/$version.bin" > "$out/$version.txt"
done
cmp "$out/before.txt" "$out/after.txt"
cmp "$out/before.bin" "$out/after.bin"
(cd "$out" && sha256sum before.bin after.bin && cat after.txt)
```
