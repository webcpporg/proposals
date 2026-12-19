## Why

> **Migration input.** The [unified Data Formats proposal](../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::csv` and the optional Codecs adapter.

CSV is the most common way tables move between programs, spreadsheets and data tools, and its
only reference, RFC 4180, is informational: it documents a grammar and registers `text/csv`
but leaves line breaks, byte order marks, blank lines, empty input, ragged rows, header names
and character sets to each implementation. Readers that guess (line-based splitting, trimming,
type inference, silent truncation, quote recovery) lose or alter data without an error.
WebCPP has no CSV library, and the Wire mission asks for six formats that describe an
application type once: CSV is the one whose records are rows of text.

## What Changes

- Add `webcpp::csv`, a header-only library. Every choice RFC 4180 leaves open is an explicit
  field of `csv::dialect` (delimiter, quote, line breaks, final line break, header, byte order
  mark, blank lines, empty input, trailing delimiter, ragged rows, repeated header names, text
  validation), strict by default, with budgets for input, records, fields and header names.
- One resumable recognizer, stepped by a push parser, a pull cursor and an index builder: any
  fragmentation gives the same events and the same failure at the same offset.
- Borrowed views over a stable buffer: rows and fields with the raw slice (quotes included) and
  the unescaped value, contiguous when no doubled quote occurs, otherwise as chunks or copied
  into caller storage; memory resources or caller storage for the index.
- A validating encoder that quotes exactly when a reader needs it, never trims, types or
  rewrites a value, and refuses every call its dialect could not read back.
- The Wire binding: generic events (a table is a sequence of rows of text, columns are never
  keys), an event writer for `wire::forward`, typed tables of described records by header name
  or by position, `parse_into`, `adapters::project`, `serialize`, a pull serializer on
  `wire::basic_serializer`, and optional WebCPP Codecs support.
- Helpers for the `text/csv` media type parameters (`charset`, `header`) and RFC 7111 fragment
  identifiers.

## Capabilities

### New Capabilities

- `csv` specifies the dialect, the grammar and its errors, the readers, the views, the encoder,
  the generic events, the typed mapping, the serializer, Codecs, the media type and fragments.

### Modified Capabilities

None.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reference implementation](reference/source/). The intended repository is
  webcpporg/csv (not created; the owner creates it).
- **Status:** draft. Local reference with tests on Apple Clang, GCC 14 and Clang 18 on Linux,
  WASIp2, WASIp3 and Emscripten, both exception modes. See [status](reference/STATUS.md).
- **Dependencies:** C++23, Boost 1.93 (System, Describe, Mp11, Variant2, Container, Charconv
  through `/webcpp//boost_charconv`), WebCPP Config and Wire; Codecs and Secure only for the
  optional `/webcpp/csv//codecs` target.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
