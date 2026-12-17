# Public contracts and evidence map

All names below are relative to `webcpp::bencode`. See
[the public entry point](source/include/webcpp/bencode.hpp) and
[the optional format](source/include/webcpp/bencode/codecs.hpp).
API spellings are provisional while the proposal remains a draft.

## Boost.JSON and Bencode

| Boost.JSON | Bencode | Semantic difference |
|---|---|---|
| value, kind | basic_value<A>, value, kind | Four alternatives, integer zero by default |
| int64, uint64 | integer, views::integer_view | Decimal digits retained, range checked on request |
| string | byte_string, views::byte_string_view | Counted octets, including NUL |
| array | list | Heterogeneous values with guarded structural mutation |
| object | dictionary | Unique, sorted binary keys and read-only pair iteration |
| value_ref | Direct constructors and checked insertions | No public transient reference type |
| parser, parse | parse, parse_prefix | Complete input and explicit suffix handling |
| basic_parser, stream_parser | basic_parser<H>, basic_stream_parser<A> | Callback events can split integers and strings |
| serializer, serialize | basic_serializer<V,Capacity>, serialize | Minimal canonical bytes, separate source access |
| storage_ptr and resources | Allocator, PMR, workspaces | Resource lifetime belongs to caller |
| value_from, value_to, try_value_to | value_from, value_to<T> | Fallible directions represented by result |
| error, parse_options | errc, diagnostic, parse_options, limits | Position, consumption, resource and framing information |
| null, bool and floating point | No native alternatives | Applications can define explicit wrapper types |
| No direct counterpart | views::parse_view, views::inspect_view | Exact encoded bytes and subtree warnings |

[Boost.JSON source study](research/boost.md) and [three codec comparisons](research/codecs.md)
record revisions, licenses and reasons for each adaptation.

## Parsing strategy matrix

| Need | Entry point | Source and boundary | What survives a successful read |
|---|---|---|---|
| Validate without building a tree | `validate_canonical` | Stable span, one strict document | Success or a diagnostic. A workspace error leaves validity undecided. |
| Edit a document | `parse` | Span or single-pass byte range, one strict document | Independent owning root. Keep its allocator resource alive. |
| Decode the header of a framed message | `parse_prefix` | Span, stop at the first complete root | Owned root and a byte count. The application can take the untouched suffix at that count. |
| Accept successive buffers into a tree | `stream_parser` | Disposable fragments, explicit `finish()` | An owned root available once via `release()`. |
| Process events in place | `read_all` | Stable span, selected framing | Progress and handler state. A paused one-shot call has no resumable cursor. |
| Control the pace of a stream | `basic_parser<H>` | Disposable fragments, caller tracks consumption | Parser state and progress. Handlers must copy any bytes they retain. |
| Read one top-level dictionary field | `views::find_view` | Stable contiguous bytes and an exact key | Whole-document validation and a borrowed byte interval. No token table. |
| Navigate or hash indexed fields | `views::parse_view` | Stable contiguous bytes, strict document | Index and child handles. A byte slice needs only its source after extraction. |
| Inspect a legacy spelling | `views::inspect_view` | Same storage, redundant length zeroes allowed | Original intervals and a warning on affected subtrees. Duplicate keys remain errors. |

For the same bytes `i1ei2e`, the document reader reports trailing input.
The prefix reader returns one and consumes three bytes. For `03:abc`,
inspection preserves six bytes and canonical serialization emits five.
See [the framing tests](source/test/unit/parse.cpp) and
[indexed reads](source/test/unit/views.cpp).

## STL compatibility matrix

| Object | Readable range contract | Representative operation | Lifetime boundary |
|---|---|---|---|
| `value`, `integer` | Regular value types, no implicit range of children | Structural equality or checked narrowing | Extract a typed container before traversal. |
| `byte_string` | Sized random access | Index or take the contiguous payload span | The span borrows its owner. |
| `list` | Common random access with constant references | `std::ranges::count_if`, reverse iteration | Growth can invalidate every position. |
| `dictionary` | Sized common range, at least bidirectional, constant pair references | Structured bindings, `std::views::keys` and `std::views::values` | Reacquire positions after structural edits. |
| `views::byte_string_view` | Borrowed contiguous range | Select a byte subspan | The descriptor needs the document, index and bytes. An extracted span needs only the bytes. |
| `views::list_view`, `views::dictionary_view` | Borrowed sized forward ranges with value descriptors | Compose `filter`, `take` and `transform` | Keep the document, index and bytes alive. |

