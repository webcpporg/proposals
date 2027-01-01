# Replaying the native interoperability profiles

[run_profiles.py](run_profiles.py) builds four C++23 clients and feeds each
a checked local corpus. Use this optional native runner to reproduce the
[exceptions-on](evidence/profiles.log) and [exceptions-off](evidence/profiles-no.log)
runs. The two logs print the SHA-256 of each compiled client source immediately
before that client's output. Compare those lines with the local `.cpp` files
when reviewing a revision. The digest covers the translation unit source file
alone. Keep the headers, adapters, compiler and dependencies fixed for a replay.

## Obtain and check the inputs

Work in this directory. [sources.csv](sources.csv) records 718 files in 14
repositories, plus one separate geometry reference. The inventory records the
source pins, licenses as identified during review, byte checksums, exclusions
and outcomes. It contains no fixture bodies. Obtain inputs separately under
their upstream terms. In particular, redistribution terms were unclear for the
MLS working group vectors and the BEP 52 Python script.

Print the required checkouts with this command.

```sh
python3 -B - <<'PY'
import csv
with open("sources.csv", newline="") as stream:
    pins = {(r["fixture_root"], r["repository"], r["commit"])
            for r in csv.DictReader(stream) if r["fixture_root"]}
for folder, url, revision in sorted(pins):
    print(folder, url, revision)
PY
```

Set `FIXTURES` to an external corpus directory. For each printed row, use a
fresh directory at `$FIXTURES/$folder` and check out the printed revision.
For example, with the three shell variables set from a row, run
`git clone --no-checkout "$url" "$FIXTURES/$folder"` followed by
`git -C "$FIXTURES/$folder" checkout --detach "$revision"`. Archives work
as well. Remove their outer directory prefix and preserve the original bytes.

| Client | Relative checkout directories | Files |
|---|---|---:|
| sequence | `bitcoin`, `js`, `bep`, `lt`, `ana`, `ct` | 700 |
| mls | `mls/mls-implementations`, `mls/mls-rs`, `mls/mls_stuff` | 6 |
| forest | `utr/rustreexo`, `utr/pytreexo` | 4 |
| sparse | `msm/taproot-assets`, `msm/bips`, `msm/mssmtrb` | 8 |

The recorded run used extracted files for `bitcoin`, `bep`, `lt`, `ana` and
`ct`. Their revisions come from the source manifests. Nine local Git
checkouts also matched the recorded HEAD. All 718 files matched SHA-256.
The following offline preflight verifies every byte digest before running
the pinned FileHasher and bencode decoder from `bep`.

```sh
python3 -B - "$FIXTURES" <<'PY'
import csv, hashlib, sys
from pathlib import Path
seen = set()
with open("sources.csv", newline="") as stream:
    for row in csv.DictReader(stream):
        if not row["fixture_root"]:
            continue
        path = Path(sys.argv[1]) / row["fixture_root"] / row["source_path"]
        if path in seen or hashlib.sha256(path.read_bytes()).hexdigest() != row["sha256"]:
            raise SystemExit(f"duplicate or changed input {path}")
        seen.add(path)
if len(seen) != 718:
    raise SystemExit(f"expected 718 files, found {len(seen)}")
print("Verified 718 input files")
PY
```

[sequence-sources.csv](sequence-sources.csv) gives the eleven torrent verdicts
and four directory checksums. Each directory digest covers the concatenated
JSON bytes in sorted recursive path order. Keep other JSON files outside these
directories. The adapters check their own pins during execution.

## Run both configurations

Set `WEB_CPP` to the WebCPP superproject containing hash, secure and config,
`BOOST_INCLUDE` to the directory containing `boost/` and `OUT` to a writable
scratch directory. The native checks used GCC 14.2 and Boost 1.93. Use
Python 3.10 or newer and an OpenSSL command line with `enc -chacha20` for
the deterministic Bitcoin benchmark input. The Python forest oracle also
needs `hashlib` support for SHA-512/256. Allow memory for the full 10,000-leaf
sparse corpus. The profile runner and ordinary test suite need no network.

