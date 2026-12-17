# Comparing the two value interfaces

**Interface review, 17 December 2026.** This is the original comparison that informed the design. The [implementation notes](../design.md), [current contract](../specs/cbor/spec.md) and [verified examples](source/example/) record the decisions that followed.

The goal is to keep familiar C++ expressions working where the data has the same meaning. The most important choices are whether a numeric accessor can return a reference, how to distinguish a map key from an array index, and how to represent text separately from bytes. [Boost.JSON reference](https://www.boost.org/latest/libs/json/doc/html/ref/value.html) · [Pinned header](https://github.com/boostorg/json/blob/053d6ae58d5d593fa4fb9ab3194bb08b88d6a09a/include/boost/json/value.hpp)

`js` denotes `boost::json`, `cb` denotes `webcpp::cbor` and `v` denotes a value of the corresponding type. Each row groups related overloads. **Keep** preserves the calling pattern. **Adapt** changes the name or contract. **Add** covers CBOR-specific capabilities. **Defer** omits an operation from the first proposal. Compatibility refers to source patterns, without binary or implicit type interchangeability.

## 01. At the call site

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `js::value v{}` | `cb::value v{}` | Keep | Default to null in both models. |
| `js::value v = js::object{{"id", 7}}` | `cb::value v = cb::map{{"id", 7}}` | Adapt | A CBOR map accepts any supported key kind. |
| `v.at("params").at("id")` | `v.at("params").at("id")` | Keep | Text-key lookup chains through maps. No member is inserted. |
| `v.at("roles").at(0).as_string()` | `v.at("roles").at(0).as_string()` | Keep | Text, array indexing and exact access use the same spellings. |
| `v.at("balance").to_number<int>()` | `v.at("balance").to_number<int>()` | Keep | The integer conversion must be exact and in range. |
| No binary alternative | `v.at("params").at("script").as_bytes()` | Add | Jade's script is a sequence of octets. Editing those bytes cannot turn them into text. |
| No integer object key | `v.as_map().at(-2).as_bytes()` | Add | The WebAuthn EC2 credential key uses integer label -2 for its x coordinate. |
| No tagged alternative | `v.as_tag().number()` and `v.as_tag().value()` | Add | The tag is observable. Read the single child explicitly, including another tag. |

The examples with `at`, `as_*` and `to_number<T>()` assume an exception-enabled build. [Jade request](https://github.com/Blockstream/Jade/blob/master/docs/index.rst#get_blinding_key-request) · [WebAuthn public key](https://www.w3.org/TR/webauthn-3/#sctn-encoded-credPubKey-examples)

## 02. Kinds and predicates

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `js::kind kind() const noexcept` | `cb::kind kind() const noexcept` | Keep | Identify the outer stored alternative. The member has no wire parsing side effects. |
| `kind::null` · `is_null()` | `kind::null` · `is_null()` | Keep | Null is a value, distinct from a missing key. |
| `kind::bool_` · `is_bool()` | `kind::bool_` · `is_bool()` | Keep | Bool does not participate in numeric conversion. |
| `kind::int64`, `kind::uint64` · `is_int64()`, `is_uint64()` | `kind::integer` · `is_integer()` | Adapt | All native CBOR integers have a sign category and a 64-bit argument. No separate signed-storage promise. |
| `kind::double_` · `is_double()` | `kind::floating_point` · `is_floating_point()` | Adapt | Preserve width and raw bits for binary16, binary32 and binary64. |
| `kind::string` · `is_string()` | `kind::string` · `is_string()` | Keep | Reserve string for valid UTF-8 text. |
| `kind::array` · `is_array()` | `kind::array` · `is_array()` | Keep | Ordered values. |
| `kind::object` · `is_object()` | `kind::map` · `is_map()` | Adapt | A map with only text keys is still a map. It does not change kind when a new key is inserted. |
| No byte string | `kind::bytes` · `is_bytes()` | Add | A byte string is distinct from an array of numbers and from text. |
| No tag | `kind::tag` · `is_tag()` | Add | An outer tag is visible even when its content is numeric. |
| No undefined | `kind::undefined` · `is_undefined()` | Add | Preserve undefined independently of null. |
| No generic simple value | `kind::simple` · `is_simple()` | Add | Accept legal non-dedicated simple values only. Keep false, true, null and undefined distinct. Break is syntax. |
| `is_number()` | `is_number()` | Keep | Integers and floating-point values only. A bignum tag needs explicit interpretation. |
| `is_structured()` · `is_primitive()` | `is_structured()` · `is_primitive()` | Adapt | Proposed partition counts arrays, maps and tags as structured because each can contain another value. Primitive is the complement. |

There are eight alternatives in [Boost.JSON kind](https://www.boost.org/latest/libs/json/doc/html/ref/kind.html) and eleven in this proposal. These are document kinds. They do not encode the eight CBOR major type numbers. The current WebCPP wire reader has a different `kind` enumeration and reports the inner type after leading tags. Keep that distinction internal or use a separate wire discriminator during the redesign. [RFC 8949 §3](https://www.rfc-editor.org/rfc/rfc8949.html#section-3)

## 03. Construction and replacement

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `value(nullptr)` · `value(bool)` | `value(nullptr)` · `value(bool)` | Keep | Exclude accidental pointer-to-bool conversion. |
| `value(42)` · `value(42u)` | `value(42)` · `value(42u)` | Adapt | Both construct the same nonnegative integer. Preserve every bit of a supported integral input. Reject unsupported wide inputs before narrowing. |
| No full negative domain | `value(cb::integer{true, UINT64_MAX})` | Add | Denotes -2^64. Never evaluate the magnitude in a signed 64-bit temporary. |
| `value(1.0)` · `value(1.0f)` | `value(1.0)` · `value(1.0f)` | Adapt | Store binary64 and binary32 respectively. Boost stores both as double. Accept raw binary16 through the checked floating-point path. |
| `value("abc")` · `value(string_view)` · `value(js::string)` | `value("abc")` · `value(std::string_view)` · `value(cb::text_string)` | Adapt | Validate UTF-8 at the text boundary. For external strings use `cb::text_string::try_make(s)` when failure must be returned. Preserve embedded NULs with a length-aware argument. |
| No binary constructor | `value(cb::byte_string{payload})` | Add | Explicit binary intent. The owner copies or moves the bytes. No automatic Base64, hex or character interpretation. |
| `value(js::array{1, 2})` | `value(cb::array{1, 2})` | Keep | Arrays may contain arbitrary children. |
| `value(js::object{{"x", 1}})` | `value(cb::map{{"x", 1}, {2, "a"}})` | Adapt | A mapping is explicit. Proposed unique-map construction diagnoses an equivalent second key. |
| `value{{"x", 1}, {"y", 2}}` infers object | `value(cb::map{{"x", 1}, {"y", 2}})` | Adapt | Omit multi-element shape inference on `value`. A sequence of pairs is a valid array too. Use `cb::array` to request a sequence. |
| `value(string_kind)` · `value(array_kind)` · `value(object_kind)` | `value(cb::text_string{})` · `value(cb::array{})` · `value(cb::map{})` | Adapt | Prefer concrete empty containers over an additional set of constructor tokens. |
| No equivalents | `value(cb::undefined)` · `value(cb::simple_value)` · `value(cb::tag)` | Add | Simple values require checked construction. A tag owns an unsigned number and exactly one child. |
| Copy, move, assignment, `swap` | Copy, move, assignment, `swap` | Keep | Copies are independent. Replacing a child keeps its destination allocation domain unless allocator propagation explicitly requires a change. |
| `value(pilfered<value>)` | Omitted | Defer | Ordinary move suffices until measurements justify an additional contract. |

Under [Boost's list rules](https://github.com/boostorg/json/blob/053d6ae58d5d593fa4fb9ab3194bb08b88d6a09a/include/boost/json/impl/value.ipp#L228-L244), `js::value{42}` stores 42 and a list of string-led pairs can construct an object. The CBOR proposal keeps `cb::value{42}` as a scalar and makes the container choice explicit. In particular `cb::array{cb::array{1, 2}, cb::array{3, 4}}` and `cb::map{{1, 2}, {3, 4}}` are different documents.

## 04. Exact access and mutation

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `bool is_array() const noexcept` | `bool is_array() const noexcept` | Keep | Query the active alternative. No conversion or tag removal. |
| `array* if_array() noexcept` | `array* if_array() & noexcept` | Keep | A pointer on success or null on mismatch. A const lvalue returns `array const*`. |
| `array& get_array() & noexcept` | `array& get_array() & noexcept` | Keep | Unchecked. The caller must first establish the active kind. |
| `system::result<array&> try_as_array() noexcept` | `cb::result<array&> try_as_array() & noexcept` | Adapt | Same successful reference. Carry an owned CBOR diagnostic on failure. A const lvalue gives a result containing `array const&`. |
| `array& as_array(loc) &` | `array& as_array(loc) &` | Keep | Checked access, throwing on mismatch. Mirror `const&` and `&&` overloads for containers. The source location defaults to the call site. |
| `if_object` · `get_object` · `try_as_object` · `as_object` | `if_map` · `get_map` · `try_as_map` · `as_map` | Adapt | The four families share one container contract and expose a CBOR map. |
| `if_string` · `get_string` · `try_as_string` · `as_string` | `if_string` · `get_string` · `try_as_string` · `as_string` | Adapt | Keep the access names. The result is a `cb::text_string` whose edits maintain UTF-8 validity. No arbitrary writable character buffer. |
| `if_bool` · `get_bool` · `try_as_bool` · `as_bool` | Same families for `bool` | Keep | Mutable bool by reference for exact access. Const reads may copy a bool. |
| `try_as_null()` | `try_as_null()` · `try_as_undefined()` | Adapt | Results contain `std::nullptr_t` or `undefined_t`. No `as_null`, `if_null` or `get_null` in Boost.JSON. Payload-free alternatives do not need artificial references. |
| `if_int64`, `if_uint64` and matching `get_`, `try_as_`, `as_` | `if_integer` · `get_integer` · `try_as_integer` · `as_integer` | Adapt | Access the actual `cb::integer`. Mutable access returns a pointer or reference. A const scalar read can return a copy. |
| `if_double`, `get_double`, `try_as_double`, `as_double` | `if_floating_point` · `get_floating_point` · `try_as_floating_point` · `as_floating_point` | Adapt | Expose `cb::float_bits` read-only while its width and bits are public fields. Validate replacement so invalid high bits cannot enter a narrow payload. |
| No equivalents | `if_bytes` · `get_bytes` · `try_as_bytes` · `as_bytes` | Add | Return a `byte_string`. Its octets are individually mutable. |
| No equivalents | `if_tag` · `get_tag` · `try_as_tag` · `as_tag` | Add | A tag has a number and a child. Mutate the child without removing the tag. |
| No equivalents | `if_simple` · `get_simple` · `try_as_simple` · `as_simple` | Add | Use an invariant-preserving `simple_value` wrapper. |
| Pointer and reference-result accessors on temporaries | Disable borrowed `if_*`, `try_as_*` and `try_at` on temporary owners | Adapt | Reject dangling pointers or reference results. This restriction only concerns results borrowing from the owner. Consume `as_array() &&` immediately or move into a new owner. |
| `emplace_null()` · `emplace_bool()` · `emplace_array()` · `emplace_string()` | Same expressions | Keep | Replace the previous value. Null returns void. Bool, array and text return references to the new storage. |
| `emplace_object()` | `emplace_map()` | Adapt | Create an empty map and return `map&`. |
| `emplace_int64()` · `emplace_uint64()` | `emplace_integer()` | Adapt | Create integer zero and return `integer&`. |
| `emplace_double()` | `try_emplace_floating_point(bits)` · `emplace_floating_point(bits)` | Adapt | Reject inconsistent width or payload before replacing the previous value. |
| No equivalents | `emplace_undefined()` · `emplace_bytes()` · `emplace_simple(s)` · `emplace_tag(n, child)` | Add | Undefined has no payload. A tag always requires a child. A simple value is already validated. |

`loc` abbreviates `boost::source_location const& loc = BOOST_CURRENT_LOCATION`. The rows show representative signatures. For owning containers, const access yields a const reference, and the rvalue `as_*` and `get_*` overloads can move the contained object. Borrowed references follow their owners' lifetime and invalidation rules. A checked accessor does not copy the subtree.

## 05. Numeric access and conversion

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `std::int64_t& n = v.as_int64()` | `cb::integer& n = v.as_integer()` | Adapt | Exact access returns the stored representation. The pair `negative = true, argument = 1` denotes -2. |
| `std::int64_t n = v.to_number<std::int64_t>()` | Same expression | Keep | Use the actual numeric value when the destination is a C++ integer. Reject values outside the range and nonintegral floats. |
| `v.try_to_number<std::uint64_t>()` | Same expression returning `cb::result<std::uint64_t>` | Keep | Negative integers fail instead of wrapping. A type mismatch differs from an out-of-range result. |
| `v.try_to_number<double>()` | `v.try_to_number<double>()` | Adapt | Require exact conversion by default. Boost accepts a rounded floating result. Reject conversions that lose precision. Retain raw bits for representation-sensitive access. |
| `v.to_number<T>(ec)` with Boost or standard error codes | `v.try_to_number<T>()` | Defer | Start with a single nonthrowing result form. Adding error-code overloads remains an independent compatibility choice. |
| No native negative beyond `INT64_MIN` | `v.as_integer()` | Add | `integer{true, UINT64_MAX}` remains a legal stored value. Converting it to `int64_t` reports a range error. |

[Boost exact integer access](https://www.boost.org/latest/libs/json/doc/html/ref/value/as_int64.html) returns a mutable reference. A sign category and argument cannot provide a writable `std::int64_t&`, and a binary16 payload cannot provide a writable `double&`. A conversion returning a temporary under the same access name would silently break existing mutation expectations. Prefer `to_number<T>()` for conversion and `v = new_number` for replacement.

The [Boost numeric conversion](https://www.boost.org/latest/libs/json/doc/html/ref/value/try_to_number.html) of `9007199254740993` to double returned `9007199254740992` in both local builds. The proposed CBOR outcome is an inexact-conversion diagnostic. Exact float width, NaN payloads and signed zero remain accessible through the raw bit representation.

## 06. Lookup and paths

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `v.at("name")` | `v.at("name")` | Keep | Look up a text key in a map. A missing member differs from a wrong container. |
| `v.at(0)` | `v.at(0)` | Keep | Always an array index. Reject negative and oversized indices before conversion to `std::size_t`. Never fall back to an integer map key. |
| `v.try_at("name")` · `v.try_at(0)` | `v.try_at("name")` · `v.try_at(0)` | Keep | Return `cb::result<value&>` or `cb::result<value const&>` according to the owner. No insertion. |
| No arbitrary object keys | `v.as_map().at(0)` · `v.as_map().at(-2)` · `v.as_map().at(key)` | Add | Explicit map access interprets its argument as a key. Integer 1, text "1" and bytes 0x31 are three distinct keys. |
| No arbitrary object keys | `m.try_at(key)` | Add | `m` is already a map. Support exact key values and unambiguous heterogeneous overloads. Text literals must never resolve to bool. |
| No `value::operator[]` | No `value::operator[]` | Keep | Subscript belongs to a container. Inserting subscripts on a CBOR map require a separate decision. |
| `try_at_pointer` · `at_pointer` · `find_pointer` | No path API on `value` initially | Defer | JSON Pointer has text tokens. There is no native syntax to differentiate every CBOR map key. A text-only adapter could be considered separately. |
| `try_set_at_pointer` · `set_at_pointer` | No implicit path creation | Defer | Creating missing typed keys from text would require an application policy. |

For the two [Boost lookup overloads](https://www.boost.org/latest/libs/json/doc/html/ref/value/at.html), preserve the distinction at the call site. The CBOR implementation can constrain index arguments to catch negative, boolean and too-wide inputs before any implicit conversion. Map keys are immutable through traversal. The mapped values remain editable.

## 07. Ownership, errors and related functions

| Boost.JSON | WebCPP CBOR proposal | Decision | Contract |
|---|---|---|---|
| `class value` | `basic_value<Allocator>` · `using value = …` | Adapt | The default alias keeps simple code short. Recursive storage uses allocator-aware Boost.Container types and a Boost.Variant2 discriminator. |
| `allocator_type` · `get_allocator()` | `allocator_type` · `get_allocator()` | Keep | Return the allocator associated with the value. The concrete allocator need not be Boost.JSON's PMR type. |
| `storage()` · `value(storage_ptr)` | `get_allocator()` · `value(alloc)` | Adapt | Rebind the chosen allocator for children, including relative pointers for shared documents. Keep `storage_ptr` in the direct JSON adapter. |
| `value(other, sp)` · `value(std::move(other), sp)` | `value(other, alloc)` · `value(std::move(other), alloc)` | Adapt | Moving across unequal nonpropagating allocators may require a deep copy. Do not promise unconditional constant time or `noexcept`. |
| `boost::system::result<T>` | `cb::result<T>` | Adapt | Reuse `boost::system::result<T, cb::diagnostic>`. An access error on a newly built tree has no invented wire offset. |
| `as_*` · `at` · `to_number<T>()` | Same checked spellings when exceptions are enabled | Adapt | Guard throwing overloads with `WEBCPP_CBOR_NO_EXCEPTIONS`. Use `boost::throw_exception`. Keep `try_*` available in either build. |
| `operator==` · `operator!=` | `operator==` · `operator!=` | Adapt | Use documented CBOR data-model equality. Integer 1 and floating 1.0 are separate kinds. Decide map equivalence, NaNs and wire identity separately. |
| `hash_value` · `std::hash` | Pending equality decision | Defer | Publish hashing only with a matching key-equivalence contract. |
| `operator<<` · `operator>>` | Prefer binary `serialize` and `parse` | Defer | Avoid an implicit choice between CBOR binary and a diagnostic text representation. |
| `js::visit(f, v)` | `cb::visit(f, v)` | Adapt | Proposed free function dispatches the active semantic type and hides the underlying variant. |
| `js::value_from(x)` · `js::value_to<T>(v)` · `js::try_value_to<T>(v)` | `cb::value_from(x)` · `cb::value_to<T>(v)` · `cb::try_value_to<T>(v)` | Adapt | Free conversions require CBOR mappings. Reuse JSON conversion hooks on the direct JSON path. |
| `js::parse(text)` · `js::serialize(v)` | `cb::parse(bytes)` · `cb::serialize(v)` | Adapt | These are free functions. Propose matching throwing conveniences plus result-returning `try_parse` and `try_serialize`. Binary output is distinct from a JSON string. |

A `try_` spelling returns validation or conversion failures as values. Allocation failure behavior must be specified separately for each allocator. The existing WebCPP [diagnostic payload](https://github.com/webcpporg/cbor/blob/27d776f3feda37c39a99d304a4017e864762e1b4/include/webcpp/cbor/diagnostic.hpp#L59-L119) and the [coding guidelines](https://github.com/webcpporg/webcpp/blob/fe6c56028143a4901e2781f652287047a20e6b9e/CODING-GUIDELINES.md#L467) inform the error contract.