The [owning](source/test/compile/dom.cpp) and [indexed](source/test/compile/views.cpp)
compile checks distinguish range categories from mutability. See the
[type conversion matrix](source/doc/conversion.adoc) for the separate
question of which C++ containers can become wire values.

## Concept matrix

C++ expressions below use lvalues unless specified. The source files contain
the complete requires-clauses. The caller must preserve lifetimes and the
implementer must satisfy the semantic laws in addition to syntax. Names of
test targets come from the [Jamfile](source/test/Jamfile).

| Public concept and associated types | Required expression and result | Contract, cost and consumer | Positive and negative evidence |
|---|---|---|---|
| `byte_input_range<R>`, `range_value_t<R>` is std::byte | input_range, dereference converts to one byte | Single pass in encounter order. The source lives for parse. O(N) iterator operations. | forward_list in contract, vector of int excluded in unit_foundation |
| `stable_byte_range<R>`, byte_input_range | borrowed, sized, contiguous, constructs bytes_view | Caller retains an unchanged address through every view. O(1) span creation for parse_view. | lvalue vector and span, negative_views_temporary |
| `value_like<V>`, kind and checked access results | `v.kind()`, four predicates, scalar views and child traversal | Exactly one kind. Test results before use. Readers borrow a live V or index. O(1) access before conversion. | DOM and value_view in contract and 15_generic, scalars alone lack accessors |
| `encoded_bytes_provider<V>`, bytes_view and source_range | `v.encoded_bytes()` and `v.source_range()` | Return original matching slice in O(1) while source and any required index live. Used before hashing. | value_view and owning value in contract |
| `event_handler_for<H>`, event, flow | `h(e) -> result<flow>` | One acknowledgment per event, borrowed fragments expire at return. Handler lives for parser. Callback cost belongs to H. | unit_events, negative_events |
| `byte_sink_for<S>`, bytes_view | `s.write(span) -> result<void>` | Whole fragment accepted or refused, no retained borrowed data. A copying sink is O(bytes). | span_sink, count_sink, negative_write_sink |
| `value_convertible<T,C>`, context-selected basic_value | `value_traits<T>::from(t,c)` returns a checked tree | Own the result, propagate the resource, visit each child. A flat dictionary may shift entries. | unit_conversion, negative_conversion_bool |
| `value_readable<T,V,C>`, application T | `value_traits<T>::read(v,c) -> result<T>` | Validate shape and ranges before returning. Borrowed outputs require a live tree. Cost is mapping-specific. | compile_conversion, negative_conversion_borrow |
| `value_writable<T,E,C>`, encoder E | `value_traits<T>::write(e,t,c) -> result<void>` | Write one ordered root. The object and context span the call. A measured write must replay identically. | unit_conversion_codecs and compile_conversion, read-only types excluded |

## Ownership, complexity and allocation matrix

N counts wire bytes, D open containers, T tokens, K active key bytes and M
immediate dictionary members. Work estimates assume bounded per-event work,
amortized vector growth and equal allocators for subtree transfer.

| Operation | Owner and invalidation | Work | Additional capacity |
|---|---|---|---|
| Stable validation | Input borrowed through return | O(N) worst case | D frames, no heap |
| Fragmented events | Caller may recycle each fragment after progress | O(N + calls + callbacks) | D frames and K bytes |
| DOM construction | Tree owns keys and children, caller retains resource | O(N + T) amortized on ordered input under the stated move assumptions | Tree and construction stack, pending decimal digits and growing byte strings on fragmented input |
| Select one top-level key | Result borrows the original source | O(N) worst case per call, including validation | D frames, no heap |
| Indexed read | Caller owns source, document owns or borrows table | O(N + T) | T records and D frames |
| Encoded slice | Extracted span only needs source | O(1) | No allocation |
| Dictionary lookup | Edits can invalidate all positions | DOM O(log M) comparisons, view up to M comparisons | Prefix bytes affect each comparison |
| Complete canonical write | Keep source unchanged across passes | O(N + T) | Fixed traversal stack, optional owned result |
| Pull serialization | Keep source steady through final read | O(N + T + calls) | Fixed traversal stack and caller buffer |
| Materialization | New owner can outlive index and bytes | Revalidate the slice once and build its tree | Independent allocator and scratch |

The [DOM matrix](source/doc/dom.adoc), [indexed ranges](source/doc/reading.adoc),
[event transitions](source/doc/events.adoc), [write destinations](source/doc/writing.adoc)
and [conversion table](source/doc/conversion.adoc) refine the contracts.
[Protocol coverage and exclusions](spec.md) and [measurement conditions](source/bench/README.md)
complete the review. The tables describe intended semantics and concrete
tests. Timing samples cannot prove asymptotic behavior.
