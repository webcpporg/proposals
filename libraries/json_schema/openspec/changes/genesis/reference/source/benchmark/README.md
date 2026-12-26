# json_schema's benchmark

[jsonschema-benchmark](https://github.com/sourcemeta-research/jsonschema-benchmark) times JSON
Schema implementations over 37 schemas and their instances, every one valid. `run.py` runs it for
two of them, [Blaze](https://github.com/sourcemeta/blaze) and [ajv](https://ajv.js.org), and for
json_schema, and writes the times to `results.json`, from which `report.py` writes the page's
section, `doc/benchmark.adoc`. At the superproject's root:

```sh
b2 libs/json_schema/benchmark//benchmark      # 25 minutes, and more to build it the first time
b2 libs/json_schema/test//update-generated    # the page's section
```

It is no lane of the CI: a shared machine is not stable enough to time. Run it on a machine that
does nothing else meanwhile, and commit `results.json` with the section made from it. A quick look
at some schemas, written elsewhere:

```sh
python3 libs/json_schema/benchmark/run.py --runs 1 --schemas yamllint ui5 --output /tmp/look.json .
```

## What it runs

| Name in `results.json` | Program | Where |
| --- | --- | --- |
| `blaze` | the benchmark's own | a container |
| `ajv` | the benchmark's own | a container |
| `json_schema-linux` | `implementation/runner.cpp`, by Blaze's compiler, with the options for speed that Blaze is built with | a container |
| `json_schema-native` | the same, by b2's `clang`, in release | the machine itself |
| `json_schema-wasip2` | the same, by b2's `clang-wasip2`, in release | the machine itself, under wasmtime |

Only the first three compare like with like. Each schema has its `format` members taken out, as the
benchmark does, so that no implementation gains by ignoring them. Every program parses the
instances, compiles the schema, times one pass over them all (`cold`), makes up to 100 more or 10
seconds of them, and times one last pass (`warm`). What is kept is the median of the runs of each
figure; the log, on the standard error, has every run.

The programs in the containers take turns, so that a machine that slows down slows them all, and
then those on the machine itself. The two never alternate: the first program after a change from
one to the other finds processors that have not reached their speed, and was measured up to three
times slower, so the first round of each side does not count.

An implementation that refuses a schema or one of its instances has no time for it: json_schema has
none for `krakend`, a pattern of which is no ECMA-262 `Pattern` in `u` mode, as ajv says too.
`micro` needs no file: it times the compilation of the 2020-12 meta-schema and its validation
against itself.

It needs Docker or Podman, wasmtime, and b2 with both toolsets configured.

## What it is given

The benchmark, at this commit, whose lock file and program choose ajv's version and options:

Benchmark: 348577f6e509d8b60dd1c154f79ceb8b0279cad7

Blaze, at this commit:

Blaze: dabee953e78598e3bfa326ee468ee3957cfa08a5

The base images are pinned in the `Dockerfile`. The benchmark itself builds the newest Blaze with
the newest compiler, and its Makefile needs tools that not every machine has, so `run.py` builds
and times its programs without that Makefile.

## Licence

What this directory holds, `results.json` included, is webcpp's own work, under the
[Boost Software License, Version 1.0](../LICENSE_1_0.txt), as the rest of json_schema is.

jsonschema-benchmark is not webcpp's, and has no licence, and Blaze's is the AGPL: `run.py` clones
the first into `.local/jsonschema-benchmark`, and the container fetches the second. No file of
either is copied into this repository, and none is linked with json_schema. `results.json` holds
measurements alone.
