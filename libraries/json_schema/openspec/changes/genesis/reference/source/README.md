# json_schema

json_schema is a header-only JSON Schema validator in C++20, one of the
libraries of [webcpp](https://github.com/webcpporg/webcpp).

A program loads a JSON Schema (a `boost::json::value`, or JSON text read with
exact numbers), the library compiles it once into an immutable plan, and
validates any number of instances against it, from any number of threads,
answering a boolean (`is_valid`) or a structured outcome (`validate`) that
renders as the specification's output formats.

It reads the drafts 4, 6 and 7, 2019-09, 2020-12 and the Schema Objects of
OpenAPI 3.0, and writes a compiled schema in any of them. The page says which
tests of the official JSON-Schema-Test-Suite each dialect passes, every one it
does not and why, and how fast it is beside two other validators.

Its names are in the namespace `webcpp::json_schema`. Every operation that
can fail returns its error as a value, a `result` whose error names where the
failure happened; the library works without exceptions. It allocates only
through the allocators a program gives it. json_schema needs Boost's headers,
Boost.JSON's definitions, which the superproject compiles, and webcpp::lexical,
which reads every pattern; its default regex backend runs on Boost.Regex,
header-only. There is nothing of its own to build or link. It runs natively,
on wasm32-wasip2, on wasm32-wasip3 and on Emscripten.

## Building and testing

json_schema is developed inside the webcpp superproject, as a Boost library
is developed inside Boost:

    git clone --recursive https://github.com/webcpporg/webcpp
    cd webcpp
    b2 libs/json_schema/test

builds and runs the tests natively.
`toolset=clang-wasip2 testing.launcher=wasmtime` and
`toolset=clang-wasip3 testing.launcher=wasmtime` do the same for WASI, with
the toolsets that `user-config.jam` registers against wasi-sdk, and
`toolset=emscripten` for Emscripten, whose programs run under node. A b2
project uses json_schema through `/webcpp/json_schema//json_schema`.

[bowtie/README.md](bowtie/README.md) says how to run
[Bowtie](https://bowtie.report) against the library, and
[benchmark/README.md](benchmark/README.md) how to measure it again.

## Documentation

json_schema's page, with its API reference, is published at
<https://webcpporg.github.io/webcpp/libs/json_schema/>.

## License

Distributed under the [Boost Software License, Version 1.0](LICENSE_1_0.txt).

json_schema bundles the official meta-schemas of JSON Schema, which are not
webcpp's: the JSON files of `meta_schemas/`, and the same text in the headers
of `include/webcpp/json_schema/detail/meta_schemas/`. They are the JSON Schema
Specification Authors', under the BSD 3-Clause License, whose notice is in
[LICENSE-JSON-SCHEMA.txt](LICENSE-JSON-SCHEMA.txt). It asks that a program
distributed as a binary that holds that text reproduce the notice in its
documentation or the materials that come with it. `meta_schemas/openapi3_0/`,
the schema of OpenAPI 3.0, and its header are the OpenAPI Initiative's, under
the Apache License, Version 2.0, in [LICENSE-OPENAPI.txt](LICENSE-OPENAPI.txt),
which goes with every copy. Neither adds a licence to json_schema's own code.
