---
title: "webcpp::cbor: API and acceptance specification"
status: review-draft
created: 2026-12-06
kind: own
---

# webcpp::cbor: API and acceptance specification

This document consolidates the API direction agreed in the design discussion.
It is the detailed specification submitted for review, not an implementation,
an implementation plan, or a formally accepted OpenSpec genesis. Conversation
approval of the direction does not imply that every completion decision in
section 24 has already been individually reviewed.

The library implements CBOR itself. Other implementations are sources of test
cases and prior art, never runtime backends or public dependencies.

## 1. Purpose

webcpp::cbor reads, inspects, validates and writes CBOR for structured messages
and stored data. Primary applications include Jade-style RPC, WebAuthn and
COSE structures, and general binary serialization.

The library supports three complementary consumption patterns:

1. Materialize a caller-selected value type through webcpp::codecs.
2. Consume a stream of CBOR events through a parser or cursor.
3. Navigate immutable encoded data through borrowed views, discovering errors
   as the relevant data is examined.

The generic CBOR model is not reduced to the JSON model. A DOM adapter may
reject a value that the CBOR core can represent.

### 1.1 Goals

- A native, header-only C++20 implementation under Boost Software License 1.0.
- One set of internal wire-format rules shared by all public surfaces.
- Independent core, optional DOM and codecs integration.
- Explicit templates for handlers, sinks, traits and value customization.
- Structured errors as values, including deferred errors during iteration.
- No hidden payload copies or implicit materialization.
- User-controlled dynamic allocation wherever allocation is necessary.
- Byte-exact access to the input encoding.
- Acceptance evidence from RFCs, pinned external fixtures and our own API tests.

### 1.2 Non-goals

- A backend selection mechanism, port, or wrapper around another CBOR library.
- A third general-purpose owning DOM.
- Networking, asynchronous I/O, wallet operations or cryptographic verification.
- Implementing every registered CBOR tag's application semantics.
- An EDN parser or diagnostic-notation printer as a prerequisite for CBOR use.
- Implicit lossy conversion to JSON.
- A claim that every lazy iterator models a standard-library iterator concept.
- Automatic recovery after an unframed structural error.

### 1.3 Approaches considered

Directly specializing jsoncons traits would decouple the destination DOM but
retain jsoncons parser/visitor infrastructure. A public wrapper would preserve
API ownership but still require a backend. Both were rejected in favor of the
owner's explicit choice of an implementation of webcpp's own.

Eager structural validation remains available as an explicit operation. It is
not a prerequisite for obtaining a lazy view. An optional index supports
repeated queries and standard-library complexity guarantees without becoming
the default representation.

## 2. Decision register

| ID | Decision |
| --- | --- |
| D01 | Implement the CBOR wire format ourselves, without external CBOR backends. |
| D02 | Keep Boost.JSON, document and codecs out of core headers. |
| D03 | Use codecs::encode/decode for whole-value conversions. |
| D04 | Provide a generic encoder, incremental event parser, pull cursor and lazy views. |
| D05 | Put all view types and view operations in webcpp::cbor::views. |
| D06 | Put adapter types and factories in webcpp::cbor::adapters. |
| D07 | Do not re-export these names into the principal namespace. |
| D08 | Lazy iteration yields either a value or an owned diagnostic. |
| D09 | A structural iteration error is observable once, followed by end on increment. |
| D10 | Accessor conversion errors do not mutate or poison traversal. |
| D11 | Omit map_view::find; use iteration and algorithms with explicit validation policies. |
| D12 | The first encoder failure is sticky until reset. |
| D13 | Core results carry diagnostics; codecs adaptation preserves details before reducing them to error_code. |
| D14 | Support CBOR maps with arbitrary keys and distinguish text from bytes. |
| D15 | Preserve tags and original bytes; interpret tags explicitly. |
| D16 | Validate against RFCs and imported cases without depending on another CBOR runtime. |

Detailed defaults and signatures below are proposed completions of these
decisions. Section 24 identifies the significant ones.

## 3. Namespaces, headers and dependencies

### 3.1 Namespace ownership

| Namespace | Public content |
| --- | --- |
| webcpp::cbor | Common wire types, errors, options, traits, parser, cursor, encoder, format and value_traits |
| webcpp::cbor::views | Document/item/container/string views, traversal, validation of views, indexing and related helpers |
| webcpp::cbor::adapters | Diagnostic, context and DOM adapter types and factories |
| webcpp::codecs | Specializations of the existing value_codec customization point |

Specializations must be declared in the namespace required by the original
template. This is not a re-export of adapter implementation types.

The spelling `ondemand` is not part of the public namespace. Documentation may
describe the evaluation strategy as lazy or on demand.

### 3.2 Header layout

```text
webcpp/cbor.hpp
webcpp/cbor/config.hpp
webcpp/cbor/types.hpp
webcpp/cbor/error.hpp
webcpp/cbor/diagnostic.hpp
webcpp/cbor/options.hpp
webcpp/cbor/encoder.hpp
webcpp/cbor/parser.hpp
webcpp/cbor/cursor.hpp
webcpp/cbor/view.hpp
webcpp/cbor/views/index.hpp
webcpp/cbor/validate.hpp
webcpp/cbor/value_traits.hpp
webcpp/cbor/codecs.hpp
webcpp/cbor/adapters/diagnostics.hpp
webcpp/cbor/adapters/context.hpp
webcpp/cbor/adapters/boost_json.hpp
webcpp/cbor/adapters/document.hpp
```

The convenience header includes the core surfaces and documents its exclusions.
It does not include codecs, either DOM adapter, or an allocating sink adapter.
The public config header includes webcpp's configuration first.

The core may use established Boost and standard-library facilities. Own
implementation does not mean reimplementing result, containers, Unicode helpers
or numeric conversion facilities already suitable under the coding guidelines.

## 4. Common types and policy model

Declarations in this document are API synopses, not independently compilable
headers. Supporting aliases and constrained overloads are spelled out in the
sections that own them. All fallible operations are [[nodiscard]].

```cpp
namespace webcpp::cbor {

using bytes_view = std::span<std::uint8_t const>;
using writable_bytes = std::span<std::uint8_t>;

enum class kind {
    unsigned_integer, negative_integer,
    byte_string, text_string, array, map,
    boolean, null, undefined, floating_point, simple
};

struct integer {
    bool negative;
    std::uint64_t argument;
};

enum class float_width { binary16, binary32, binary64 };

struct float_bits {
    float_width width;
    std::uint64_t bits;
};

struct indefinite_t {};
inline constexpr indefinite_t indefinite{};

struct default_traits {
    static constexpr std::size_t max_depth = 64;
    static constexpr std::size_t max_tags_per_item = 64;
    static constexpr std::size_t diagnostic_path_capacity = 16;
};

}
```

For an integer, the mathematical value is argument when negative is false and
-1 - argument otherwise. This includes -2^64 without signed overflow.

float_bits stores the IEEE encoding in its low 16, 32 or 64 bits. Unused upper
bits must be zero. Inspecting or forwarding this representation must not load
a signaling NaN into a floating-point register.

Tags are not a replacement for kind. kind describes the untagged structural
value; the ordered tag sequence remains separately available.

Types with a configurable traits policy use a basic_ prefix. Default aliases
such as item_view name basic_item_view<default_traits>. Related container and
iterator types preserve the same traits. A view cannot increase its inherited
depth allowance when a child is opened.

Compile-time capacities define available fixed storage. Runtime limits may
tighten these capacities, never silently request a heap fallback.

## 5. Error and diagnostic model

### 5.1 Results

```cpp
template<class T, class Traits = default_traits>
using basic_result =
    boost::system::result<T, basic_diagnostic<Traits>>;

using diagnostic = basic_diagnostic<default_traits>;

template<class T>
using result = basic_result<T>;
```

No error caused by malformed input, invalid state, conversion, a configured
limit or insufficient caller storage is reported by an exception.

An unchecked call to a result's throwing value accessor is not the normal API
path. The implementation supplies the Boost.System customization needed for
rich-error throwing accessors when exceptions are enabled; no-exception builds
use the project's established failure mechanism for such misuse.

