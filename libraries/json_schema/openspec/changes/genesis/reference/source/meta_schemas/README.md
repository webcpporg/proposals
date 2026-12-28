# The bundled meta-schemas

The official meta-schemas of JSON Schema, byte for byte as json-schema.org served them on
2026-12-16, and the schema of OpenAPI 3.0, as spec.openapis.org did on 2026-12-22. `generate.py` writes them into the headers of
`include/webcpp/json_schema/detail/meta_schemas/`, and refuses a file whose bytes, or whose own
identifier, are not the ones below.

| File | URL | SHA-256 |
| --- | --- | --- |
| `draft-04/schema.json` | <http://json-schema.org/draft-04/schema> | `e1489d0b4755f02793302591d3fcb8f07b6893a82a94f24895f8e4edf11b82e2` |
| `draft-06/schema.json` | <http://json-schema.org/draft-06/schema> | `0064e880ba214bff1cee511e678fbe48c9826dd359e91e2423fc36de67b2ebe1` |
| `draft-07/schema.json` | <http://json-schema.org/draft-07/schema> | `692e1d165e47afcb5f11b2ce1c639635ffa834035d6ecb6bcf3087481dae8404` |
| `draft2019-09/meta/applicator.json` | <https://json-schema.org/draft/2019-09/meta/applicator> | `6b5f4e2fbc326d63cef6f6a3fa53bbfd3da39323116bc2eee866d716afc0e52c` |
| `draft2019-09/meta/content.json` | <https://json-schema.org/draft/2019-09/meta/content> | `9054737ada8e2ffbd9c9487ea406a86af8b57dcfd269543f04aba782936e3385` |
| `draft2019-09/meta/core.json` | <https://json-schema.org/draft/2019-09/meta/core> | `a6751523406d9ca767032ae97eb1c00c2de6d3cac9fc7d619babb460131cc1cb` |
| `draft2019-09/meta/format.json` | <https://json-schema.org/draft/2019-09/meta/format> | `a53cf235aab26c7639e70e94656136b20bcc364379c6a129cc06377982f91e96` |
| `draft2019-09/meta/meta-data.json` | <https://json-schema.org/draft/2019-09/meta/meta-data> | `ebcce1cded976590c75b4e5ee18ac471ffd8d21575a41d3ba05f59946fcbb5ce` |
| `draft2019-09/meta/validation.json` | <https://json-schema.org/draft/2019-09/meta/validation> | `c83c5121d0afd313846002429cd16b08ab77be022f423c70f0cfb64adc1069b7` |
| `draft2019-09/schema.json` | <https://json-schema.org/draft/2019-09/schema> | `7b761b3e121f0a0ca1ea2a0b8e2cc856bcf801604b8268d71bacaa202bc0c13b` |
| `draft2020-12/meta/applicator.json` | <https://json-schema.org/draft/2020-12/meta/applicator> | `bf273b26f9f735b93ece78f2b61b36676e1d122ce78ab37ad5a2e45dfa1ca2b1` |
| `draft2020-12/meta/content.json` | <https://json-schema.org/draft/2020-12/meta/content> | `a10456605b2b5bb12a1b4dcfc0300f02f54d3e8bb3646bed7724583866627682` |
| `draft2020-12/meta/core.json` | <https://json-schema.org/draft/2020-12/meta/core> | `21f79d143fab1f180245c331e5657057045b36794d41fe151e6e4fed65035299` |
| `draft2020-12/meta/format-annotation.json` | <https://json-schema.org/draft/2020-12/meta/format-annotation> | `5c79404f831dd905c0f40fefac7c6f3e51bf3729b4a876a5c2020178d97f3bcc` |
| `draft2020-12/meta/format-assertion.json` | <https://json-schema.org/draft/2020-12/meta/format-assertion> | `6a5a8e13c605e3eff51f9bf8da18078880d81ff1634e391760ccc2e16ee2146f` |
| `draft2020-12/meta/meta-data.json` | <https://json-schema.org/draft/2020-12/meta/meta-data> | `c664d438a84d58889c8edecd248ce2f945a4bc0e3b087323b11303dc136abfbe` |
| `draft2020-12/meta/unevaluated.json` | <https://json-schema.org/draft/2020-12/meta/unevaluated> | `fc99f32188da41689a9382af174dd42e8b255e4374965c157b8286556b4ab2bc` |
| `draft2020-12/meta/validation.json` | <https://json-schema.org/draft/2020-12/meta/validation> | `e921c5b79264d3689af01c1af1ffdf692e09f1c45df90a0f08eb7288c9acdeab` |
| `draft2020-12/schema.json` | <https://json-schema.org/draft/2020-12/schema> | `41da76f5afb7ce062d248f762463a92f7ca47e4e0f905b224ba6afeef91ded0f` |
| `openapi3_0/schema.json` | <https://spec.openapis.org/oas/3.0/schema/2021-09-28> | `7a0db7311a69d8b7f2505f59c5d4cbb58539a0961df0c05724a07538014822cf` |

On its day each file of JSON Schema was also identical to the one of the branch of its version (`2020-12`,
`2019-09`, `draft-07`, `draft-06`, `draft-04`) in
<https://github.com/json-schema-org/json-schema-spec>.

## Licence

The files are not webcpp's. JSON Schema's are the JSON Schema Specification Authors', who license
them under the BSD 3-Clause License or the Academic Free License 3.0; webcpp takes them under the
BSD 3-Clause License. [LICENSE-JSON-SCHEMA.txt](../LICENSE-JSON-SCHEMA.txt) is their repository's
`LICENSE`, unchanged.

`openapi3_0/schema.json` is the OpenAPI Initiative's, under the Apache License, Version 2.0.
[LICENSE-OPENAPI.txt](../LICENSE-OPENAPI.txt) is the `LICENSE` of
<https://github.com/OAI/OpenAPI-Specification>, unchanged; that repository has no `NOTICE` file.

## Changing them

Fetch the files again, write their date and SHA-256 above, then, from the superproject's root:

```sh
b2 libs/json_schema/test//update-generated
b2 libs/json_schema/test//generated-meta_schemas
```

The first writes the headers; the second, which CI runs in the lane `oracle`, fails when a
committed header is not what `generate.py` writes.
