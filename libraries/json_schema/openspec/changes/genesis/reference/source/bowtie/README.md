# json_schema's Bowtie harness

[Bowtie](https://github.com/bowtie-json-schema/bowtie) sends the same schemas and instances to
many JSON Schema implementations and compares their answers. `bowtie_webcpp.cpp` is json_schema's
side of it: it reads Bowtie's protocol, IHOP version 1, from standard input and answers on standard
output, for drafts 2020-12, 2019-09, 7, 6 and 4, with the validity of each instance or, when Bowtie
asks for them, its annotations. It passes no option, so `format` and content only annotate, as each
draft says by default.

- **On every lane,** the harness is an example: `bowtie_webcpp.input` is a transcript of Bowtie's
  commands, and `bowtie_webcpp.expected` the answers (`b2 libs/json_schema/example`).
- **Against Bowtie itself,** on demand, at the superproject's root:

  ```sh
  b2 libs/json_schema/bowtie//bowtie
  ```

  It builds the harness's container (`Dockerfile`), runs `bowtie smoke` against it, then sends it
  the official suite of each draft, from the superproject's pinned checkout, and passes when the
  tests that fail are exactly those of `test/known_failures/<draft>.json`, and no test of the
  suite's annotations fails. The files that ask `format` or content to assert are left out of the
  first and of the list. It is not a lane of the CI.

It needs Docker or Podman, and Bowtie on `PATH` at this version:

Bowtie: 2026.11.4

One way to have it, without installing it for good:

```sh
uv tool run --from bowtie-json-schema==<version> bash -c 'b2 libs/json_schema/bowtie//bowtie'
```

A pull request that adds the harness to Bowtie's own list, and so to its public report, waits for
the owner's go.