The library error category is `webcpp.cbor`. Published error enumerator values
are explicit and must not be reused. External storage/adapter errors preserve
their original error_code in the diagnostic.

### 5.2 Diagnostic representation

```cpp
enum class error_stage {
    syntax, text, conversion, validation, resource, output
};

enum class path_kind {
    array_element, map_key, map_value, string_chunk, embedded_item
};

struct path_component {
    path_kind kind;
    std::uint64_t index;
};

template<class Traits>
struct basic_diagnostic {
    boost::system::error_code code;
    error_stage stage;
    std::optional<std::size_t> offset;
    std::optional<std::size_t> item_offset;
    std::array<path_component,
               Traits::diagnostic_path_capacity> path;
    std::size_t path_size;
    bool path_truncated;
};
```

- Offsets are zero-based byte offsets in the operation's original input.
- For the incremental parser they are cumulative across input chunks.
- unexpected_eof points to the end of the final available input.
- item_offset points to the initial byte of the affected encoded item,
  including its leading tags when the failure concerns that tagged item.
- A root-level operation need not have a path component.
- Map indexes refer to entry positions, not decoded key strings.
- A missing map value uses map_value for the entry whose key was read.
- Syntax/resource failures involving an incomplete header still identify the
  offending item's start when that start is known.
- An encoding error can lack an input offset. Its structural path and the
  encoder's bytes_written() provide the relevant context; input and output
  offsets must not be conflated.
- On path overflow, preserve the root-most components and set path_truncated.
  Never replace the original error with a diagnostic-capacity error.

Diagnostics own their location metadata. They remain valid after the iterator,
parser, view or original buffer is destroyed. They do not own or retain
previews of input strings.

Message formatting is a separate fallible operation into caller-provided
character storage. Producing an error itself allocates nothing. A full path
may be reconstructed on the error path using a bounded scan rather than
stored in every item_view; any extra scan must obey the same read limits. If reconstruction would exceed the remaining budget, preserve
the primary code and offsets and mark the path truncated. Diagnostic enrichment
must never replace the original failure or restart an unlimited scan.

### 5.3 Error families

At minimum: unexpected_eof, reserved_additional_info, unexpected_break,
invalid_indefinite_length, invalid_string_chunk, invalid_simple_value,
invalid_utf8, trailing_data, type_mismatch, number_out_of_range,
non_contiguous, duplicate_key, invalid_tag_content, non_deterministic_encoding,
depth_limit, tag_limit, size_limit, workspace_too_small, output_too_small,
invalid_state, invalid_options and unsupported_representation.

The implementation must document which stage produces each code. The removed
map lookup API does not require a key_not_found error: standard search uses its
end result.

Within a traversal, report the first failure encountered in its defined
left-to-right execution. This is not a claim that a partial query discovers
the earliest failure anywhere in the entire document.

Configuration faults precede reading input. A decoded header that exceeds an
explicit limit reports that limit before attempting the oversized payload.

## 6. Read limits and validation

The runtime option shape is:

```cpp
struct read_options {
    std::optional<std::size_t> max_depth;
    std::optional<std::size_t> max_tags_per_item;
    std::size_t max_input_bytes = SIZE_MAX;
    std::size_t max_string_bytes = SIZE_MAX;
    std::uint64_t max_items = UINT64_MAX;
};

enum class key_equivalence { none, text, encoded };

struct validation_options {
    bool utf8 = true;
    bool known_tags = false;
    key_equivalence unique_keys = key_equivalence::none;
    std::optional<encoding_profile> profile;
};
```

Absent depth/tag options select Traits capacities. A runtime request above a
compile-time capacity is invalid_options, rather than being silently clamped.
A zero depth permits a scalar root and forbids opening a container; a zero tag
limit permits only untagged values. Input/string defaults impose no extra
application cap beyond representability and the available buffer.
Applications accepting untrusted messages should choose workload-specific caps.
max_items counts each examined data-item header, including tags, in a traversal;
payload fragments do not each count as items.

Structure is mandatory for validate; validation_options adds checks to it.
Size limits are expressed without narrowing uint64 CBOR arguments to size_t
before checking representability.

Counts, byte arithmetic and key/value pair arithmetic are overflow-checked.
An advertised count must not trigger eager allocation proportional to it.

A work counter is local to one traversal, not global mutable state shared by
all views. Starting a new traversal resets that operation's counter. The
application must account for total work when repeating queries.

Validation options select independent checks:

| Check | Contract |
| --- | --- |
| structure | Headers, payload extents, counts, breaks, chunks and complete tagged values |
| utf8 | Text payloads, independently for each encoded text chunk |
| known_tags | Semantics of the supported tag set, section 14 |
| unique_keys | Duplicate-key checks under the stated key-equivalence policy |
| encoding_profile | Requirements of the selected deterministic profile |

Default complete validation performs structure and UTF-8 checks. It does not
claim semantic validity of arbitrary tags, key uniqueness or protocol validity.
Those checks are explicitly selectable.

A uniqueness validator must state its equivalence relation. Initial adapters
require text keys and compare their full Unicode scalar sequence through valid
UTF-8, without normalization; differently chunked equal text keys are equal.
With unique_keys=text, every map being checked must have text keys. A nontext
key returns unsupported_representation rather than being skipped. Chunking
does not affect textual equality.

With unique_keys=encoded, all key kinds are supported, and equality means
identical complete encoded bytes including tags. This is an explicit wire
equality check, not a claim of semantic uniqueness for arbitrary CBOR values.
With none, no uniqueness assertion is made.

General arbitrary-key semantic equivalence is an extension, not silently
defined as byte equality.

Whole-document validation checks exactly one root and no trailing data.
Item validation checks that item only. Sequence validation permits any number
of complete consecutive roots, including zero.

## 7. Lazy document and sequence entry points

```cpp
namespace webcpp::cbor::views {

template<class Traits = default_traits>
basic_result<basic_document_view<Traits>, Traits>
read(bytes_view input, read_options options = {});

template<class Traits = default_traits>
basic_sequence_view<Traits>
sequence(bytes_view input, read_options options = {});

}
```

read checks configuration and input-size limits, then recognizes the root's
complete header and leading tag chain. It returns an error for an absent or
malformed root header. Recognizing a string header does not require its entire
payload to exist. Recognizing a container does not inspect all descendants.

A successful read returns document_view:

```cpp
item_view root() const noexcept;
result<void> validate(validation_options options = {}) const;
```

root returns the recognized value. It is not evidence of full validity.
validate scans the root and rejects trailing data.

sequence does not parse in its factory. Configuration or input faults are
delivered as its first error element. An empty valid input is an empty
sequence. Beginning a new iteration starts a new traversal.

A separate checked convenience is allowed:

```cpp
result<validated_item_view>
read_item(bytes_view input,
          read_options reads = {},
          validation_options validation = {});
```

It scans exactly one complete root and returns a view recording the completed
checks and exact encoded extent. It is intentionally eager. No function named
read silently switches to eager validation.

Accept only borrowed immutable input. Delete accidental overloads for
temporary owning containers where feasible. Explicitly constructing a span
from short-lived storage remains the caller's responsibility.

## 8. Item views and exact representation

```cpp
class item_view {
public:
    kind type() const noexcept;
    std::size_t offset() const noexcept;
    tag_range tags() const noexcept;

    result<integer> as_integer() const;
    result<std::int64_t> as_int64() const;
    result<std::uint64_t> as_uint64() const;
    result<float_bits> as_float_bits() const;
    result<double> as_double() const;
    result<bool> as_bool() const;
    result<std::uint8_t> as_simple() const;

    result<text_view> as_text() const;
    result<byte_string_view> as_bytes() const;
    result<array_view> as_array() const;
    result<map_view> as_map() const;

    result<bytes_view> encoded_bytes() const;
    result<void> validate(validation_options options = {}) const;
};
```

- Scalar accessors check kind and range. They do not round, stringify or infer
  a different type from an application expectation.
- as_double accepts CBOR floating-point values. Integer-to-float conversion is
  not implicit. Use float_bits when exact NaN payload/width matters.
