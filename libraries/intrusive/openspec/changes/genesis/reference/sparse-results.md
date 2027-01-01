# Intrusive sparse profile measurements

The local control and candidate used Boost 1.93 and the public WebCPP hash
interface at hash 020541374a5d4e434c80e26a64277cc207949837. A reference to
the same data stream identifies the corpus, not a second independent model
of the arithmetic. The pinned Python reader checks exact fixture SHA-256
digests, transfers integer amounts and never computes the candidate's root.
Use run_profiles.py from this change with fixtures rooted as follows.

| Local path | Project and revision | Content |
| --- | --- | --- |
| msm/taproot-assets | lightninglabs/taproot-assets 3472f9e31d2b5d3c3007b8580582fa7a805c9075 | MIT. Four V0 JSON inputs. V1 semantics from node.go and branch_v1_test.go |
| msm/bips | Roasbeef/bips bd3cdc153beaa901f26ef6504ea89e8f5e00b921 | Draft BSD-2-Clause. Different deletion and replacement records. Proof and error files duplicate the primary suite byte for byte |
| msm/mssmtrb | azuchi/mssmtrb 06e9b1ec2736ac1d976efed02264712bb3492de5 | MIT. CSV root and compressed membership witness |

The eight records exercised 1,001 memberships and 10 absences. The first
1,000 memberships are the Taproot Assets set. Every proof was decoded,
checked against the supplied anchor, regenerated from the independent input
entries, recompressed and compared byte for byte. The principal tree's
10,000 inputs matched root 17f6a1ee3352364f9b95be365277b797cecc8b3b1f4dca1882851ccc563347a2
and total 21467536808295. The C++ unit anchors both versions with the same
keys and independent interleaved providers. A separate 255-decision shared
prefix test computes its expected digest with Python hashlib starting at the
two leaves and placing the result to the left of the next higher empty.
Full external JSON coverage is V0 only.

## Reproducible timing scope

From source, build bench/sparse.cpp as a standalone C++23 consumer with the
same include paths as run_profiles.py. Run it without arguments first,
then run with `--measure` to obtain sparse-benchmark.csv. This run used
GCC 14.2.0, -O3 -DNDEBUG -Wall -Wextra -Werror, Boost.Hash2 SHA-256,
Linux x86-64 on an Intel Xeon Platinum 8573C. The unstripped executable
was 86,168 bytes. Results were collected in a shared environment. A warmup
preceded 21 steady_clock measurements, with median and nearest-rank p95
reported in nanoseconds per complete insertion sequence. Min and max show
the effects of host scheduling. Storage setup, clearing, preparing the two
leaf commitments, validating the root and printing all occur outside the
timer. Key construction and all 256 parent operations per edit are timed.
Inputs alternate the fixed left and right amounts, assigning consecutive
16-bit keys with low byte first. The program checks the independently
specified two-key anchor and per-size totals. The rows for a given input
size produced identical commitments.

At 10,000 leaves, both widths used 2,446,383 live slots. Four-byte links
reduced the slot from 64 to 56 bytes, saving 19,571,064 bytes, and reduced
257 transaction frames from 16,448 to 14,392 bytes. Two-byte links had
the same measured slot size as four-byte links because of alignment.
They cannot represent this population. Median elapsed times for 32-bit
and native-width links were 1.684 s and 1.406 s. The tails overlapped
substantially. This is a memory comparison, with no general throughput
ordering inferred. The 16-bit benchmark stops at 257 leaves and the larger
runs stop at 10,000 to bound memory. No allocator, RSS or WASM memory claim
is derived from the slot sizes. The dedicated allocation test covers
ordinary C++ new and delete calls over a separate, fixed input window.
