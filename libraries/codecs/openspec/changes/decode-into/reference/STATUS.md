# Direct decoding qualification

Implementation branch [wire/decode-into](https://github.com/webcpporg/codecs/tree/wire/decode-into).
The base is Codecs 9b98b9f1f0c97661f8cf8ff72c9808b5ec97cc3b at superproject
16a373ab9ceb012fd4167529ba007802ad18da2e, C++23 and Boost 1.93.0.

The new test failed to compile on the base because the public operation was absent.
The working implementation passed the targeted Apple Clang test with exceptions on
and off, including a non-movable PMR target, text input, configuration precedence,
a bounded input refusal, partial output and recovery.

## Integrated qualification on 20 December 2026

[Codecs `7378a830`](https://github.com/webcpporg/codecs/commit/7378a830d95afa8ecee0d93b62fa3fd95bc6e1ff)
was tested with Wire and Data Formats at `b47733ca`. Apple Clang 21,
GCC 14.2 and Clang 18.1 on Linux, MSVC 14.5 x64 Debug, WASIp2, WASIp3,
Emscripten 6.0.11, Chrome 155.0.8059.39 and Firefox 148.0.2 each passed
the direct read and value codec tests and the `own_format` example in
both exception modes. The additional no-exceptions client passed on
each platform. The direct test includes compile-time checks for secret
and restricted destinations and for declared byte values.

The separate MSVC 14.5 Codecs suite passed 383 test registrations and
35 examples. The integrated suite includes a subset of that suite.
The family tests cover each of the six destination adapters with
independent inputs. The four documentation gates passed.

## Standalone reference

[Direct decoding into an existing object](decode_into.cpp) implements
`value_codec::decode_into` for an application-defined format using
[Codecs at 7378a830](https://github.com/webcpporg/codecs/tree/7378a830d95afa8ecee0d93b62fa3fd95bc6e1ff).
A non-movable batch owns a vector on a caller-selected memory resource.
The example accepts counted input. The format limit rejects seven bytes
before dispatch and preserves the previous readings. A truncated final
reading fails inside the hook. This particular hook retains the complete
prefix. Callers in general must treat the destination as partially modified
after dispatch. A successful retry reuses this batch's allocation, capacity
and resource.

Apple Clang 21 passed the example with exceptions enabled and disabled.
Both transcripts read `Recovered 3 readings in the original buffer`.
The example needs Codecs, Config and Secure. It uses no format component
or Wire.

## Direct hook eligibility

The initial example had no declaration. At `35871d37` adding a
`value_formats` list containing the format made it fail to compile.
A separate client with an empty list and fixed byte storage could
incorrectly invoke its direct hook and write 42. Both outcomes reproduced
with exceptions on and off. The updated reference includes the declaration.

At `93ef8cdf` the original example and both declared variants passed on
Apple Clang 21 in both modes. The excluded byte client failed compilation
at the declaration check in each mode. The `decode_into` and `value_formats`
tests passed in both modes, including directional refusal and secret
destination cases. This changes overload eligibility for these clients.
Independent review found two further problems at that revision. A listed
type without a format name was accepted. Querying a composition that
depended on an excluded inner decoder could instantiate its deduced
return type and fail compilation. The reference now names its format
and asserts the format concept. Tests also cover the availability of the
independent owning byte path.

At `7378a830` the named example recovered the original buffer in both
modes on Apple Clang 21. The unlisted fixed byte client failed at the
declaration check in both modes. The four tests for direct decoding,
value declarations, value codecs and composition passed with exceptions
enabled and disabled. Focused lint passed on the direct decoding test
in both modes. The change excludes unnamed types from direct decoding
and avoids instantiating excluded inner operations. The integrated builds
above include the direct test.

## Value output size regression

On the staged family at `e2decbc2` and Codecs `ccb2035`, a refused output
size produced `input_too_long` with owning output but `output_too_small`
with a caller span for all six formats. Three span sizes per format gave
18 failed checks per mode. The text and byte spy codecs reproduced two
failures per mode in the isolated Codecs test. With the [size check](https://github.com/webcpporg/codecs/commit/a5bee37dc12af267ee9f03e229b573bc76236ab6),
both the spy test and the six-format regression passed under Apple Clang 21
with exceptions enabled and disabled. They verify no writer dispatch in the
spy and no change to caller buffers. Additional platform checks are separate.

## Integrated adapters

At Codecs `ccb2035`, the public direct read tests passed on Apple Clang,
GCC 14 and Clang 18 on Linux, WASIp2, WASIp3 and Emscripten in both modes.
The tests include constrained exclusions for secret and restricted values.
The public `own_format` example and the direct read tests passed together on
Apple Clang and all three Wasm platforms with the integrated source set at
`7de0615`. All four documentation gates passed for Codecs, Wire and Data Formats.

The [family tests](../../../../../data_formats/openspec/changes/genesis/reference/source/test/reuse.cpp)
exercise storage and recovery for all six components. The conformance programs
check independent component targets and exact output with a shared schema.
The direct hook is optional. A destination can retain its allocator without
retaining every allocation or every element. The public guarantee covers
reuse after failure, including when input ends after partial progress.

Full Linux lint and isolated release measurements remain open.
