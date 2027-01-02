# From C++ to machine code

This is a separate experiment for [TRE-010 and COST-001](../specs/intrusive/spec.md).
The [provider comparison](frontier-performance.md) keeps a C++ tree in both
clients. The control here builds its own incremental tree in C17. A change
to the spelling of a C++ type, a change to the code that calls a backend
and a change to the data structure are three different comparisons.

## Contract

The [C++ client](controls/tree_comparison/tree.cpp) and
[C control](controls/tree_comparison/tree.c) consume precomputed 32-byte
transaction identifiers in order, with no additional hashing of a leaf.
Both start empty, accept a maximum of fifteen leaves in four levels,
and deliver an independent copy of the root, mutation bit, leaf count
and peak count after every successful append. The caller owns both the input
and the output. Each next insertion continues from the original peaks.

A real pair of equal children sets the mutation flag. A synthetic duplicate
preserves it. A single occupied level already supplies the complete root.
The four levels place the sixteenth leaf outside the admitted range.
Neither program may call the backend on behalf of a rejected append.
The C control serves this fixed experiment. It lacks general callbacks,
externally supplied storage policies and rich error diagnostics.

The two independent clients must use the same BearSSL archive, with the
same link check and context erasure. Every parent hashes two 32-byte
children in order and then hashes the first digest alone. Both rounds
must transfer and erase the initial context and erase the active context
after output. The test checks the zeroed bytes in instrumented programs.
Closing a subtree for a query must leave the previous peaks available.

## Acceptance checks

* Given the Bitcoin example alias, a named incremental tree and two
  explicit option packs in opposite order, compiling each client must
  establish one C++ type, a sized bidirectional range and read-only
  access. Compare each linked code section byte for byte within a compiler.
* Given the C and C++ stream of outputs for each case, the independent
  oracle must reconstruct every prefix by reducing complete rows, verify
  mutation detection, compare the counts, and check the exit status.
* Given a normal sequence, a duplicated sibling, adjacent identifiers
  across pair boundaries, repeated subtrees, full storage, incomplete
  input and empty input, compare the arguments and results of every
  observed backend call, including their order, boundaries and erasures.
* Given a fresh warmup and the same input, time uninstrumented calls
  without input generation, validation or printing. Check output before
  and after each sample. Keep raw observations, compiler identity, flags,
  code sizes and relevant disassembly. Equal call counts alone provide
  no evidence that the complete instruction streams or timings match.

## Reading the two programs

The [public alias example](source/example/intrusive/examples/bitcoin/bitcoin_frontier.cpp)
uses Boost.Hash2. Its normal target does not link BearSSL. This experiment
makes a single explicit backend choice in its C++ client. The four declarations
below are compiled in [tree.cpp](controls/tree_comparison/tree.cpp).
The independent named choices in the last two declarations are permuted
before the library selects its representation.

```cpp
namespace wi = webcpp::intrusive;
namespace btc = wi::examples::bitcoin;

using provider = btc::basic_bitcoin_crypto<webcpp::hash::backends::bearssl>;
using rules = btc::basic_bitcoin<provider>;
using example_tree = btc::basic_bitcoin_frontier<provider>;
using incremental = wi::basic_incremental_tree<btc::commitment, wi::reduction<rules>>;
using table = std::span<std::optional<btc::commitment>>;
using explicit_tree =
    wi::basic_tree<btc::commitment, wi::topology<wi::binary_topology>,
                   wi::materialization<wi::subtree_roots>, wi::node_layout<wi::level_layout>,
                   wi::storage<table>, wi::reduction<rules>>;
using reordered_tree =
    wi::basic_tree<btc::commitment, wi::reduction<rules>, wi::storage<table>,
                   wi::node_layout<wi::level_layout>, wi::materialization<wi::subtree_roots>,
                   wi::topology<wi::binary_topology>>;
```

The last two declarations explicitly select the map and the backing table.
Both are checked against the resolved `tree_traits<incremental>`. The
layout addresses a completed subtree by height. An optional in the
borrowed span contains the commitment while that subtree is live.
The [growth rule](source/include/webcpp/intrusive/algorithm/append.hpp)
checks capacity and computes the destination height before conversion.
The [root rule](source/include/webcpp/intrusive/algorithm/root.hpp)
uses a private right-hand commitment to close an uneven prefix.
Neither operation changes the meaning of the slots.

The C implementation calls the backend in the following helper. The link check,
context transfer, both erasures and digest output are included in all builds.