- as_simple covers the unassigned simple values, not boolean, null or undefined.
- as_text/as_bytes recognize the string kind; payload and UTF-8 errors can be
  deferred to a content operation.
- as_array/as_map do not validate every descendant.
- Inspecting an underlying kind does not discard tags. Semantic conversion
  adapters must inspect or explicitly handle tags.
- encoded_bytes finds the complete extent, including tags. It can scan a
  subtree, fail, and cost linear time in the examined encoding.
- encoded_bytes verifies structural extent, not all semantic checks.
- Moving or destroying a view does not invalidate copies or previously
  returned views while the immutable backing buffer remains valid.

validated_item_view exposes the same typed access facilities and a nonfallible
encoded_bytes() returning its known span. It records which checks ran; it does
not imply that unknown tag semantics or an application schema were verified.

Views may memoize within one owned traversal state only if copies remain
independent and concurrent read-only use has no hidden mutable shared cache.
Default views themselves are immutable descriptors.

## 9. Arrays, maps and lazy iteration

```cpp
class array_view {
public:
    item_range items() const;
    item_iterator begin() const;
    item_sentinel end() const noexcept;

    result<item_view> at(std::size_t index) const;
    std::optional<std::uint64_t> declared_size() const noexcept;
    result<std::size_t> count() const;
};

struct entry_view {
    item_view key;
    item_view value;
};

class map_view {
public:
    entry_range entries() const;
    entry_iterator begin() const;
    entry_sentinel end() const noexcept;

    std::optional<std::uint64_t> declared_size() const noexcept;
    result<std::size_t> count() const;
};
```

Default aliases hide the corresponding basic_ types.

Dereferencing an array iterator produces result<item_view> by value.
Dereferencing a map iterator produces result<entry_view> by value.
Sequence iteration produces result<item_view> by value.

A map entry is delivered only when both key and value headers can be
recognized. Locating the value can require scanning the entire key. An entry
with a missing or malformed value header produces an error, not a partial pair.

The result is checked before destructuring:

```cpp
for (auto step : map.entries()) {
    if (!step)
        return step.error();

    auto [key, value] = *step;
    inspect(key, value);
}
```

map_view has no find, find_unique, contains or operator[] convenience.
Duplicate detection and lookup are separate algorithm/validation choices.
Iteration preserves order, duplicate entries and all key kinds.

at on an array is positional traversal. It returns number_out_of_range when
the requested position does not exist, and propagates any structural error
encountered while reaching it. It need not examine later elements.

declared_size is the header count, nullopt for indefinite containers. For maps
it counts pairs. It is not a claim that the advertised elements exist.
count scans to the end, reports errors and returns the actual count. No linear
operation is concealed behind a sized_range size() promise.

### 9.1 Iterator state machine

```text
unstarted -> value -> value -> ... -> end
                    |
                    +-------------> error -> end
```

begin prepares the first result. It may scan a key to produce a complete entry.
end only constructs a sentinel and never reads input.

Dereferencing returns the prepared result. Repeated dereferences do not
advance, reread malformed bytes or repeat effects.

Increment from a value locates its end as necessary and prepares the next
value or an error. Increment from an error transitions to end. End is not
dereferenceable or incrementable.

An error is yielded once per traversal, not once per document globally.
Repeated traversals may independently rediscover it.

If a delivered item is a container, recognizing its header does not promise
that its descendants are sound. Traversing it or skipping over it to reach a
sibling can discover an error. The parent must not silently treat failure to
skip as normal end.

A structural error terminates the affected traversal because the next item
boundary is no longer trustworthy. Conversion failure does not poison any
iterator. UTF-8 failure reported by an accessor also leaves structurally
locatable subsequent items accessible.

Exhausting a child range is not a substitute for checking document framing,
all unvisited text or tag semantics. Breaking early validates only examined
data. No destructor completes or validates abandoned traversal.

### 9.2 Copies and lifetime

Iterator copies carry independent positions and prepared results. Advancing
one does not change another. Item descriptors already obtained remain valid
across advancement.

This multipass-like behavior is not alone sufficient to claim forward_iterator:
section 10 also governs complexity and reference requirements.

No iterator points into a temporary parent view's mutable state. Payloads
remain borrowed from the original bytes. Default constructed iterators are
singular/end descriptors with only the documented comparisons permitted.

## 10. Algorithms, ordering and optional indexing

### 10.1 Lazy traversal and the STL

Use ordinary iteration for error-aware traversal. A lazy traversal that must
scan an arbitrarily large child to advance must not advertise standard
iterator conformance based only on passing syntactic concept checks.
The same caveat applies to begin doing a nonconstant scan.

In particular, changing iterator_category to input_iterator_tag does not
remove the standard's general operation-complexity expectations.

The lazy surface guarantees the documented C++ iteration syntax and independent
copies. Full standard-algorithm conformance is promised on indexed views.
Do not use std concept assertions as proof of semantic or complexity compliance.

An error-aware linear search can stop at either a match or an error. The
caller distinguishes those results. Filtering away errors and then reporting
absence is not a valid error-propagating lookup.

### 10.2 Index creation

```cpp
result<indexed_array_view>
array_view::indexed(index_workspace& workspace) const;

result<indexed_map_view>
map_view::indexed(index_workspace& workspace) const;
```

An index stores complete immediate-child or entry locations, not copied
payloads. Construction scans the container's structure and checks UTF-8 for
its descendants. Failure returns a diagnostic and no usable indexed view.
A workspace capacity failure is explicit; no hidden allocation is permitted.

The initial workspace is caller-owned typed storage, not a guess at an
alignment-sensitive byte layout. The public, complete index_record type supplies alignment and record storage.
index_workspace is constructed from std::span<index_record>. The overloads
views::measure_index(array_view) and views::measure_index(map_view) return
result<std::size_t> with the required record count and can themselves scan and
fail. Building an index with insufficient records fails even if no sizing
query was made. Records store relative offsets,
lengths and needed header metadata, not process-specific payload pointers.

An indexed view references both immutable input and immutable index records.
Both must outlive it and its iterators. Reusing the workspace invalidates those
indexed views, but not the original unindexed views.

Iteration delivers validated_item_view or checked entry pairs directly.
Type/range conversion and optional tag interpretation still return results.

The initial promised standard concepts are view, forward_range, common_range,
borrowed_range and sized_range. begin/end, increment, dereference and size are
constant time. Pointer arithmetic overflow and difference_type limits are
checked when building the index.

An implementation may add a separately documented random-access indexed view
if all required operations have the promised complexity. The base API does
not promise random access merely because an index exists.

### 10.3 Search and ordering

Prefer std::ranges::find/find_if and, on suitable indexed ranges,
std::ranges::lower_bound with explicit projections and comparators.

Sorted input must be partitioned under the actual comparison being used.
Encoded-byte deterministic order, length-first encoded order, textual order
and numeric order are different relations.

Binary search is not an error-discovery algorithm for a malformed lazy range:
it can skip elements and increments. Validate/index first for that use.
Logarithmic comparison count does not imply logarithmic traversal cost on
forward iterators.

Comparator/projection helpers, if shipped, belong to cbor::views. They must
state their accepted checked types and ordering. No result is implicitly
converted into a comparator boolean.

## 11. Text and byte-string views

```cpp
class text_view {
public:
    result<std::string_view> contiguous() const;
    text_chunk_range chunks() const;
    result<std::size_t> copy_to(std::span<char> output) const;
};

class byte_string_view {
public:
    result<bytes_view> contiguous() const;
    byte_chunk_range chunks() const;
    result<std::size_t> copy_to(writable_bytes output) const;
};
```

A definite string has one logical chunk, including an empty chunk for an empty
definite string. An indefinite string has its encoded chunks, which may
include empty chunks. A zero-chunk indefinite string is an empty chunk range.

contiguous on a definite string checks its full payload extent. Text also
checks UTF-8. An indefinite string returns non_contiguous; it never secretly
joins chunks, even if a particular input happens to contain one chunk.

Chunk iteration yields result<string_view> or result<bytes_view>. A text chunk
is delivered only after its extent and UTF-8 are checked. A multibyte UTF-8
character may span transport fragments but may not span distinct encoded
CBOR text chunks.

