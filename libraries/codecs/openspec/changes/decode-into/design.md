## Context

An owning decode constructs a value and publishes only success. A receiving loop can
already own a record whose buffers and memory resources should survive many requests.
The same input grammar and error category must serve both uses.

## Goals and non-goals

Provide one complete conversion interface for six formats. Keep borrowed views, projection
and streaming local. No new byte-token protocol, secret destination policy, composition
fallback or transaction mechanism is introduced.

## Decisions

### D1. Explicit opt-in

The format specializes `value_codec<F, T>` with a static `decode_into(F const&, View, T&)`
returning `result<void>`. The view is a span of constant unsigned octets or a string view,
as selected by `output`. A hook may stand alone for a non-movable application type.
The declaration and the operation answer different questions. Check the format
concept and the existing direction rules of `value_formats` before looking for
the direct hook. A rejected composition must be queryable even if deducing an
inner decoder's result would fail. Use a discarded branch to avoid instantiating
that operation.

Using the owning operation's eligibility would exclude a non-movable
destination with only a direct hook. It could also admit a forbidden format when
a separate byte decoder accepts the destination as fixed storage.

Secret values and secret codecs are ineligible. They need a separate contract for
erasure of previous and partial contents.
Existing secret owning operations are unchanged.

Rejected decoding a temporary followed by assignment. It requires more operations on T,
can replace storage and can allocate twice. Rejected forwarding a format-local synonym.
It exposes two APIs and makes error precedence depend on the entry point.

### D2. One entry and one conversion

Codecs enters once, checks configuration and the shared input bound, then passes the
borrowed view and the caller's object directly to the hook. The input must be disjoint
from storage the hook may modify. A format implementing both operations can construct a
local object in its owning hook and call its direct hook internally. It must avoid a
second call through the public front door. A failed owning conversion returns only an
error. Exact sizing remains free of diagnostic side effects.

### D3. Reuse and errors

A preflight failure precedes modification. After dispatch a failure may leave newly
decoded fields, retained old fields or a shortened collection. A trailing byte can be
detected after a complete root was written. The destination remains valid and reusable.
Callers should process it only on success. No whole-value snapshot or rollback is required.
Format-specific errors retain their category and any attached diagnostic collector.
The adapter documents allocation errors and any propagating exceptions. The function
reflects the hook's exception specification.

Rejected an implicit backup of the entire destination. It adds a second object graph,
changes allocator behavior and cannot work for noncopyable records.

### D4. Input extent

A built-in character array normally ends at its first zero. A binary adapter whose
documents contain interior zeroes can opt into `requires_counted_input`. This makes an
ambiguous array call ill-formed in both typed operations. An explicitly sized string
view, byte span or byte container still passes all bytes. BSON uses this opt-in.
Globally changing character array semantics would break existing literal calls.

### D5. Check size saturation before span capacity

A value codec can refuse the size by returning `SIZE_MAX`. Owning output and
completion tokens already translate that sentinel to `input_too_long`.
The span path used to compare it with capacity first, incorrectly suggesting
that a larger buffer would succeed. After the existing configuration and
encoding checks, inspect the same size result once, before comparing it
with capacity. A valid size above capacity remains `output_too_small`.
Neither refusal invokes the writer. A separate counting traversal in the
format adapter would duplicate the Codecs check and repeat application work.

## Risks and trade-offs

A caller needing atomic publication uses the owning operation. Retained capacity can
keep a high-water mark. Successful decoding replaces the logical contents, including
removing stale collection elements. Reuse never promises that growth is free.

## Migration plan

Replace local complete reads with the direct operation when keeping an object and with
the owning operation otherwise. Replace complete writes with Codecs encoding. Select
a format adapter explicitly. Keep native APIs for chunking and borrowing. Migrate the
published CBOR namespace, includes, customization sites and build targets together at
the next incompatible release. Supply no aliases.