```c
static void digest(const unsigned char* first, const unsigned char* second, unsigned char* out) {
    br_sha256_context initial = {0};
    const volatile char* link_check =
        &webcpp_hash_bearssl_f8a2f3d_getentropy__add_third_party_bearssl_to_your_link;
    char value = *link_check;
    (void)value;
    br_sha256_init(&initial);
    br_sha256_context active = initial;
    wipe(&initial);
    br_sha256_update(&active, first, 32);
    if (second)
        br_sha256_update(&active, second, 32);
    br_sha256_out(&active, out);
    wipe(&active);
}
```

The caller gives this helper two fields for the first digest and one field for
the second. The [C++ provider](source/example/intrusive/examples/support/hash_provider.hpp)
streams the same nonempty fields through WebCPP.Hash. Both operate on
public identifiers. The canary guards against linking the wrong backend
configuration. The C program uses a volatile write per byte and a signal
fence, as WebCPP.Secure does on this target.

The compiler resolves the options, checks the type and constraints and
selects the Bitcoin operations. At run time both clients still check
capacity, carry through occupied levels and retain enough state to continue
after each query. The C program stores an occupancy flag beside the level
columns. The C++ binding uses an optional per level. Its range visits the
roots of the complete subtrees in transaction order. The C++ program checks
each result before accessing its value.

## Replay on Linux x86-64

Run from the Genesis reference directory. Use absolute paths and a fresh
work directory on an executable filesystem. Set `webcpp` to the superproject
checkout, `boost_include` to the Boost 1.93 include directory and `clang_bin`
to the directory with the native-target-capable Clang drivers. Use the
BearSSL archive built by the project's
`b2 toolset=gcc variant=release link=static third_party//bearssl` at
`f8a2f3d96fc6e3ce8c7b626fec4fc506fef2b0ce`, with the Linux getentropy
configuration guard. Choose an available logical CPU for `cpu`.
The driver uses GNU binutils in `/usr/bin`.

```bash
taskset -c "$cpu" python3 -B controls/tree_comparison/build.py \
    "$work" "$webcpp" "$boost_include" "$bearssl" "$clang_bin"
cat "$work/results/summary.csv"
python3 -B controls/tree_comparison/check.py --tables "$work/results"
```

A new run writes only the work directory. The following offline checks
reconstruct all expected outputs, call records and timing summaries from
the bundled evidence. The second command tests detection of changed input
records. Neither command invokes a compiler or measures elapsed time.

```bash
python3 -B controls/tree_comparison/check.py
python3 -B controls/tree_comparison/check_test.py
```

## Measurement method

The [build script](controls/tree_comparison/build.py) links distinct C17
and C++23 executables with `-O3 -DNDEBUG -ffunction-sections -fdata-sections`
`-fno-lto` and garbage collection of unused sections. Boost.System supplies
the checked results. The no-exception C++ control adds `-fno-exceptions`
and the project handler in `tools/throw_exception.cpp`. The C program uses
a fixed-size state, an explicit status code and direct C calls throughout.
The archive, link guard and output convention are shared.

The [driver](controls/tree_comparison/driver.c) calls each client from a
separate translation unit. A guard follows the permitted outputs. An input
ending partway through a TXID returns status 1 after all complete TXIDs.
A sixteenth identifier returns status 2 with the earlier results preserved.
The [independent reference](controls/tree_comparison/check.py) reconstructs
every Bitcoin level with Python's hashlib before extracting just the new
rightmost combination at each height. The number of trailing zero bits
in the new count determines which of those combinations are retained.
The rest are required only for the temporary root.

Linked code inspection, call and wipe tracing, and timing are distinct.
The [audit object](controls/tree_comparison/audit.c) intercepts calls at
link time in two additional executables per compiler. It records the C
client and the C++ Bitcoin alias with exceptions enabled. It checks
112 bytes after each context wipe and aborts if any byte remains nonzero.
This observation covers the declared context erasures, with no claim about
compiler temporaries, registers or BearSSL's internal stack. Each C++ audit
also checks the full iterator distance against the stored-root count.

Timed executables link the same uninstrumented client objects as the
executable size study. Their driver first warms up on a stream of 15
ascending identifiers encoded little-endian. Each batch evaluates 256
such streams. The clock covers 15 appends, 15 queries and 15 result
copies per stream, including setup and teardown of a new tree. Input
generation, reporting and output comparison are outside the timer.
Every call must succeed. The driver compares the last stream with the
warmup and the independent oracle checks all fifteen reported prefixes.
The order of the six clients rotates and reverses over 21 batches each.
Wall time uses `CLOCK_MONOTONIC`. CPU time uses
`CLOCK_PROCESS_CPUTIME_ID`. The 95th percentile is the twentieth sorted
batch mean. CPU scheduling, frequency and contention on the shared host
can affect both measures. Small differences between medians need repeat
measurements on a quiet host.

## What survived