copy_to preflights structure, text validity where relevant and total size.
On any such error or insufficient output, it leaves output unchanged.
The caller must supply a nonoverlapping output region; in-place concatenation
is not part of this contract. Successful output is the concatenated content,
not the original CBOR headers.

Chunk access, payload access and explicit encoded_bytes serve different uses.
None implies tag interpretation.

## 12. Parser, events and incremental input

### 12.1 Handler model and construction

```cpp
enum class event_action { proceed, stop };

struct event_location {
    std::size_t offset;
    std::size_t item_offset;
};

template<class Handler, class Traits = default_traits>
class basic_parser {
public:
    explicit basic_parser(Handler handler, read_options options = {});
    Handler& handler() noexcept;
    Handler const& handler() const noexcept;
};
```

Handler is stored by value and may be move-only. It may itself contain explicit
references to caller storage. There is no required virtual base or
std::function. Invalid read options are reported by the first consuming
operation, not thrown by the constructor.

The exact callback vocabulary is below. Each callback returns
basic_result<event_action, Traits>. L denotes event_location, N denotes
std::uint64_t and C denotes std::optional<std::uint64_t>.

| Callback | Arguments after the callback name | Meaning |
| --- | --- | --- |
| on_document_begin | (L) | Start of this root, before tags |
| on_document_end | (L) | Root complete, before checking any external framing |
| on_tag | (N tag, L) | One tag, in encoded order |
| on_unsigned_integer | (N argument, L) | Major type 0 |
| on_negative_integer | (N argument, L) | Major type 1 argument, not a narrowed signed value |
| on_floating_point | (float_bits value, L) | Exact encoded bits and width |
| on_boolean | (bool value, L) | Boolean |
| on_null | (L) | Null |
| on_undefined | (L) | Undefined |
| on_simple | (std::uint8_t value, L) | Other legal simple value |
| on_begin_array | (C declared_items, L) | Definite count or nullopt |
| on_end_array | (N observed_items, L) | Complete array |
| on_begin_map | (C declared_pairs, L) | Definite pair count or nullopt |
| on_end_map | (N observed_pairs, L) | Complete map |
| on_begin_text | (C declared_bytes, L) | Whole text string |
| on_begin_text_chunk | (N declared_bytes, L) | One definite logical/encoded chunk |
| on_text_part | (std::string_view fragment, L) | Transport fragment within a chunk |
| on_end_text_chunk | (L) | End of that chunk |
| on_end_text | (N observed_bytes, L) | End of the whole string |
| on_begin_bytes | (C declared_bytes, L) | Whole byte string |
| on_begin_bytes_chunk | (N declared_bytes, L) | One definite logical/encoded chunk |
| on_bytes_part | (bytes_view fragment, L) | Transport fragment within a chunk |
| on_end_bytes_chunk | (L) | End of that chunk |
| on_end_bytes | (N observed_bytes, L) | End of the whole string |

All callbacks are required by the handler concept. A no-op handler adapter may
supply proceed defaults; any such adapter belongs to cbor::adapters.

For a definite string, there is one logical chunk using the same payload extent
as the string. For an indefinite string, each encoded chunk has its own begin
and end events. An empty definite string still has begin/end chunk events;
zero-length transport parts are not emitted. An empty indefinite string has no
chunk events. The stream therefore distinguishes transport fragments from
encoded chunk boundaries without buffering a whole string.

For begin/scalar/tag events, offset points to the initial byte of that event's
encoding. For payload parts, it points to the first fragment byte. End events
point immediately after the completed encoding, including a break when present.
Document end points immediately after its root. item_offset identifies the
enclosing affected item, including its leading tags, consistently with
diagnostics. For chunk events it identifies that chunk's header.

Map contents emit alternating ordinary key and value events, including nested
containers as keys. Tags precede their value; they are not completed values.
A definite declared count is never trusted as allocation advice.

### 12.2 Event views

The cursor presents the same callbacks as event_view values. The common
event_kind enumerator has one enumerator for each callback above, with the
on_ prefix removed.

event_view is a bounded copyable descriptor with kind, location and a tagged
payload. Each event's payload is exactly the non-location arguments of its
callback: no payload, uint64, optional<uint64>, uint8, bool, float_bits,
string_view or bytes_view. A tagged union/Boost.Variant2 representation is an
implementation choice, but the published type must offer kind-checked access
without reinterpretation or conversion.

The descriptor preserves raw float bits and source spans. It does not promise
to retain parser callback memory. The event_kind determines which payload
accessor is permitted; checked payload access returns type_mismatch on misuse.

### 12.3 Incremental operations and stopping

```cpp
enum class parse_status { need_input, item_complete, stopped };

struct parse_progress {
    std::size_t consumed;
    parse_status status;
};

result<parse_progress> write_some(bytes_view input);
result<void> finish();
void reset();
```

write_some processes one root at a time. It returns item_complete after
on_document_end succeeds with proceed, leaving trailing bytes unconsumed.
A sequence caller resets per root and feeds the remainder. A higher-level
adapter may automate that without hiding consumed counts.

A callback's stop is successful suspension after accepting that event. It
takes precedence over item_complete, including a stop on on_document_end.
The event is never redelivered. Resume with write_some, including an empty
span, to drain pending zero-byte end events or to observe item_complete.
A stop on document_end followed by write_some({}) returns item_complete with
consumed equal to zero.

Before returning need_input, the parser emits all pending events that require
no further input, unless a handler has stopped. A handler error poisons the
parser; later consuming operations return the first diagnostic until reset.

need_input is not unexpected_eof. finish asserts final input and invokes no
callbacks. It succeeds only after item_complete. If suspended in stopped
state, it returns invalid_state and poisons the parser; the caller must resume
first. Otherwise incomplete root state returns unexpected_eof at the cumulative
input length. Repeated successful finish succeeds. Further write_some after
completion requires reset.

Offsets advance by consumed bytes only. On error, the diagnostic offset is
authoritative; the caller cannot resume that failed parser without reset.
stop/resume does not advance the origin of the document.

The parser retains bounded partial header/UTF-8 state across calls. It does
not retain arbitrary payload spans after write_some returns. Payload references
are valid only during their callback unless the application separately owns
and preserves the original buffer.

Text parts may end within a UTF-8 sequence due to transport fragmentation.
They are provisional fragments; UTF-8 validity of a complete text chunk is
established before its on_end_text_chunk. A later invalid byte can therefore
invalidate a string for which the handler has seen earlier parts. DOM adapters
must not publish a completed value before the appropriate end events and
whole-operation success.

reset clears parser state and cumulative offsets but does not reset arbitrary
handler-owned output and calls no handler callback. A reusable DOM handler
initializes its operation on on_document_begin. To replace handler ownership,
construct another parser.


## 13. Pull cursor

```cpp
template<class Traits = default_traits>
class basic_cursor;

using bytes_cursor = basic_cursor<>;

// Complete immutable byte input:
bytes_cursor(bytes_view input, read_options options = {});

result<std::optional<event_view>> next();
```

A cursor uses the same scanner and event definitions as the parser.
An event value means progress; nullopt means normal end; an error is distinct.

For the initial complete-buffer cursor, one root is expected and trailing
data is reported before normal end. A separate sequence option permits
concatenated roots. Empty single-item input fails; empty sequence input ends.

The first cursor error is sticky until reset; next does not silently turn a
previous failure into successful end. This differs intentionally from the
range facade's error-element-then-end traversal contract.

event_view descriptor and any cursor scratch-backed data are valid until the
next advancement or reset. Payload spans borrowing the original complete
buffer may live longer only where explicitly documented. Consumers retaining
an event must copy its descriptor and satisfy those storage requirements.

The cursor does not require a DOM. Transport-fed cursor APIs are a future
extension; incremental input is initially provided by basic_parser.

## 14. Validation, tags and semantic helpers

The core recognizes all major types, legal simple values and floating-point
widths, definite and indefinite containers/strings, and tag chains.
Unknown tags are retained, not automatically rejected.

Optional semantic helpers initially cover:

