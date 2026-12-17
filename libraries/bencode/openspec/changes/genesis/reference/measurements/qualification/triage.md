# Checking the static analysis findings

The [lint report](lint.md) counts diagnostics. This review follows
selected paths in the public headers at `1bd22d9`. It records the assumptions
to preserve in a correction. The checks remain enabled and the findings
remain open.

## Exceptions and state transitions

What happens when a caller moves bytes between unequal memory resources?
A move may have to allocate at the destination. A blanket `noexcept` on
[byte string assignment](../../source/include/webcpp/bencode/byte_string.hpp)
could terminate the program on a recoverable allocation failure.
[The DOM allocator test](../../source/test/unit/dom_allocator.cpp) exercises
resource changes inside a tree. The [additional probe](probe.cpp) checks
a standalone byte string. With Boost 1.92.0 and libstdc++ 14, the default
byte string has nonthrowing move assignment. The PMR version can throw.
The test checks both traits, successful transfer to another resource and,
with exceptions, a failed transfer to a resource that refuses allocations.
The caller catches `std::bad_alloc`.

The two [view lookups](../../source/include/webcpp/bencode/views/value.hpp)
check the conversion result before calling its arrow operator. The checked
object is local. The probe checks both wrong-kind calls and a missing key.
An explicit kind test followed by typed access could express the same
precondition without using a potentially throwing result accessor.
Retain the distinct errors for a missing key and a type mismatch.

The [reader](../../source/include/webcpp/bencode/detail/reader.hpp) calls
`reject` before returning its stored error on reentry or data after EOF.
That operation retains the first error or installs one. The probe confirms
that a nonempty write after finishing `0:` fails at offset 2, the next EOF
retains the error and a reset permits a new document. The indexed path
receives its stable input from [read_index](../../source/include/webcpp/bencode/validate.hpp).
Requiring the input at construction for this specialization would make that
obligation visible to the compiler.

The [DOM builder](../../source/include/webcpp/bencode/detail/build_value.hpp)
selects list or dictionary storage on the begin event. The reader delivers
a key before the corresponding value. Disposable input also has a scalar
begin event before any fragment or end, including an empty byte string.
Check these transitions against [events](../../source/test/unit/events.cpp)
and [fragmented reads](../../source/test/unit/parse.cpp) when changing the
optional storage.

## Depth, offsets and initialized ranges

- [Tree teardown](../../source/include/webcpp/bencode/value.hpp) has a static
  call cycle through `pop_back` and the destructor. The loop visits deeper
  children first, resetting a drained container to depth one before popping
  it. Parent pointers and copy paths are read only within the populated
  prefix. [The depth test](../../source/test/unit/dom.cpp) covers lists,
  mixed containers, copies, replacement at depth 256 and refusal of level 257.
- The reader initializes a frame on entry and fills key bytes before
  comparing them. Retain the live ranges across fragment boundaries.
  Recheck cost on small datagrams if a revision initializes full workspaces
  on every call.
- [Packed offsets](../../source/include/webcpp/bencode/views/index.hpp)
  use unsigned words. Some shifts and masks use signed literals. Review
  explicit unsigned widths against [the boundary suite](../../source/test/unit/views.cpp)
  at 524,287 and 524,288 children and around 64 MiB. The current size
  products fit the 32-bit `int` on the tested platforms.
- The [decimal conversion](../../source/include/webcpp/bencode/detail/dom_decimal.hpp)
  passes both ends to `std::from_chars` and checks complete consumption.
  The view tests include a decimal followed by its wire terminator and a
  conversion outside the destination range.

## Reproduce the additional probe

From `reference`, set the include roots as in the [native instructions](../../source/README.md).
The probe ran on Linux x86-64 with GCC 14.2, ASan, UBSan and leak detection.
Both modes passed. This is a separate check outside the b2 matrix.

```sh
set -e
out=$(mktemp -d)
for mode in on off; do
    set --
    if test "$mode" = off; then
        set -- -fno-exceptions "$WEBCPP_ROOT/tools/throw_exception.cpp"
    fi
    g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -O1 -no-pie \
        -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all \
        -Isource/include -I"$WEBCPP_ROOT/libs/config/include" -isystem "$BOOST_ROOT" \
        measurements/qualification/probe.cpp "$@" -o "$out/probe-$mode"
    ASAN_OPTIONS=detect_leaks=1 "$out/probe-$mode"
    echo "passed $mode"
done
```