Within each compiler, all four C++ declarations produced byte-identical
linked `.text` sections. The option order, aliases and concept checks cost
no extra instructions in this comparison. The C and C++ programs have
different instruction streams. They agree on the operations that reach
BearSSL and the results written to the caller.

Over the fifteen prefixes, insertion builds 11 parents and root queries
build another 34. Each parent needs two SHA-256 rounds. The trace therefore
records 77 backend calls in insertion, 238 in queries and 180 context
erasures. Both compilers emit just three direct BearSSL call sites for
the C++ provider. GCC emits four in C and Clang emits 21. For example, the
GCC C control has separate update calls at `142b` and `1440`. Its C++
counterpart iterates over the input fields at a single update site,
`5603`. The resulting execution still makes three updates per parent.

Use the hexadecimal addresses in the saved listings to follow the helpers.
The short label `[hash_provider]` groups symbols whose full template
names contain the provider. In the Clang listing `4220` is the Bitcoin
`parent` operation and `4390` is the digest provider it calls. In the GCC
listing `21a0` and `5400` are the cold and main regions of the provider.

Follow the destination height from the binary carry to its machine code.
In the C++ column, GCC checks the limit of fifteen at `5f14` and branches
at `5f18`. Clang checks against a computed capacity at `3fc5` and branches at
`3fc8`. Both invert the count with `not` and then use the instruction that
GNU objdump prints as `tzcnt`. Counting the low zero bits in the inverted
count gives the number of trailing ones in the original count. GCC emits
these instructions at `5f29` and `5f34`, Clang at `3fce` and `3fd1`.
The C control tests its occupancy flags. Both strategies agree on the
completed pairs for every prefix.

GCC inlines the carry in `evaluate` and calls `final_root` at `62f9`.
Its call at `6338` goes to `__popcountdi2@plt` to report the peak count.
Clang keeps direct calls to `growth_traits::append` and `final_root` at `2c23` and
`2c57` respectively in the C++ entry point.
Both have fixed destinations. The indirect call at `2d48` belongs to
error handling after an unsuccessful append. Choosing the tree topology
does not require that call. The GCC executable with exceptions also retains
9,502 bytes for `boost::system::error_code::what()`. Linked size includes
such diagnostics even in runs where each insertion succeeds. The QLT replay used
logical CPU 4 without concurrent project builds. Wall and CPU medians
were close, but the upper tail of the batch means varied considerably.
The six clients produced 126 timing samples. All measured `.text`
fingerprints and backend traces matched the ELM revision.

## Reading the reports

* [Inputs](evidence/tree-comparison/inputs.log) identify the candidate headers,
  Bitcoin helpers and control programs. The [environment](evidence/tree-comparison/environment.log)
  gives the compiler versions, CPU binding and checksums of the archive and
  selected external dependencies.
* [Runs](evidence/tree-comparison/runs.csv) include the exit code, count of
  complete prefixes and output digest of each run. The independent Python
  verifier reconstructs the transcript for each audit. The
  [ascending trace](evidence/tree-comparison/ascending.log) keeps all input
  bytes and digest outputs for the fifteen-leaf stream, including the marker
  between insertion and query. [Counts](evidence/tree-comparison/counts.csv)
  separate the work of those two operations.
* [Image measurements](evidence/tree-comparison/text.csv) separate file
  size from the executable code section. Only the four C++ spellings
  in the same exception mode are required to have identical code. The
  [symbols](evidence/tree-comparison/symbols.log) distinguish the size of
  the entry point from error support retained after linking.
* [GCC assembly](evidence/tree-comparison/gcc.log) and
  [Clang assembly](evidence/tree-comparison/clang.log) place C on the
  left and C++ on the right. These listings retain addresses and
  instruction operands. They shorten long names and omit relocation
  comments. The two columns line up by instruction ordinal. They need
  not express equivalent operations on a given line. For exact direct
  targets and call-site addresses, see the
  [backend call sites](evidence/tree-comparison/calls.csv).
* The [guide chapter](source/doc/tree-comparison.adoc) reports code
  sizes and CPU statistics. [Raw samples](evidence/tree-comparison/samples.csv)
  and [summary](evidence/tree-comparison/summary.csv) also cover elapsed
  time. All times in the summary are nanoseconds per entire stream,
  rounded to the nearest integer.

A rebuild can move symbols even when the sequence of calls is unchanged.
To follow all branches and out-of-line helper calls, disassemble the linked
executable in the work directory. The following commands use the same
syntax as the side-by-side listings.

```bash
for compiler in gcc clang
do
    for client in c example_tree
    do
        image="$work/$compiler-$client"
        /usr/bin/objdump -d -Mintel --no-show-raw-insn "$image" > "$image.asm"
        /usr/bin/nm -C -S --size-sort "$image" > "$image.sizes"
    done
done
```