- tags 2 and 3: positive/negative bignum byte-string magnitude;
- tag 4: decimal fraction, exponent and integer/bignum mantissa;
- tag 5: bigfloat, exponent and integer/bignum mantissa.

These helpers return views of the components and exact range-checked
conversions. They do not require a universal arbitrary-precision DOM.

The known_tags validation option checks the supported built-in set:
0, 1, 2, 3, 4, 5 and 24. Tag 0 requires its RFC 3339/RFC 4287 date-time
representation. Tag 1 requires an unsigned/negative integer or binary float,
not a tag-4 decimal. The generic check does not declare all negative or
nonfinite tag-1 values invalid: their application interpretation is separate.
The document date adapter can impose a finite representable date requirement.
Tags 4 and 5 require a two-element array, a native CBOR integer exponent and
an integer/bignum mantissa. Unknown tags remain opaque.

Tag 24 requires a byte string containing exactly one structurally complete
CBOR item. Validation traverses the logical concatenation of definite payload
chunks through a bounded fragment reader, without allocating a joined buffer.
The reader maps each logical position to the physical byte in the original
outer input. Embedded errors report that physical offset. An embedded EOF
points immediately after the last payload byte, before any enclosing break;
an empty payload points immediately after the outer byte-string opening header.
An embedded item's item_offset likewise maps its initial byte to the original
input.

Each embedded root appends path_component{embedded_item, 0}. Any nested
container path follows it. Entering each tag-24 payload consumes one level of
the inherited depth budget even if the outer item is a scalar, and all parsing
shares the operation's work budget. Nested embedded parsing uses explicit
bounded frames, not recursive C++ calls. Thus chains of embedded scalars cannot
bypass the depth limit.

A standalone tag validator must not claim to implement tags outside this set.
Protocol-specific restrictions and application schemas are separate.

Duplicate-key validation is explicit. The first release supplies the text-key
and encoded-key policies defined in section 6. General structural equivalence
of arbitrary complex keys is not implied by raw-byte comparison. Deterministic
key-order validation uses the selected profile's encoded ordering and rejects
equal adjacent encodings without claiming general semantic-key equivalence.

## 15. Encoding

### 15.1 Encoder and sink

```cpp
template<class Sink, class Traits = default_traits>
class basic_encoder;

using bytes_encoder = basic_encoder<span_sink>;
```

A sink accepts a byte span and reports success or an output diagnostic. The
encoder accounts for emitted bytes and performs checked size arithmetic.
Sink failures are not inferred from a silently truncated write.

Initial sinks are span_sink and counting_sink. An optional allocating sink
adapter in cbor::adapters owns a buffer using a caller-selected allocator.
Its pointer/storage rules follow the allocation guidelines.

The encoder is constructed with its storage explicitly:

```cpp
struct encoding_workspace {
    writable_bytes key_bytes;
};

basic_encoder(Sink sink,
              encode_options options = {},
              encoding_workspace workspace = {});
```

Sink is owned by value and may borrow caller storage. Options select the
encoding profile and resource limits. Invalid configuration is reported on
the first consuming operation. Per-container frames use Traits' bounded
internal capacity. key_bytes is the external arena for retained/comparison
key bytes in deterministic mode; general mode does not require it.

Every open deterministic map retains its previous completed key and the
current key material needed for comparison. A key that contains maps may
therefore require arena storage at several nesting levels simultaneously.
The caller controls total arena capacity, not merely maximum single-key size.
Insufficient storage yields workspace_too_small and a sticky failure.
The implementation may compact/reuse arena segments but may not allocate.
An empty map requires no key bytes.

The arena must remain exclusively available until finish or reset. It cannot
be rebound midway through an operation. A new-operation reset overload may
replace options and workspace as well as the sink.

### 15.2 Public operations

```cpp
result<void> unsigned_integer(std::uint64_t value);
result<void> negative_integer(std::uint64_t argument);
result<void> floating_point(float_bits value);
result<void> boolean(bool value);
result<void> null();
result<void> undefined();
result<void> simple(std::uint8_t value);
result<void> tag(std::uint64_t value);

result<void> text(std::string_view value);
result<void> bytes(bytes_view value);

result<void> begin_array(std::uint64_t size);
result<void> begin_array(indefinite_t);
result<void> end_array();
result<void> begin_map(std::uint64_t pairs);
result<void> begin_map(indefinite_t);
result<void> end_map();

result<void> begin_text(std::uint64_t bytes);
result<void> begin_text(indefinite_t);
result<void> text_part(std::string_view fragment);
result<void> begin_text_chunk(std::uint64_t bytes);
result<void> text_chunk(std::string_view value);
result<void> end_text_chunk();
result<void> end_text();

result<void> begin_bytes(std::uint64_t bytes);
result<void> begin_bytes(indefinite_t);
result<void> bytes_part(bytes_view fragment);
result<void> begin_bytes_chunk(std::uint64_t bytes);
result<void> bytes_chunk(bytes_view value);
result<void> end_bytes_chunk();
result<void> end_bytes();

result<std::size_t> finish();
std::size_t bytes_written() const noexcept;
```

The encoder checks container balance, definite counts, complete map pairs,
tagged values and legal simple-value codes. text and text_chunk validate UTF-8.
A tag is a prefix, not a completed value. A map key can be any complete item.

For a definite streaming string, begin_text(size)/begin_bytes(size) writes
the header, parts supply exactly that many payload bytes, and end_text/end_bytes
closes the string without a break. Parts can split a UTF-8 scalar; text
validation state spans parts.

For an indefinite string, begin_*_chunk(size), parts and end_*_chunk form one
definite encoded chunk. text_chunk/bytes_chunk are conveniences for a whole
chunk. Part writes outside an open chunk are invalid in indefinite mode.
UTF-8 state must be complete at every text chunk boundary. The final end
operation requires no open chunk and writes the break.

These operations allow streaming parser-to-encoder adaptation without buffering
a complete definite string. The parser's one logical chunk for a definite
string is represented by the string's own definite begin/end in the encoder
adapter, not by an extra encoded chunk header.

A successful finish requires exactly one root, no unclosed container/string
and no pending tag. It returns emitted byte count. Repeated successful finish
returns that count; writing after successful finish returns invalid_state.
Sequences are produced by independent encoder operations over an advancing
sink, rather than implicitly permitting multiple roots.

### 15.3 Sticky failure and reset

The first failure is stored. Later writes perform no output and return the
same diagnostic. finish also returns it. The existing prefix is not a completed
message and must not be treated as one.

reset clears structural/error state and restarts byte accounting. Reset must
explicitly bind a new or repositioned sink: reset(Sink replacement) retains
the current options and arena binding but clears arena usage. The overload
reset(Sink replacement, encode_options, encoding_workspace) rebinds all three.
A span encoder accepts a replacement output span through its sink conversion.
There is no generic promise to erase old bytes or rewind an external sink.

No retry of a failed write is implicit. Output transactionality at the entire
message level is the caller's buffer/commit responsibility.

### 15.4 Encoding profiles

```cpp
enum class encoding_profile {
    general,
    rfc8949_core_deterministic,
    rfc8949_length_first
};
```

General mode emits shortest integer/length/tag arguments. Explicit float_bits
preserves width and payload, and explicit indefinite containers are permitted.

The deterministic profiles follow their named RFC 8949 requirements, including
definite lengths, preferred numeric encodings and the selected map-key order.
They normalize finite floats to the shortest binary16/binary32/binary64
encoding that represents exactly the same value, including the sign of zero.
An integral float remains a float; it is not implicitly changed into an integer.
Infinity uses its shortest floating encoding.

For this library's two deterministic modes, the selected application policy
treats all NaNs as equivalent and emits the positive quiet binary16 NaN
f9 7e 00. Deterministic validation under these modes requires that NaN encoding.
This is an explicit narrowing choice permitted for a deterministic application,
not a statement that RFC 8949 forbids every other NaN payload. General mode
retains float_bits exactly. Test manifests distinguish general RFC acceptance
from this selected NaN policy.

Deterministic encoding does not silently discard unknown tags. High-level
numeric adapters choose their semantic tag/native representation before
encoding; raw tag operations preserve their requested tagged structure.

