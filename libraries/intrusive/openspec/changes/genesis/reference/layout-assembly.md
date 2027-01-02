# What the compiler kept in four trees

TRE-015 tests a specific question. Given a tree type at compile time and a
position, key or input at run time, what changes in the generated program
when addressing and backing records are resolved independently?

The [tutorial](source/doc/trees.adoc) walks through a concrete lookup. Use
the [client](controls/layout_assembly.cpp), [measurements](evidence/layout-assembly/summary.csv)
and [driver results](evidence/layout-assembly/runs.log) to review each row.
The [separate C17 study](tree-comparison.md) measures hashing and context
cleanup. This experiment deliberately uses an unsigned sum so that a
digest implementation cannot hide the work of the tree.

## Results

Each cell counts bytes in a function section plus reachable local code.
An arrow takes the earlier draft to this draft. A single number in the
last two rows is a new operation with no earlier counterpart.

| Probe | GCC 14.2 | Clang 24.0.0git | Input that the compiler cannot assume |
|---|---:|---:|---|
| `read_inorder` | 61 → 50 | 56 → 56 | Extent, position and state of a record |
| `read_heap` | 95 → 91 | 111 → 111 | Same checks plus a heap address |
| `first_peak` | 26 → 26 | 23 → 23 | Number of accepted leaves |
| `leaf_at` | 51 → 51 | 111 → 111 | Postorder offset from the requested ordinal |
| `key_at` | 128 → 128 | 220 → 220 | Three key bits and the actual live links |
| `append_peak` | 219 → 211 | 555 → 406 | Number of carries, slot capacity and saved children |
| `append_history` | 460 → 392 | 733 → 682 | Remaining space and the completed suffix |
| `read_inorder_columns` | 47 | 56 | Separate addresses for the flag and value |
| `read_heap_columns` | 99 | 106 | Separate addresses and a heap offset |

The complete entry listings, including relocations, were unchanged for
the two peak and history queries and keyed lookup on both compilers.
Clang also preserved both dense record queries. Of seven comparable
entries per compiler, three on GCC and five on Clang are identical.

A compiler can move work across a function boundary. Compare
[the earlier Clang entry](evidence/layout-assembly/clang-before-append_peak.asm)
and [its replacement](evidence/layout-assembly/clang-after-append_peak.asm).
The old entry has 47 bytes and calls a 508-byte body. The new one contains
406 bytes including the carry. Comparing the entry sizes alone would
reverse the conclusion. The postorder append still calls a separate
specialization, now `growth_traits<append_only, postorder_storage>::append`.
Its entry and local body together **shrank by 51 bytes** under Clang.

The four dense reads in each new build have no calls. Read
[the in-order record listing](evidence/layout-assembly/gcc-after-read_inorder.asm)
next to [the column listing](evidence/layout-assembly/gcc-after-read_inorder_columns.asm).
A record access uses one base and a stride. The column variant uses
two bases. Both check whether a value is usable. No layout switch or
option object is involved. A direct GCC call to `__popcountdi2` remains
in both MMR probes on this target. The indirect calls in Clang's
`append_peak` and `key_at` follow references to `structural_errors`,
the [Boost.System category](source/include/webcpp/intrusive/error.hpp)
for returning an error. Selecting a tree never dispatches through it.

The four driver programs agreed on `sizeof` for each binding. For
`unsigned` the dense record handle fell from 56 to 40 bytes. The column
handle occupies 56 bytes and keeps a second span. The stream, MMR and
three-bit sparse handles stayed at 24, 32 and 72. These measurements
exclude every caller-owned record, scratch buffer and external arena.
Different probes can instantiate different types. For example, the
[allocation checks](evidence/borrowed.log) measure the lower-level dense
binding with its own order setting. Recompile all consumers of a changed
type. Source compatibility for an option spelling does not promise binary
compatibility with an earlier draft.

## How to reproduce it

Use x86-64 Linux, Boost 1.93, the WebCPP.Config checkout from
[the baseline](evidence/baseline.txt) and GNU objdump 2.44. The [runner](controls/layout_assembly.py)
uses the toolchain commands `GXX` and `CLANGXX`, defaulting to `g++` and
`clang++`. Set `OBJDUMP` to GNU objdump if the first tool on the path
is LLVM. Use a native Clang driver which can link with the system GCC
toolchain. The Clang revision and optimization flags are in the run log.
The client is compiled separately from its driver, without LTO. All
positions, keys and retained values cross that translation unit boundary.

From this reference directory run the offline checks first. To repeat the
build, extract the companion `headers-antes.zip` into a separate directory.
Set `old_include` to the extracted `include`, `project` to the superproject,
`boost_include` to the Boost headers and `scratch` to a writable directory.
The output directory must be new.

```sh
python3 -B controls/layout_assembly.py
python3 -B controls/layout_assembly_test.py -v
python3 -B controls/layout_assembly.py --replay "$project" "$boost_include" \
    "$old_include" "$scratch/assembly"
diff -u evidence/layout-assembly/summary.csv "$scratch/assembly/summary.csv"
```

The pre-change [inventory](evidence/layout-assembly/before.sha256) lists
53 headers. The experiment pins the SHA-256 of that manifest to
`262826f3ac381c2f6c25fe0664fede6acd9aa6eb7bf9a840e6e942984845ad50`.
The [new inventory](evidence/layout-assembly/after.sha256) lists 55.
The normal installed library and test suite need neither the archive nor
a disassembler. Offline validation checks listing contents, byte offsets,
counts, input fingerprints and the four driver receipts. The
[negative controls](evidence/layout-assembly-tests.log) include a changed
relocation, omitted result, stale input and substituted baseline. They
also compare the table in the guide with the measured totals.

## How far the result goes

There are seven common entry points in two revisions on two compilers,
plus two column probes per compiler. Each of the four drivers checks the
expected seven dense values, an invalid lookup, dirty visibility, the
10-to-28 edit, fifteen growing prefixes, full buffers and a sparse
presence and absence case. The old and new dense record tests use the
same input and logical queries. The new heap spelling is checked against
the old one with a type assertion.

`bytes` counts only the entry. `local_bytes` follows direct PC-relative
and PLT relocations to functions in the same object, counting each body
once for that probe. It excludes constants, external implementations,
indirect targets, linker relaxation and startup code. Summing rows can
double count shared helpers. `calls` and `conditional_jumps` are static
instruction counts in the entry. The listing digest includes symbolic
relocations because unresolved machine bytes can have identical zero
placeholders. The evidence says nothing about elapsed time on another
machine. For measured workloads see [the stream study](frontier-performance.md).
