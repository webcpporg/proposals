# Data Formats organization reference

19 December 2026. Draft. The [family implementation](../../../../../libraries/data_formats/openspec/changes/genesis/reference/source/)
is authoritative. This directory contains checks for that implementation and the
[Wire core](../../../../../libraries/wire/openspec/changes/genesis/reference/source/).
The previous generator and its 20 outputs were retired together after byte comparison
with a fresh generation. There is no separate installable package in this change.

## Integrated review on 20 December 2026

At [`b47733ca`](https://github.com/webcpporg/proposals/commit/b47733ca09cbf419ec3107c7f2611cd212b5303e)
the family and Wire checker reported zero problems. Its 19 tests passed
under Python 3.11 and 3.14. Apple Clang 21 accepted both modes of the
namespace probe with the staged headers and Boost 1.93.0.

The [conformance suite](../../../../../libraries/wire/openspec/changes/genesis/reference/source/test/conformance/)
ran the six isolation clients and the per-format programs in both
exception modes on all nine platforms. The [installed sources](../../../../../libraries/data_formats/openspec/changes/genesis/reference/source/)
also passed the separate migration and retained-storage checks on Apple
Clang. The consumer suite had 54 successful runs and six required
compiler rejections across 30 clients. The incompatible CBOR namespace,
headers and target changes require rebuilding consumers.

## Observed checks

- The old facade failed the new checks for component ownership, dependencies and adapters.
- The six-component reference and Wire passed the source and B2 checks. Nine tests passed,
  including mutations for a transitive sibling include, an indirect B2 edge, an old namespace
  alias and local typed conversion verbs.
- Apple Clang accepted the syntax-only namespace probe with exceptions on and off using
  C++23, Boost 1.93.0, Config, Secure, Wire and the Codecs direct destination extension.
- OpenSpec 1.10.0 validated the organization root with six items passed and zero failures.

The checks were repeated at proposal revision `7de0615`. All nine tests passed
and the compiler probe accepted the committed family and Wire trees in both
exception modes. OpenSpec validated six organization items. The repository
reported 61 proposals, zero problems and 18 passing tool tests.

The checker follows literal header includes and the B2 alias declarations used in the
reference. It does not preprocess conditional branches or execute B2. The optional compiler
probe opens the real component namespaces and rejects conflicts with former names and
conversion overload sets. The [family status](../../../../../libraries/data_formats/openspec/changes/genesis/reference/STATUS.md)
tracks the separate runtime and platform qualification.

## Dispatch coverage

The initial source checker accepted a removed preflight call, an inactive UBJSON
fixture and a missing UBJSON key traversal. Regression checks now reject those
changes in temporary source copies. They also exercise disabled B2 registrations,
commented calls, missing nested storage checks and missing cursor resume steps.
The checker follows the test function and visitor conventions in the reference.
These checks establish that the calls are present. Execution evidence comes from
the corresponding test programs and profiles.

All 19 checker tests passed. Apple Clang 21 accepted both exception modes in the
namespace probe on the source trees at `e2decbc2`, using Boost 1.93.0.

## How to resume

From the proposals repository, run the source checks and their mutation tests.

```sh
tools=organization/openspec/changes/format-family/reference/tools
python3 -B "$tools/check_family.py"
python3 -B "$tools/check_family_test.py"
```

For the C++ probe, point `BOOST_SOURCE` to the Boost 1.93.0 tree and `TREE` to the staged
superproject containing the Codecs extension and its dependencies.

```sh
python3 -B "$tools/check_family.py" --compiler clang++ \
    --include "$BOOST_SOURCE" --include "$TREE/libs/config/include" \
    --include "$TREE/libs/secure/include" --include "$TREE/libs/codecs/include"
(cd organization && openspec validate --all --strict --no-interactive)
```

The checker also accepts `--source` and `--wire` to inspect staged library roots. It writes
no library files. Repeat the repository index and proposal checks with each set of changes. The full Linux lint
verdict, isolated measurements, superproject registration and the incompatible
CBOR release remain pending.