The low-level encoder checks that keys arrive in profile order; it does not
silently buffer and sort an arbitrary map. Comparing complete encoded keys
requires bounded/caller-provided key workspace. A missing or exhausted
workspace reports an explicit resource error.

DOM encoding may sort entries with explicit context workspace/allocator.
The output format options never imply an unbounded hidden allocation.

No flag named canonical is used without naming its actual profile.
CTAP-specific encoding rules are not claimed by selecting a generic RFC profile.

## 16. Value adaptation and codecs integration

### 16.1 Whole-value entry points

```cpp
#include <webcpp/cbor/adapters/boost_json.hpp>
#include <webcpp/cbor/adapters/document.hpp>

namespace cbor = webcpp::cbor;
namespace codecs = webcpp::codecs;

using document = webcpp::document::basic_document<>;

cbor::format fmt;

auto encoded = codecs::encode(fmt, json_value);
auto decoded_json =
    codecs::decode<boost::json::value>(fmt, input);
auto decoded_document =
    codecs::decode<document>(fmt, input);
```

There is no synonymous cbor::decode<T> or cbor::encode whole-value API.
The low-level encoder operations and views::read have different responsibilities.

format is the default configured CBOR format type. basic_format<Context,
Traits> carries options and a concrete context without virtual dispatch.

### 16.2 Customization

```cpp
namespace webcpp::cbor {

template<class T>
struct value_traits;

// A specialization supplies the supported directions:
//
// template<class Encoder, class Context>
// static result<void>
// write(Encoder&, T const&, Context const&);
//
// template<class Reader, class Context>
// static result<T>
// read(Reader&, Context const&);

}
```

Reader is the documented pull-event-reader concept. Encoder is the documented
event-writing concept. The default aliases are shown; custom traits preserve
their diagnostic type through the corresponding basic_result.

A specialization can support writing, reading, or both. The bridge constrains
unsupported directions at compile time. It never instantiates a temporary
jsoncons::json, Boost.JSON value or JSON string as a universal intermediate.

The bridge specializes codecs::value_codec<Format, T>, following its exact
output_kind, encoded_size, encode and decode contract. Where a type declares
codecs::value_formats, registration must respect that declaration rather than
replace another library's format list.

encoded_size uses checked counting and follows codecs' documented saturation
and invalid-input size rules. A size-only pass cannot publish a diagnostic as
though encoding had completed. The actual encode reports content errors.
A deterministic counting pass must use the same policies as writing.

### 16.3 Context adapters

```cpp
namespace webcpp::cbor::adapters {

auto with_context(Format format, Context context);

struct boost_json_context;
template<class Traits, class Storage>
struct document_context;

}
```

with_context produces a configured format type, not global mutable settings.
The context supplies DOM storage, temporary workspace, mapping policy and
resource limits as needed. Format options remain distinct from sink/output
allocation.

Boost.JSON context carries storage_ptr. Document context explicitly selects
owned-document capacity or external backing storage. External storage must
outlive the returned document. A failed external build does not publish a
partially initialized document; the scratch image can have been modified and
must be reformatted before reuse.

Encoding output allocation follows codecs' existing tokens/allocator forms.
A byte-output allocator does not implicitly become the allocator for a
decoded DOM.

### 16.4 Diagnostic adapter

```cpp
namespace webcpp::cbor::adapters {

template<class Format>
class diagnostic_adapter;

template<class Format>
auto with_diagnostics(
    Format format,
    std::optional<typename Format::diagnostic_type>& output);

}
```

Every CBOR format and adapter exposes traits_type and diagnostic_type, with
diagnostic_type equal to basic_diagnostic<traits_type>. Wrappers preserve both
aliases. The collector must match that type exactly; no implicit narrowing of
a custom diagnostic path capacity is permitted.

The adapter captures a native CBOR diagnostic before the bridge reduces it to
the error_code required by the existing codecs result contract.

At the start of a public adapted conversion, the collector is cleared. On
native CBOR failure it receives a complete copy. On success it remains empty.
Codecs-origin errors that occur outside the CBOR bridge can have no CBOR
location; the returned error_code remains authoritative.

Clearing must occur once at the public operation boundary, including failures
during preflight, not opportunistically during a size calculation. A narrow
codecs operation-entry hook is a required integration dependency of this
adapter, because the current value_codec contract alone cannot guarantee
observation of early core rejection.

The hook belongs to codecs rather than the CBOR namespace. It is invoked once
for each public encode/decode call before configuration checks, preflight,
result-token preparation or allocation, including explicit-buffer overloads.
It is noexcept and may reset caller-owned operation state without reading
input. Internal counting/writing phases do not invoke it again. A standalone
encoded_size query is not a conversion and does not clear the collector.
The CBOR implementation of the hook only clears the collector; it cannot mask
core errors. Composed format adapters forward operation entry exactly once.

Defining and testing that generic hook is part of the codecs integration work.
The diagnostic adapter must not ship with the promised clearing contract until
early-rejection and nested-adapter acceptance tests pass. This requirement is
explicitly a small codecs API addition, not an already-existing capability.

with_context and with_diagnostics compose in either order and preserve the
underlying format's options and supported value pairs. Diagnostic collection
does not require a dynamic allocation. A collector may not be used by concurrent
conversions.

The native CBOR API already returns diagnostics and does not need this adapter.

## 17. Built-in DOM mappings

Default adapters are strict. No implicit base64, decimal rounding, stringified
integer keys or discarded tags is permitted.

| CBOR/input feature | Boost.JSON | document |
| --- | --- | --- |
| Untagged null/bool/text | Natural corresponding value | Natural corresponding value |
| Arrays and text-key maps | Natural value, duplicate keys rejected | Natural value, duplicate keys rejected |
| Nontext map keys | unsupported_representation | unsupported_representation |
| Byte strings | unsupported_representation by default | Native bytes value |
| Signed/unsigned integers | Exact native range or error | Exact configured numeric representation or error |
| Binary floats | Exact numeric value when representable; preserve signed zero where supported | Exact configured representation or error |
| Decimal fraction tag 4 | Unsupported by default | Exact decimal conversion when supported |
| Unknown/unmapped tags | unsupported_representation | unsupported_representation |
| Undefined/simple values | Unsupported by default | Unsupported where the configured document cannot represent them |
| Root requested as object | Require a representable map | Governed by destination type |

A number's semantic value and its original wire encoding are different
guarantees. DOM roundtrip does not promise float width, NaN payload, tag layout,
key encoding or original byte identity.

The default document adapter uses its configured traits. Its decimal128
representation must not receive a value via an intermediate double.
Encoding finite decimals uses integer encoding when the selected policy
preserves its required semantics, otherwise tag 4 with exact exponent and
integer/bignum mantissa. No decimal exponent/significance may be silently lost.

Date mapping is explicit in document_context. The initial exact mapping
uses tag 0 with a UTC RFC 3339 representation retaining milliseconds. Values
outside that representation's supported year/date range are rejected.
An optional epoch_seconds_exact mapping uses tag 1 only with a native integer
or an exactly representable binary float. It rejects a date whose exact epoch
seconds cannot be represented that way; it never places tag 4 inside tag 1.
Incoming enabled date representations must be finite and exactly representable
at the document's precision; fractional loss or unsupported leap-second
interpretation is an error. Date conversion is disabled unless explicitly
selected in document_context.

Materialization consumes and validates the whole requested root and rejects
trailing data. Partial view access has a different contract.

The initially supported pairs include boost::json::value, object and array;
document's owned/external basic_document forms where a construction context is
available; and readable document handles for encoding. Each supported pair
must have a documented type mapping and tests.

## 18. Allocation, portability and concurrency

The complete-buffer view core, bounded scanners, diagnostic creation, span
encoder and counting sink allocate nothing. Counted-allocation tests prove
this, including error paths and maximum supported depth.

Optional storage-owning structures take an allocator. Structures intended for
sharing store relative offsets or allocator pointer types. Runtime contexts,
parser handlers and borrowed view descriptors are process-local.

