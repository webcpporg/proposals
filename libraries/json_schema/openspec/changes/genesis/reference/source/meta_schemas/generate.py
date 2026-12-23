#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Writes json_schema's bundled meta-schemas, one C++ header per JSON file of this directory and
index.hpp, which lists them.

Usage: generate.py HEADER...

Each HEADER is a path to write, and its file name says which header it is: draft-07/schema.json
is draft_07_schema.hpp. Every header must be named, once. webcpp.generated runs the script
(test/Jamfile).

The JSON files are the official ones, as fetched: README.md gives the URL and the SHA-256 of each,
and the script fails on a file README.md does not list, on one it lists that is missing, on one
whose bytes are not those it records, and on one whose identifier is not its URL.

A header holds its file byte for byte, as one string of raw literals of at most 8,000 bytes, cut
between code points: MSVC refuses a literal of more than 16,380 bytes, and a string of more than
65,535.
"""

from __future__ import annotations

import hashlib
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHUNK = 8000
LONGEST = 65535
INCLUDE = 'webcpp/json_schema/detail/meta_schemas'

# A row of README.md's table: | `file` | <url> | `sha256` |
ROW = re.compile(r'^\| `([^`]+\.json)` \| <([^>]+)> \| `([0-9a-f]{64})` \|$', re.MULTILINE)

NOTICE = '''\
// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)
'''

META_SCHEMA = '''\
{notice}
// {origin}

/**
 The meta-schema `{uri}`, byte for byte.

 Written by `meta_schemas/generate.py` from `meta_schemas/{file}`:
 never edited by hand.
*/
#ifndef {guard}
#define {guard}

#include <webcpp/json_schema/config.hpp>

#include <string_view>

namespace webcpp::json_schema::detail::meta_schemas {{

/** The bytes of `{uri}`. */
inline constexpr std::string_view {name} =
{literals};

}}  // namespace webcpp::json_schema::detail::meta_schemas

#endif  // {guard}
'''

# Whose text a file is: that of the first part of its path, or the authors' of JSON Schema.
ORIGINS = {
    'openapi3_0': '''\
The text this header holds is the OpenAPI Initiative's, under the Apache License,
// Version 2.0 (LICENSE-OPENAPI.txt).''',
}
JSON_SCHEMA = '''\
The text this header holds is the JSON Schema Specification Authors', under the BSD 3-Clause
// License (LICENSE-JSON-SCHEMA.txt).'''

INDEX = '''\
{notice}
/**
 The official meta-schemas json_schema bundles, each found by its URI.

 Written by `meta_schemas/generate.py`: never edited by hand.
*/
#ifndef {guard}
#define {guard}

#include <webcpp/json_schema/config.hpp>

{includes}
#include <array>
#include <span>
#include <string_view>

namespace webcpp::json_schema::detail {{

/** A bundled meta-schema, text that is parsed only when a schema references it. */
struct meta_schema {{
    /** Its URI, without the empty fragment that drafts 4 to 7 write after it. */
    std::string_view uri;

    /** Its JSON text. */
    std::string_view text;
}};

/** Every bundled meta-schema. */
inline constexpr auto all_meta_schemas = std::to_array<meta_schema>({{
{entries}}});

/** The bundled meta-schemas, as a span. */
constexpr std::span<const meta_schema> bundled_meta_schemas() noexcept {{
    return all_meta_schemas;
}}

/**
 Finds a bundled meta-schema by its URI.

 @param uri An absolute URI, with or without an empty fragment; it is compared byte for byte.

 @return The bundled meta-schema of `uri`, or null when there is none.
*/
constexpr const meta_schema* find_meta_schema(std::string_view uri) noexcept {{
    if (uri.ends_with('#')) {{
        uri.remove_suffix(1);
    }}
    for (const meta_schema& m : all_meta_schemas) {{
        if (m.uri == uri) {{
            return &m;
        }}
    }}
    return nullptr;
}}

}}  // namespace webcpp::json_schema::detail

#endif  // {guard}
'''


def fail(message: str) -> None:
    """Ends the script with message."""
    sys.exit(f'generate.py: {message}')


def name_of(file: str) -> str:
    """The C++ name of a file of this directory: draft-07/schema.json is draft_07_schema."""
    return re.sub(r'[^A-Za-z0-9]', '_', file.removesuffix('.json'))


def guard_of(name: str) -> str:
    """The include guard of the header name.hpp."""
    return f'WEBCPP_JSON_SCHEMA_DETAIL_META_SCHEMAS_{name.upper()}_HPP'


def uri_of(data: bytes) -> str:
    """The URI a meta-schema gives itself, $id, or draft 4's id, without its empty fragment."""
    document = json.loads(data)
    return document.get('$id', document.get('id', '')).removesuffix('#')


def chunks_of(data: bytes) -> list[str]:
    """data in pieces of at most CHUNK bytes, none of which ends inside a code point."""
    chunks = []
    start = 0
    while start < len(data):
        end = min(start + CHUNK, len(data))
        while end < len(data) and data[end] & 0xC0 == 0x80:
            end -= 1
        chunks.append(data[start:end].decode('utf-8'))
        start = end
    return chunks


def recorded() -> dict[str, tuple[str, bytes]]:
    """Each file README.md lists, in order, with its URI and its bytes, once they are proven to be
    the recorded ones."""
    rows = ROW.findall((HERE / 'README.md').read_text(encoding='utf-8'))
    listed = {file for file, _, _ in rows}
    present = {path.relative_to(HERE).as_posix() for path in HERE.rglob('*.json')}
    if listed != present:
        fail('in README.md or in the directory, and not in both: '
             + ', '.join(sorted(listed ^ present)))
    files: dict[str, tuple[str, bytes]] = {}
    for file, url, digest in rows:
        data = (HERE / file).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            fail(f'{file}: its SHA-256 is not the one README.md records')
        if uri_of(data) != url:
            fail(f'{file}: it calls itself {uri_of(data)}, and README.md says {url}')
        files[file] = url, data
    return files


def meta_schema_header(file: str, uri: str, data: bytes) -> str:
    """The header of one meta-schema."""
    if b')json"' in data or b'\r' in data or len(data) > LONGEST:
        fail(f'{file}: a raw string literal cannot hold it')
    name = name_of(file)
    return META_SCHEMA.format(
        notice=NOTICE, origin=ORIGINS.get(file.split('/')[0], JSON_SCHEMA), uri=uri, file=file,
        guard=guard_of(name), name=name,
        literals='\n'.join(f'    R"json({chunk})json"' for chunk in chunks_of(data)))


def index_header(files: dict[str, tuple[str, bytes]]) -> str:
    """The header that lists every meta-schema."""
    names = sorted(map(name_of, files))
    return INDEX.format(
        notice=NOTICE, guard=guard_of('index'),
        includes=''.join(f'#include <{INCLUDE}/{name}.hpp>\n' for name in names),
        entries=''.join(
            f'    {{\n        .uri = "{uri}",\n'
            f'        .text = meta_schemas::{name_of(file)},\n    }},\n'
            for file, (uri, _) in files.items()))


def main() -> None:
    """Writes every header at the path given for it."""
    files = recorded()
    headers = {f'{name_of(file)}.hpp': meta_schema_header(file, uri, data)
               for file, (uri, data) in files.items()}
    headers['index.hpp'] = index_header(files)
    outputs = [Path(argument) for argument in sys.argv[1:]]
    if sorted(output.name for output in outputs) != sorted(headers):
        fail(f'the headers to name are {" ".join(sorted(headers))}')
    for output in outputs:
        output.write_text(headers[output.name], encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