```sh
set -e
mkdir -p "$OUT"
python3 -B run_profiles.py "$WEB_CPP" "$BOOST_INCLUDE" "$FIXTURES" "$OUT/on" \
    --cxx g++ > "$OUT/profiles.log" 2>&1
python3 -B run_profiles.py "$WEB_CPP" "$BOOST_INCLUDE" "$FIXTURES" "$OUT/off" \
    --cxx g++ --no-exceptions > "$OUT/profiles-no.log" 2>&1
sha256sum source/test/interop/{sequence,mls,forest,sparse}.cpp
cat "$OUT/profiles.log" "$OUT/profiles-no.log"
```

Both invocations use `-std=c++23 -O2 -Wall -Wextra -Werror`. The first
uses `-fexceptions`. The second uses `-fno-exceptions` and the project's `tools/throw_exception.cpp`.
Check for successful process exits and a complete summary for every client.
The full fixture runs establish native coverage only.

## Reading the results

Each row in the inventory identifies a source. `source_cases` counts the
source units considered by the adapter, including input sizes for generators.
`selected_cases` and `excluded_cases` partition those units. `cpp_records`
counts records actually sent to the C++ client. One source can expand to
many records, and two source files can supply one record. `pass` means
agreement with the expected outcome, including correct rejection of
negative inputs and detection of incomplete torrent metadata. All counts
below are per configuration.

| Client | Positive | Negative | Incomplete | Sourced records | Generated differential records | Total |
|---|---:|---:|---:|---:|---:|---:|
| sequence | 109 | 645 | 2 | 756 | 0 | 756 |
| mls | 128 | 0 | 0 | 128 | 0 | 128 |
| forest | 74 | 2 | 0 | 76 | 512 | 588 |
| sparse | 7 | 1 | 0 | 8 | 0 | 8 |
| **Total** | **318** | **648** | **2** | **968** | **512** | **1,480** |

* [Sequence](source/test/interop/sequence.cpp) checks ten blocks including two witness
  commitments, the 9,001-leaf Core benchmark, thirteen reductions derived
  from six bitcoinjs cases, 36 FileHasher comparisons and eleven torrent
  metadata files. The remaining 685 inputs comprise 98 consistency, 98
  inclusion, 285 subtree consistency and 204 subtree inclusion cases. The
  expected `wantErr` flag accounts for 642 negative proof inputs.
* [MLS](source/test/interop/mls.cpp) uses 113 WG records, fourteen mls-rs records and
  one additional operation at zero-based index 2 from mls_stuff. Four
  overlapping operations were excluded. The 2,036 positions, 3,178 tree
  hashes, 3,178 resolutions and 219 blank SHA-256 leaves are checks inside
  those records. The eight malformed reader probes are separate Python
  checks. The client summaries also identify the wire and cache checks
  exercised in each native configuration.
* [Forest](source/test/interop/forest.cpp) uses 47 Rustreexo and 29 Pytreexo records.
  Twenty-eight records overlap. The independent Python rebuild uses seed
  `0xC0FFEE` to supply 512 more records, with no external file row.
* [Sparse](source/test/interop/sparse.cpp) checks eight V0 records covering 1,001
  inclusion and ten absence proofs. The principal input contains 10,000
  leaves. The Ruby CSV and compressed proof jointly supply one record.
  V1 has separate synthetic unit coverage. The two omitted draft duplicates
  of the principal proof and error files match the original bytes.

These are driver workloads. Distinct scenarios, individual assertions and
upstream projects' own test runs have separate meanings. The Python readers
normalize inputs and supply independent expected values where needed.
The C++ clients compute the candidate results. No upstream test suite
pass is inferred from consuming its data.

## Separate Grin geometry check