The encoded CBOR buffer is address-independent. A process opening it elsewhere
reconstructs local view descriptors. A portable serialized index is not part
of the first-release format; raw C++ index_record layout is not a stable
cross-architecture serialization.

Input remains immutable while views exist. Independent views/traversals can be
used concurrently when their backing data and options remain immutable.
Parsers, cursors, encoders, mutable workspaces and diagnostic collectors require
external synchronization or separate instances.

Traits capacity bounds may be changed at compile time. Runtime limits cannot
silently allocate when capacities are exceeded. The implementation uses explicit
bounded traversal stacks, not recursive descent on the C++ call stack.

All integer/pointer arithmetic must work on wasm32 and 64-bit native targets.
Custom allocators may throw according to their own documented contract; the
library does not label such operations noexcept merely because syntax errors
use result. Exception-disabled builds use webcpp's configured allocator
failure behavior.

## 19. Acceptance fixture sources

The following are sources of data and test ideas, not runtime dependencies.

| Source | Intended coverage |
| --- | --- |
| RFC 8949 Appendix A | Basic encoded examples and boundary values |
| RFC 8949 Appendix F | Well-formedness failures and truncation categories |
| CBOR WG tests/rfc8949-appendixA | Machine-readable examples by major type |
| CBOR WG tests/rfc8949/good.edn and bad.edn | Positive and negative cases |
| CBOR WG tests/spike | Additional representation combinations |
| QCBOR test/not_well_formed_cbor.h | Malformed structures, chunks, breaks and arguments |
| TinyCBOR tests/parser/data.cpp and tst_parser.cpp | Numeric, UTF-8, chunking and parser edge cases |
| jsoncons cbor_compliance_tests.cpp | RFC-related malformed cases |
| jsoncons cbor_ondemand_tests.cpp | Views, lifetime expectations, offsets and typed access scenarios |
| WebAuthn test vectors | attestationObject and embedded credential structures |
| COSE WG examples | Tagged structures, byte strings and integer-key maps |
| RFC 8392 Appendix A | CWT message examples |
| Jade RPC documentation/tests | Application message fixtures without hardware dependency |

The inspected CBOR WG snapshot is
`7e84843b646676a715d4da21c719f263e4c43440`.
The older cbor/test-vectors appendix_a.json contains 82 entries and describes
its origin as RFC 7049; it is supplementary, not the primary conformance suite.

The inspected QCBOR malformed header declares 122 fixtures before build-option
filtering. Import must record the selected configuration and exact source pin.

### 19.1 Import manifest

Every imported fixture records:

- source URL and immutable repository commit, or RFC section;
- upstream identifier and original bytes;
- license/attribution and transformation history;
- expected semantic value, event trace or rejection;
- validation layer/profile that makes the expectation applicable;
- roundtrip expectation separately from semantic equivalence;
- our expected error code/offset where the source does not specify them;
- any intentional deviation, with a reason and a test that detects changes.

Do not blindly inherit another implementation's numeric limits, error names,
tag interpretation or duplicate policy.

Bad inputs must be classified: syntax, UTF-8, tag semantics, profile, mapping
or application schema. A lazy read is not required to reject a descendant
failure before examining it.

### 19.2 Independent expectations

The CBOR WG corpus ships EDN and CBOR forms with encoded, decoded, fail and
roundtrip fields. Use an offline preparation step to produce reviewed static
fixtures without requiring an EDN parser in the product.

The acceptance runner must not use only our decoder to deserialize both input
and expected values. That can repeat one bug on both sides of a comparison.
Expected values/events use a typed fixture representation with integers as
exact strings or fixed fields, byte strings as hex, floats as width/bits, tags
as ordered lists, and maps as ordered entry lists.

Imported fixture generation may use independent tools. The resulting runtime
acceptance suite does not require another CBOR implementation. Generated files
are regenerated, never manually patched.

NaN payloads, negative zero, alternative widths and indefinite forms need
explicit expectations. Byte-identical re-encoding is asserted only for the
selected mode and vectors that require it, never for every semantic roundtrip.

## 20. Executable acceptance requirements

These scenarios are mandatory contracts, not claims of tests already run.

### A01: Deferred scalar truncation

Given input 83 01 02 18, views::read succeeds and recognizes the root array.
Iteration yields uint 1, uint 2, then unexpected_eof with offset 4 and
item_offset 3. The next increment reaches end. Repeated dereference of the
error returns the same diagnostic.

### A02: Deferred nested truncation

Given 82 81 18, the outer array can yield the first nested array header.
Walking that child discovers unexpected_eof at offset 3, item_offset 2.
Skipping the child to reach the next outer element also reports a structural
error instead of normal end. These independent traversals may report it twice.

### A03: Accessor errors do not poison iteration

Given a well-formed array containing a text and then an integer, as_uint64 on
the text returns type_mismatch. Advancing the original iterator still reaches
the integer.

### A04: Framing differs from sequence traversal

Given 01 02, views::read can expose the first root. document.validate rejects
trailing_data at offset 1. views::sequence yields both integers and normal end.
Empty input fails document read at offset 0 and is an empty sequence.

### A05: Missing map value

An indefinite map ending after a key yields a diagnostic identifying that
entry's value position. It never yields a successful partial entry_view.

### A06: Saved diagnostics and views

A copied diagnostic survives source-buffer destruction and formats the same
code/location. A saved item_view survives iterator advancement while its input
remains alive. Tests do not access a view after destroying its input.

### A07: Early termination remains partial

Stopping after a valid first element of a malformed container does not claim
the container is valid. Explicit validation discovers the later fault.

### A08: Key preservation and algorithms

Map traversal preserves text, positive/negative integer, byte-string and
composite keys and duplicate entries. No lookup member is required.
Indexed search examples use standard algorithms and the correct comparator.
A nontext key is rejected by a strict JSON adapter, not by core traversal.

### A09: Strings and chunks

Test definite, indefinite, empty and empty-chunk strings. Mixed chunk kinds,
nested indefinite chunks and missing breaks fail. A UTF-8 scalar split across
transport writes succeeds; the same scalar split across encoded text chunks
fails UTF-8 validation. contiguous never performs an implicit join.

### A10: Bounds and allocation

Depth/tag counts at the configured limit succeed; exceeding it fails.
Huge advertised lengths/counts do not overflow, allocate proportionally or
read beyond input. All default no-allocation paths remain allocation-free,
including errors and path truncation.

### A11: Index contracts

Index construction either yields a usable checked view or reports failure.
Exhausted workspace performs no heap fallback. Indexed iterator concept tests,
independent-copy tests and measured operation bounds support advertised
semantics. Reusing workspace is documented as invalidating indexed views.

### A12: Encoder state

Trigger a first failure, then attempt multiple writes and finish. Output does
not change after the first failure and the same diagnostic is returned.
Reset with a fresh sink clears the failure and byte count.
Unclosed maps, odd pair counts, unfinished tags and count mismatches fail.

### A13: Numeric exactness

Cover every integer width boundary, UINT64_MAX, INT64_MIN and -2^64.
Cover all 65,536 binary16 bit patterns through the raw-bit path, selected
binary32/64 edge patterns, signed zeros, infinities, quiet/signaling NaNs and
payload preservation. Typed conversions check range without undefined casts.
Profile normalization has separate expected bytes.

### A14: Parser chunk boundaries

For each bounded fixture, feed every two-part split, byte-at-a-time input and
selected multipart splits. Semantic events and final diagnostic offsets agree
with the unsplit run, allowing only transport-part events to differ.
Incomplete chunks produce need_input until finish declares EOF.
stop/resume neither duplicates nor loses an event.

### A15: DOM and codecs

Roundtrip supported Boost.JSON and document values without intermediate JSON.
Exercise all unsupported mappings, duplicate keys, decimal precision, external
document capacity and custom storage. Diagnostic collection is cleared on
success and on early failed operations, and receives native diagnostics before
error-code reduction. Adapter composition order does not change semantics.

### A16: Profile and semantic layers

A structurally valid nonpreferred encoding is accepted generally and rejected
by a selected deterministic validator. Unknown tags survive views. Invalid
known-tag content fails only the corresponding semantic validation/conversion.
Profile key order is tested independently of decoded textual/numeric order.

