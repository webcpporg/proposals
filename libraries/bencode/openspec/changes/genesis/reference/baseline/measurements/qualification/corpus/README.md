# Default Bencode budgets on public metadata

Every one of 35 Linux release manifests and five WebTorrent media manifests
passed the default readers on Linux x86-64. The 40 documents contained
9,391,884 bytes of metadata in total. The corpus also includes ten upstream
test inputs to exercise structures underrepresented in release images.
Nine passed, including v2 and hybrid file trees. All readers rejected
`v2_deep_recursion` with `depth_limit_exceeded` at byte offset 307.
The depth guard triggered before the reader could classify the remainder.
A replay from the verified cache against the allocator changes in `1bd22d9`
reproduced all 50 outcomes and the recorded peak counts.

[Recorded observations](results.csv) include each HTTPS URL, SHA-256 of
the full metadata file, byte count and expected result. The selection
includes Ubuntu, Kubuntu, Xubuntu, Debian and Slackware releases, the
WebTorrent media samples, and [libtorrent 2.1.3 test data](https://github.com/arvidn/libtorrent/tree/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1/test/test_torrents).
Only metadata was retrieved. The test uses no tracker, peer connection,
media, installation image or protocol client.

## Peak use by accepted documents

| Quantity | 35 Linux releases | 5 media | 9 fixtures | Default |
| --- | ---: | ---: | ---: | ---: |
| Document and identical output, bytes each | 508,158 | 22,894 | 100,144 | 67,108,864 |
| Longest byte string, bytes | 507,800 | 21,800 | 100,000 | 67,108,864 |
| Open lists and dictionaries | 5 | 5 | 8 | 64 |
| Tokens including keys | 45 | 150 | 247 | 1,048,576 |
| Elements per list | 4 | 18 | 18 | 262,144 |
| Entries per dictionary | 6 | 8 | 9 | 262,144 |
| Digits per integer | 10 | 10 | 14 | 4,096 |
| Digits per length prefix | 6 | 5 | 6 | 20 |
| Simultaneous key bytes | 26 | 23 | 105 | 4,096 local |

The final row tracks the previous and arriving keys plus outer keys still
needed to verify order. Fragmented readers have a 4,096-byte local buffer
and an independent logical limit of 1,048,576 bytes. The caller can supply
a different buffer. The [logical limits](../../../source/include/webcpp/bencode/options.hpp)
and physical capacity both apply.

Retain the proposed defaults for these workloads. The distributions here
favor long binary fields and small dictionaries. For example, the largest
input was 508,158 bytes while its longest string alone was 507,800 bytes.
The 247-token hybrid fixture needed more index records than any release
manifest. These examples give little evidence about directories containing
many thousands of small files, the ideal upper bounds for untrusted input,
or memory use on a constrained device. Qualification here concerns Bencode
structure and exact bytes. Torrent semantics and network interoperability
remain outside this test.

## Reproduction

The [reader](check.cpp) uses strict validation, the DOM, a dynamic index,
selection of `info` without an index, 64-byte event reads, and incremental
DOM reads in blocks of 1, 64 and 4,096 bytes. It compares each incremental
tree with the contiguous tree, canonical output with the input, the event
token total with the index count, and both borrowed `info` addresses and
lengths. On rejection it compares diagnostics by code and offset. A rejected
document has blank usage columns because its events were provisional.
Offsets are zero-based. Each run checks all rows against the saved results.

From this directory, set `CONFIG_INCLUDE` to the WebCPP Config include
directory and `BOOST_INCLUDE` to the Boost header root as described in the
[native build instructions](../../../source/README.md). The recorded run
used GCC 14.2, Boost 1.92.0 and Python 3. New builds use C++23 and Boost 1.93.0.

```sh
out=$(mktemp -d)
g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror \
    -I../../../source/include -I"$CONFIG_INCLUDE" -I"$BOOST_INCLUDE" \
    check.cpp -o "$out/check"
python3 run.py "$out/check" "$out/cache" --fetch
python3 run.py "$out/check" "$out/cache"
```

The first [replay](run.py) fetches missing metadata. The second uses
only the local cache. A moved or replaced file fails the run. To replay
a retired release from an archive, place the matching metadata in the
cache under `<sha256>.torrent`. Each replay verifies its length and digest
before invoking the reader.