The [Grin MMR diagram](https://docs.grin.mw/wiki/chain-state/merkle-mountain-range/)
provides 19 positional heights for eleven leaves. The final inventory row
records the reviewed HTML digest. The live page can change and has no Git
revision in this inventory. Compare the height row with `convert()` in
[mmr_test.cpp](source/test/mmr_test.cpp). The unit exercises zero-based and
one-based conversions and ran in both exception modes as recorded in
[forest-tests.log](forest-tests.log). This comparison covers geometry only.
Grin hashing and peak aggregation lie outside it. The diagram contributes
zero profile records and requires no download during tests.

## Configured frontier replay

The [sequence driver](source/test/interop/sequence.cpp) passes raw TXIDs
and witness leaves to `webcpp::intrusive::examples::bitcoin::bitcoin_frontier`. It compares
both roots and mutation flags with independent reductions. It feeds real
blocks with their exact lengths to `webcpp::intrusive::examples::torrent::bittorrent_v2_frontier`.
The transparency fixtures supply digests. The driver checks empty and
internal node calls of `webcpp::intrusive::examples::ct::rfc9162` where those inputs
are available. The [profile unit](source/test/merkle_profiles.cpp) checks
raw entry hashing and promotion. The [forest driver](source/test/interop/forest.cpp)
compares insertion peaks in order against the pre-edit stump. Deletions
use the proof-aware stump update.

These clients use the structural algorithms in `source/include/webcpp/intrusive/`.
The example adapters select the hash once and feed byte pieces to
WebCPP.Hash. They live in `source/example/intrusive/examples/` with the protocol-specific
encoding and verification rules.

## CUT-008 acceptance contract

For each of the five profiles, replay every selected record with
exceptions enabled and disabled against the independent inputs above. Include
Certificate Transparency in the sequence run and report it separately.
Count Grin geometry in its own unit test. Require exact input pins, complete
driver output, the declared record partitions and successful exits. Bind the
evidence to the client, adapters and transitive project includes. Admit
only the structural library and explicitly enumerated project dependencies.
Run a second control on each profile
where the original expected digest passes and a one-bit change fails on the
same C++ client. A crash or input framing failure cannot satisfy the control.

A repeat with altered source bytes, a missing or duplicated result, an
incorrect classification or an unexplained exclusion must fail verification.
The checks cover the selected public corpus. They do not assert all upstream
features or the status of another library.

### Account for each profile

[The summary](evidence/profile-summary.csv) joins [the inventory](sources.csv)
on `protocol` and `driver`. It gives one row for each mode and profile. The
primary clients consumed **283 sourced records** per mode, with 275 positive
answers, six expected rejections and two incomplete metadata cases. Utreexo
adds 512 deterministic differential records, bringing the primary workload
to **795**. CT contributes 685 more. Repeating the run with exceptions off
does not double the number of distinct scenarios.

| Profile | Source units | Selected | Excluded | Sourced records | Independent comparison |
|---|---:|---:|---:|---:|---|
| Bitcoin | 17 | 17 | 0 | 24 | Core block headers, coinbase witness commitments, benchmark anchor and Python reductions of bitcoinjs inputs |
| BEP 52 | 20 | 20 | 0 | 47 | FileHasher roots and piece layers, plus the metadata verdict inventory |
| MLS | 132 | 128 | 4 | 128 | Public positions, digests, resolutions and extensions. Seven mls-rs modifications supply only the expected wire state |
| Utreexo | 76 | 76 | 0 | 76 | Rust and Python roots, proof decisions, update and retained-proof data. The 28 overlaps count as two executions per pair |
| MS-SMT | 9 | 9 | 0 | 8 | V0 roots, integer sums, regenerated proofs and expected overflow |
| CT (auxiliary) | 685 | 685 | 0 | 685 | Supplied anchors and `wantErr` flags |

The [control](controls/profile_check.py) checks these totals and both complete
transcripts. The full replay also checks the 718 byte digests before executing
fixture code. It decodes the MLS operations and Utreexo input groups to
recalculate exclusions and overlaps. It also compares the case counts and
error classifications from the JSON files and torrent verdict table to
the inventory. The compiler's `-MM` output records the project inputs from
both modes, including the no-exceptions support file. The
[dependency fingerprints](evidence/profile-inputs.csv) use paths relative to
the reference and to the external WebCPP checkout. They identify the inputs
actually present during this run, including local edits. They omit system and
Boost headers. The [receipt](evidence/profile-check.log) identifies the
compiler and Boost version and binds the logs and CSV files. The offline
audit can recheck only the local files and the recorded receipt. Reproduce
the full replay to verify external inputs.

To trace a discrepancy, use the source key and its comparison point.

| Key | Compare first |
|---|---|
| `BTC-S001` | Parsed transaction hashes, raw header bytes 36 through 67 and the coinbase witness commitment |
| `BT2-S004` | The FileHasher value at the same file length and piece size, then the piece-layer bytes |
| `MLS-S02` | The in-order position, suite and ordered resolution before checking the extension round trip |
| `UTR-S01` | The ordered roots and the proof verdict before any removals or new insertions |
| `MSM-S03` | The V0 root digest and integer sum before checking all 1,000 memberships and ten absences |

The additional MS-SMT membership comes from `MSM-S09` together with
`MSM-S10`. The overflow control requires the right error and an unchanged
root commitment.

### Detect a wrong result

The [probes](evidence/profile-probes.csv) use the first Core block, a
one-byte FileHasher input, the first mls-rs root, the first Rustreexo
insertion and the first Taproot Assets deletion. Each probe starts with
an independently supplied answer. The positive control must pass. Changing
one bit in the first expected digest must lead to exit 1 with the expected
case diagnostic. The MLS, forest and sparse probes repeat a record to
satisfy the native clients' batch sizes. These repetitions and probes are
outside the corpus totals. The replay found no unexplained disagreement.

### Repeat the audit

Run the first two commands inside the reference with no corpus. Run the last
command with the inputs above and an external scratch output directory.
The replay invokes the same `run_profiles.py` driver and writes fresh
evidence under `$OUT`. It leaves this reference unchanged.

```sh
python3 -B controls/profile_check.py
python3 -B controls/profile_test.py
python3 -B controls/profile_check.py --replay "$WEB_CPP" "$BOOST_INCLUDE" "$FIXTURES" "$OUT"
```

[Initial checks](evidence/profile-red.log),
[vector and dependency controls](evidence/profile-ledger-red.log) and
[regression results](evidence/profile-tests.log) cover the verifier.
The four C++ clients run the same assertions with exceptions enabled
and disabled.

### Check the boundary cases separately

The [native edge consumer](controls/profile_edges.cpp) has a separate
[reference calculation](controls/profile_edges.sh). The client uses the
public interfaces and emits its actual results. Python computes the
expected transcript with hashlib. Compare the entire ordered transcript
in both exception modes and require successful assertions before a pass.

* BTC-002, BTC-010 through BTC-012 require an empty proof for one real
  txid without a sibling lookup, a round trip through display text, and
  each of fifteen explicit siblings for five leaves. Both duplicate patterns
  compare each of 65 incremental results with a fresh build and Python's
  independent level reduction, including the mutation flags.
* BT2-004 and BT2-006 observe the selected SHA-256 provider. A full block
  must call the leaf function once and make no parent calls. For three
  blocks the first two parent calls must expose four child digests, with
  32 zero bytes at position three.
* MLS-004 and MLS-006 compare the exact reader diagnostics for all eight
  malformed wire encodings.
* UTR-001, UTR-009, UTR-012 and UTR-013 compare the empty state, both
  complete peaks without auxiliary hashes and a cross-peak batch against
  an independent ordered proof. Verification must leave the stump unchanged.
* MSM-002 through MSM-004, MSM-019 and MSM-020 check zero totals, bit
  orientation, big-endian amounts, pruning and proofs after deletion.
  The immutable version belongs to the bound tree. While a root is cached,
  a second version cannot bind the same arena. After destruction a fresh
  binding on those slots must recompute its own version's commitment.

These are additional assertions outside the external record totals.
The public deletion JSON has no published post-removal proofs. The
two-key synthetic case exercises that behavior against an independent
single-key commitment.

Run the control in the same native environment. It generates the edge
inputs locally and needs no downloaded fixtures.

```sh
bash controls/profile_edges.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/edges"
```

The [initial run](evidence/profile-edges-red.log) records the missing
consumer after the reference transcript was ready. The
[completed run](evidence/profile-edges.log) binds the script and C++
consumer and records the SHA-256 of each transcript. Its 178 output lines
per configuration comprise 130 prefixes, 15 siblings, four block digests
and one file root, two peaks and two auxiliary hashes, plus 24 sparse
roots before and after removal. The one-leaf, provider-count and binding
checks are assertions within the client. The eight MLS diagnostics run
once in Python.

### Combining the example headers

The [example headers](source/example/README.md) share one private include
root. The [installation check](install-check.md) builds clients with only
the files each one needs. The [combined client](controls/profile_clients.cpp)
also includes all eleven application helpers and both shared digest helpers
in one translation unit. It imports no example fixture. This checks lookup
collisions and dependencies on a particular application.

[The offline runner](controls/profile_clients.sh) uses Python `hashlib`
to produce an independent 30-value transcript. It varies CompactSize
boundaries for TapLeaf and field order for TapBranch, checks a witness
program tweak and mutation detection, and reads the same BEP 52 file at
four granularities. It checks individual reader errors, bounds, piece
capacity, empty files, indexed MLS blanks, sparse empties and the
ordered parent operations for the forest and transparency log.

```sh
bash controls/profile_clients.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/clients"
```

[The five runs](evidence/profile-clients.log) cover GCC and Clang with and
without exceptions, plus GCC with AddressSanitizer, UndefinedBehaviorSanitizer
and leak detection. The four ordinary runs also compile each of the 13
helper headers in a private translation unit, without any other include.
These probes supplement the protocol corpus. The
[boundary checks](evidence/profile-boundary.log) record the original missing
include, the obsolete path assumption and the checks after migration.

## CUT-008 vector identity and isolation

[The vector ledger](evidence/profile-vectors.csv) lists 1,480 executed
records and four excluded operations. Each row carries `scenario_id`
`CUT-008`. Join `suite_id` to [sources.csv](sources.csv) to locate the
pinned file, source checksum and oracle. `UTR-RNG` denotes the 512 seeded
rebuilds. Each `case` identifies a height, size and piece length, generator
variant, or zero-based position in a named group. A single JSON object or
torrent uses the file itself as the selector.

To check one result, follow `driver` to the matching C++ and Python pair
in `source/test/interop/`. The `ordinal` column counts inputs from one in
that client's stream. Both native modes use the same order. Each Python
reader returns the checked records only after the executable exits
successfully and all reader assertions pass. The runner stores the SHA-256
of each normalized UTF-8 record, including the final newline and any internal
line breaks. It excludes the batch count and terminal marker. No fixture
bytes are needed in the review package. Compare `record_sha256` with the
same ordinal in `$OUT/on/records.csv` and `$OUT/off/records.csv`.

[The ledger check](controls/profile_vectors.py) requires matching action,
ordinal and digest in both configurations before recording `pass`. It checks
positive, negative, incomplete and excluded counts against each source.
Both modes omit MLS-S19 indices 0, 1, 3 and 4. These rows point to the
matching MLS-S03 operations and have neither a client ordinal nor a digest.
The 28 Utreexo overlaps carry the matching Rust case IDs and must have the
same normalized digests. The Ruby proof row identifies both files. Two
additional draft MS-SMT files duplicate the selected proof and error JSON
files, respectively MSM-S03 and MSM-S02. The replay checks their digests
when present. They contribute no additional selected source units.

[Compiler dependencies](evidence/profile-dependencies.csv) report the
project files seen by `-MM` per client and exception mode. Join `origin`
and `path` to [profile-inputs.csv](evidence/profile-inputs.csv). Each
client must use its expected public algorithm, example adapters and Hash2
backend. The edge consumer is checked separately under the same rules.
The dependency check permits only the named clients, example headers,
Intrusive headers and the exact WebCPP.Hash, Secure and Config dependencies
in the [verifier](controls/profile_check.py). The exception support source
belongs only to the mode built with `-fno-exceptions`. The check rejects
missing or repeated observations and unexpected project paths.