### A17: Embedded offsets and semantic depth

Tag-24 payloads in definite and indefinite byte strings report physical offsets
in the original message, including a fault split across outer chunks.
Embedded EOF excludes an outer break. Nested embedded scalar chains consume
depth even without container nesting. Empty embedded input fails at the
defined outer content position. Parsing requires no concatenation allocation.

### A18: Cross-surface agreement

For complete valid inputs, parser events, cursor events, view traversal and
materialization agree on the applicable model. For errors, fully exercising
each surface agrees on error family and defined source location, allowing
documented timing differences between lazy and eager operations.

## 21. Robustness, fuzzing and portability evidence

The suite includes deterministic mutation/truncation generators and fuzz
targets for header scanning, nested traversal, chunk processing, parser input
splits, embedded payloads, encoder state and DOM bridges.

Every proper prefix of a complete single-item fixture must fail complete
single-item validation; the error need not always be unexpected_eof because
a configured resource limit or earlier structural fault can take precedence.
Sequences use their own prefix expectations.

Metamorphic properties include equivalent definite/indefinite structures,
semantics under preferred re-encoding, parser split invariance, repeated-view
invariance and raw float/encoded-byte preservation.

The required build/runtime matrix follows webcpp's current lanes: native and
wasm32 environments, exception-enabled and exception-disabled builds, and
sanitizers on supported native lanes. Counted allocators verify memory routing.
No unrun platform is reported as passing.

A malformed input must never cause an out-of-bounds access, signed overflow,
infinite scan, unbounded recursion, or resource consumption beyond the configured
operation limits. Fuzz findings become stable named regression fixtures.

## 22. Complexity and observable behavior summary

| Operation | Expected cost and failure behavior |
| --- | --- |
| views::read | Root header/tag recognition; bounded by tag limit; may fail immediately |
| Scalar typed access | Constant bounded work after header recognition; range/type errors |
| encoded_bytes on lazy container | Linear in examined subtree; may fail |
| Lazy iterator advancement | Linear in skipped structure in the worst case; may prepare error |
| Array at | Sequential traversal to the requested position |
| declared_size | Constant time; untrusted header count |
| count | Full container structural traversal |
| Index construction | Full structural/UTF-8 pass plus record storage |
| Indexed begin/end/advance/dereference/size | Constant time under its documented contract |
| String copy | Linear validation/count pass plus copy; caller storage |
| Full validation | At least one full selected-check pass; key checks have separately documented costs |
| DOM encoding | Counting/writing passes, with explicit sorting costs for deterministic maps |
| DOM decoding | Complete parse plus destination construction |

No performance claim assumes that a sequence of two large nested containers
has the same scan cost as two scalar values. Benchmarks report both payload
size and structural item count.

## 23. Risks and implementation constraints

- Lazy success must not be mistaken for whole-message validity.
- Core syntax, UTF-8, tag semantics, deterministic profiles and DOM mapping
  must remain separate error/acceptance layers.
- A copied view must not accidentally retain a pointer to a temporary parser,
  parent range or diagnostic scratch buffer.
- Indexing must not impose a hidden DOM or heap dependency on ordinary views.
- Error-aware iteration is not transparently equivalent to a range of values
  for every standard algorithm.
- The codecs diagnostic boundary must be proven, especially preflight paths.
- Deterministic key handling requires real workspace and an explicit order.
- Default document precision differs from binary float precision.
- Raw CBOR bytes may matter for signatures; decode/re-encode is not an identity
  operation unless the selected contract explicitly proves it.

There is no migration of an existing cbor public API. Subsequent formal
OpenSpec work should derive its requirements and scenarios from this reviewed
document and keep implementation tasks separate.

## 24. Completion decisions for this review

These details complete the agreed direction and are visible review choices:

1. Default fixed capacities: depth 64, tags per item 64, diagnostic path 16.
2. views::read is lazy; read_item is an explicitly checked convenience.
3. as_double accepts floats, not implicit integer conversion.
4. Cursor error state is sticky; a range emits its error once then ends.
5. Definite strings expose one logical chunk, including empty strings.
6. String copy is preflighted and requires nonoverlapping output.
7. The base checked index promises forward, not random-access, iteration.
8. Known-tag checking is limited to an explicitly named built-in set.
9. General arbitrary-composite-key equivalence is not included in the initial
   uniqueness validator.
10. Low-level deterministic encoding verifies order instead of silently sorting.
11. Encoder reset explicitly receives a replacement/repositioned sink.
12. The codecs diagnostic adapter requires a narrow operation-entry hook
    to meet its clearing contract, including early core failures. This is an
    explicit codecs integration addition, not a CBOR backend.
13. Document date mapping is opt-in and exact: tag 0 preserves milliseconds;
    an optional tag-1 mode rejects values that binary epoch seconds cannot
    represent exactly.
14. No transport-fed cursor API is required initially; parser supplies
    incremental input.
15. Runtime limits are per traversal, not shared mutable global query budgets.
16. Parser stop takes precedence over completion; resume drains pending events,
    and finish does not invoke callbacks.
17. The deterministic modes select one positive quiet binary16 NaN encoding;
    this is a declared application policy beyond accepting arbitrary NaNs.
18. Tag-24 validation maps fragmented embedded positions back to original
    input and consumes an inherited depth level per embedded root.
19. Custom-traits diagnostic collectors match the format's diagnostic_type
    without implicit narrowing.
20. Streaming definite strings have part-writing operations in the encoder.

No backend choice, map_view::find, principal-namespace adapter factory or
principal-namespace view factory is an open question.

Implementation freedom includes scanner layout, internal reuse boundaries,
compact offset representation, stack frame encoding, test-runner language and
fixture generation tooling, provided the contracts and evidence above hold.

## 25. References

- [RFC 8949](https://www.rfc-editor.org/rfc/rfc8949.html),
  especially sections 3, 4.2, 5.3 and Appendices A and F.
- [RFC 8742: CBOR Sequences](https://www.rfc-editor.org/rfc/rfc8742.html).
- [RFC 8392 Appendix A](https://www.rfc-editor.org/rfc/rfc8392.html#appendix-A).
- [CBOR WG test vectors, pinned snapshot](https://github.com/cbor-wg/cbor-test-vectors/tree/7e84843b646676a715d4da21c719f263e4c43440).
- [CBOR WG corpus format](https://github.com/cbor-wg/cbor-test-vectors/blob/7e84843b646676a715d4da21c719f263e4c43440/README.md).
- [Older machine-readable Appendix A vectors](https://github.com/cbor/test-vectors).
- [QCBOR malformed inputs](https://github.com/laurencelundblade/QCBOR/blob/master/test/not_well_formed_cbor.h).
- [TinyCBOR parser cases](https://github.com/intel/tinycbor/tree/main/tests/parser).
- [jsoncons CBOR tests](https://github.com/danielaparker/jsoncons/tree/master/test/cbor/src).
- [WebAuthn test vectors](https://www.w3.org/TR/webauthn-3/#sctn-test-vectors).
- [WebAuthn generators](https://github.com/w3c/webauthn/tree/main/test-vectors).
- [COSE WG examples](https://github.com/cose-wg/Examples).
- [Jade RPC documentation](https://github.com/Blockstream/Jade/blob/master/docs/index.rst).
- [C++20 iterator requirements](https://timsong-cpp.github.io/cppwp/n4861/iterator.requirements.general).
- [C++20 forward iterators](https://timsong-cpp.github.io/cppwp/n4861/iterator.concept.forward).
- [C++20 ranges](https://timsong-cpp.github.io/cppwp/n4861/range.range).
- [Boost.System result](https://github.com/boostorg/system/blob/develop/include/boost/system/result.hpp).
- [webcpp codecs contract](https://github.com/webcpporg/codecs/blob/main/include/webcpp/codecs/detail/core/contract.hpp).
- [webcpp coding guidelines](https://github.com/webcpporg/webcpp/blob/main/CODING-GUIDELINES.md).

External moving links identify research sources, not an import manifest.
Every fixture actually imported during implementation must acquire an immutable
pin and its applicable notices before it becomes acceptance evidence.
