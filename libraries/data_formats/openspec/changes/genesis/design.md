## Context

The earlier format-family prototype generated aliases for separate libraries. The owner
chose a common library and corrected the final spelling to `data_formats`. The published
CBOR namespace changes at the next incompatible release. Codecs decision 31 now covers
both owning and direct complete reads.

## Goals and non-goals

Share a schema and executable examples, preserve native representations and isolate
optional dependencies. Wire stays usable by an unrelated format. The family supplies
neither a document model common to all six grammars nor a transport.

## Decisions

### D1. One owner and six components

Each component owns the real declarations under its directory and namespace. The root
header establishes configuration only. A program opts into grammar and adapter targets
individually. The conformance tests check transitive inclusion and exact encodings.

We rejected the generated alias facade because a specialization would still belong to
a different library and release. We rejected a mandatory umbrella import because a CSV
consumer would parse unrelated binary headers.

### D2. Shared implementation at the narrowest scope

Wire supplies format-independent schemas, traversal, event readers, sinks and forwarding.
The family owns component packaging, conformance fixtures and format integration. Each
component owns its recognizer, backing storage, budgets and encoding policy. Sharing a
generic grammar or forcing an intermediate DOM would limit native error and type fidelity.

### D3. Conversion and recovery

The Codecs adapter sends a complete read through the same typed handler used by the native
parser. The direct form fills the existing destination. It may reuse reserved storage and
may grow it. The owning form supplies fresh storage and publishes only success. Input must
remain stable and disjoint from writable storage. A failed direct read can leave a partial
value, including a completed first root when a trailing byte is detected. The default
incremental reader retains its existing assignment guarantees.

We rejected local complete conversion aliases because they duplicate overload sets,
error expectations and documentation. We rejected a temporary followed by assignment
because that can change the destination's storage and requires a movable value.

### D4. One CBOR event machine with separate delivery policies

The CBOR machine owns partial heads, open frames, UTF-8 state, error paths, offsets
and limits. The parser dispatches callbacks and remembers their suspension state.
The complete-buffer cursor requests one event directly. Sequence roots preserve
the absolute byte position and remaining work budget. Reset starts a new traversal.
The machine copies its live frames along with its phase, including when a parser
or cursor moves. Transferring only the frame storage would leave the source
in a partial phase without its matching frame. A parser still moves its
user-supplied handler under that handler's own contract. Both reset overloads
of the native cursor reject temporary owning ranges.

The first operation checks the stable policy. Incremental byte limits still apply
as bytes arrive. The structural scanner remains a separate traversal for views.

We rejected calling the push parser with a one-event handler for pull. That design
stored a second copy of the event and used callback suspension for every delivery.
We also rejected joining public string events to speed up typed conversion. Word
checks for contiguous ASCII runs preserve every fragment and encoded chunk boundary.
Fixed-capacity frame storage constructs only the active prefix. Rebuild consumers
that embed these types because their layouts and special member properties can change.

### D5. Consume events during delivery

CBOR, MessagePack, UBJSON and CSV accept event payloads whose storage
can change as soon as a visitor returns. Their event writers use the
ordinary sink operation so a queued packet owns the bytes. A parser can
reuse its timestamp buffer or the caller can refill the next block
without changing queued output. Direct operations and pull serializers
still lend stable application data. Copying every direct payload would
remove that useful fast path. Requiring a consumer to drain inside a
callback would invalidate deferred delivery.

MessagePack and UBJSON check the combined header and payload against the
output budget and a span or counting sink before publishing either part.
Local validation precedes writing. An arbitrary streaming sink can still
accept the first span and refuse the next. Only the accepted spans count.
Coalescing each token into a temporary buffer would duplicate large values
and still offer no rollback of earlier successful calls.

The event adapters target the documented component encoder types. Their
private entry points distinguish transient and stable payloads without new
public verbs. Custom types that only imitated public encoder operations
are outside that contract. Rebuild consumers of MessagePack encoders
because the representation of pending payload state changed.

## Risks and trade-offs

- Checked MSVC containers can still terminate if the resource accepts a proxy probe and
  then refuses the real proxy or a nonthrowing move. The probe does not reserve storage.
- Inline constexpr error categories follow the project rule. The known Homebrew GCC
  issue on macOS excludes that toolchain from performance and correctness evidence.
- Shared include roots make headers discoverable across components. Isolation is checked
  by actual inclusion and target dependencies.
- A text event in Bencode preserves octets and loses the source type distinction.

## Migration plan

1. Integrate Wire and the Codecs direct destination extension first.
2. Stage the family once as `libs/data_formats`, preserving the old CBOR implementation as
   a comparison point until the incompatible release.
3. Replace `<webcpp/cbor/...>`, `webcpp::cbor` and `/webcpp/cbor//wire` with
   `<webcpp/data_formats/cbor/...>`, `webcpp::data_formats::cbor` and
   `/webcpp/data_formats//cbor_wire`. Update specializations, exception switches and
   dependent code together. Rebuild all translation units because C++ mangled names change.
4. Replace prototype complete reads with `codecs::decode<T>` or `codecs::decode_into` and
   writes with `codecs::encode`. Keep views and incremental APIs for borrowed or chunked data.
5. Qualify the tree and present its release and superproject changes for owner review.

## Open questions

Release scheduling and the disposition of the unused repositories remain outside this
reference. The implementation makes no repository deletion or release decision.
