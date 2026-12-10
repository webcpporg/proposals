#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Writes the Unicode tables of lexical's regular expressions from the pinned Unicode files.

Usage: generate_tables.py [--cache DIR] [TABLES CLASSES]

The inputs are the files tools/unicode.json pins, each by its URL and its SHA-256. A file missing
from the cache directory (default: bin/unicode/<version>/ of the superproject, which idna's
generator fills too) is downloaded into it; every file is hashed, and a digest that differs from
the pinned one stops the generator, naming the file (or the URL it was downloaded from, which then
leaves nothing in the cache) and both digests, before anything is written.

The two outputs are written at the paths given, or by default at their places in the library.
include/webcpp/lexical/detail/regex_tables.hpp is what the syntax of an ECMA-262 pattern in u mode
reads of Unicode, as constexpr arrays: every name and alias \\p{...} accepts, of a value of
General_Category, of one of the 53 binary properties ECMA-262 lists, and of a script; and the
ranges of ID_Start and ID_Continue, which a group's name is made of. A script that no code point
has, as Script or among its Script_Extensions, has no name, as ECMA-262's table of the values of
Script leaves it out (Katakana_Or_Hiragana, in Unicode 17.0.0). Unknown, the value of the
unassigned code points, which Scripts.txt does not list, is named although no file names it.
include/webcpp/lexical/detail/regex_class_tables.hpp is the membership of ECMA-262's classes, in
the same run, so that the names and the members cannot disagree: each code point's
General_Category, Script and Script_Extensions as runs, each binary property's ranges, and simple
case folding (statuses C and S), forwards and reversed, which u mode's Canonicalize applies.
webcpp.generated runs it with a path in its build directory and compares the output with the
committed file, or copies it over the committed file for update-generated. Two runs write the same
bytes: no date, sorted data, "\\n" line endings. Nothing is written unless every check passed.

Before writing, the generator checks what the library assumes of the data, and stops naming the
assumption that fails: each of ECMA-262's binary properties but ASCII, Any and Assigned is a
property of PropertyAliases.txt; every script a file names is one PropertyValueAliases.txt names;
every name is ASCII and names one value of its kind; ID_Start and ID_Continue hold code points;
every General_Category a file gives is a value of two letters; every binary property holds a code
point; and no simple case folding gathers more code points than case_orbit holds.

Exit 0 when the output was written, 1 naming a fault, 2 on a usage error.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
import textwrap
import urllib.request
import uuid
from collections.abc import Iterator, Sequence
from pathlib import Path

LIBRARY = Path(__file__).resolve().parent.parent
SUPERPROJECT = LIBRARY.parent.parent
PINNED = LIBRARY / 'tools' / 'unicode.json'

TABLES = 'include/webcpp/lexical/detail/regex_tables.hpp'
CLASSES = 'include/webcpp/lexical/detail/regex_class_tables.hpp'

# The files each binary property ECMA-262 lists is read from, as one-field records; ASCII, Any and
# Assigned are ECMA-262's own, computed.
BINARY_FILES = ('ucd/PropList.txt', 'ucd/DerivedCoreProperties.txt', 'ucd/emoji/emoji-data.txt',
                'ucd/extracted/DerivedBinaryProperties.txt', 'ucd/DerivedNormalizationProps.txt')

# The most code points one simple case folding gathers: the capacity of case_orbit.
ORBIT_CAPACITY = 4

CODE_POINT_BITS = 21
CODE_POINTS = 0x110000

# ECMA-262's table "Binary Unicode property aliases" (ECMAScript 2025, 22.2.2.9.2), its canonical
# names in its order; PropertyAliases.txt gives their aliases. ASCII, Any and Assigned are
# ECMA-262's own.
BINARY: tuple[str, ...] = tuple('''
    ASCII ASCII_Hex_Digit Alphabetic Any Assigned Bidi_Control Bidi_Mirrored Case_Ignorable Cased
    Changes_When_Casefolded Changes_When_Casemapped Changes_When_Lowercased
    Changes_When_NFKC_Casefolded Changes_When_Titlecased Changes_When_Uppercased Dash
    Default_Ignorable_Code_Point Deprecated Diacritic Emoji Emoji_Component Emoji_Modifier
    Emoji_Modifier_Base Emoji_Presentation Extended_Pictographic Extender Grapheme_Base
    Grapheme_Extend Hex_Digit IDS_Binary_Operator IDS_Trinary_Operator ID_Continue ID_Start
    Ideographic Join_Control Logical_Order_Exception Lowercase Math Noncharacter_Code_Point
    Pattern_Syntax Pattern_White_Space Quotation_Mark Radical Regional_Indicator Sentence_Terminal
    Soft_Dotted Terminal_Punctuation Unified_Ideograph Uppercase Variation_Selector White_Space
    XID_Continue XID_Start
'''.split())
ECMA_OWN = ('ASCII', 'Any', 'Assigned')
IDENTIFIER_PROPERTIES = ('ID_Start', 'ID_Continue')

NOTICE = """\
// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)
//
// Generated by tools/generate_tables.py from the Unicode {version} data files: do not edit.
// Unicode License v3: its notice is in the appendix "Unicode data" of lexical's page.
"""


class Fault(Exception):
    """A reason the generator stops, said to the user."""


# Inputs


def pinned_files(pinned: Path) -> tuple[str, dict[str, dict[str, str]]]:
    """The Unicode version and each pinned file by its path in the cache."""
    data = json.loads(pinned.read_text(encoding='utf-8'))
    return data['version'], {entry['path']: entry for entry in data['files']}


def write(path: Path, data: bytes) -> None:
    """Writes the data at the path through a sibling file of its own, so that no reader sees half
    of it, and two writers of one path, such as two generators filling one cache at once, never
    rename each other's file: the last to finish wins, with the same checked bytes."""
    path.parent.mkdir(parents=True, exist_ok=True)
    partial = path.with_name(f'{path.name}.{uuid.uuid4().hex}.partial')
    try:
        partial.write_bytes(data)
        partial.replace(path)
    except BaseException:
        partial.unlink(missing_ok=True)
        raise


def checked(data: bytes, source: str, pinned: str) -> bytes:
    """The data, unless their SHA-256 differs from the pinned one."""
    digest = hashlib.sha256(data).hexdigest()
    if digest != pinned:
        raise Fault(f'{source}: SHA-256 {digest}, but tools/unicode.json pins {pinned}')
    return data


def fetch(entry: dict[str, str], cache: Path) -> str:
    """The text of one pinned file, downloaded into the cache when missing, its digest checked.

    A download is checked before it is kept, so that a moved URL, which may answer with another
    page, leaves nothing in the cache."""
    path = cache / entry['path']
    if path.is_file():
        return checked(path.read_bytes(), str(path), entry['sha256']).decode('utf-8')
    with urllib.request.urlopen(entry['url'], timeout=60) as response:
        body = checked(response.read(), entry['url'], entry['sha256'])
    write(path, body)
    return body.decode('utf-8')


def read_inputs(cache: Path | None) -> tuple[str, dict[str, str]]:
    """The Unicode version, and the text of every pinned file."""
    version, pinned = pinned_files(PINNED)
    cache = cache or SUPERPROJECT / 'bin' / 'unicode' / version
    return version, {path: fetch(entry, cache) for path, entry in sorted(pinned.items())}


def records(text: str) -> Iterator[tuple[int, int, list[str]]]:
    """Each data line of a UCD file as its first and last code points and its other fields."""
    for line in text.splitlines():
        body = line.split('#', 1)[0].strip()
        if not body:
            continue
        fields = [field.strip() for field in body.split(';')]
        first, _, last = fields[0].partition('..')
        yield int(first, 16), int(last or first, 16), fields[1:]


def alias_lines(text: str) -> Iterator[list[str]]:
    """Each data line of PropertyAliases.txt or PropertyValueAliases.txt as its fields."""
    for line in text.splitlines():
        body = line.split('#', 1)[0].strip()
        if body:
            yield [field.strip() for field in body.split(';')]


# The data


class Unicode:
    """Every name \\p{...} accepts, by kind, and the identifier properties, read and checked."""

    def __init__(self, inputs: dict[str, str]) -> None:
        values = inputs['ucd/PropertyValueAliases.txt']
        self.categories = [fields[1:] for fields in alias_lines(values) if fields[0] == 'gc']
        self.script_names = [fields[1:] for fields in alias_lines(values) if fields[0] == 'sc']
        self.read_binary(inputs['ucd/PropertyAliases.txt'])
        self.read_scripts(inputs)
        self.identifiers: dict[str, set[int]] = {name: set() for name in IDENTIFIER_PROPERTIES}
        for first, last, fields in records(inputs['ucd/DerivedCoreProperties.txt']):
            if len(fields) == 1 and fields[0] in self.identifiers:
                self.identifiers[fields[0]].update(range(first, last + 1))
        empty = [name for name, members in self.identifiers.items() if not members]
        if empty:
            raise Fault(f'DerivedCoreProperties.txt: {empty[0]} holds no code point')
        self.check_names()
        self.read_categories(inputs['ucd/extracted/DerivedGeneralCategory.txt'])
        self.read_script_runs(inputs)
        self.read_binary_members(inputs)
        self.read_folding(inputs['ucd/CaseFolding.txt'])

    def read_categories(self, text: str) -> None:
        """Each code point's General_Category, as an index of the values; Cn where none is
        listed."""
        index = {names[0]: i for i, names in enumerate(self.categories)}
        if 'Cn' not in index:
            raise Fault('PropertyValueAliases.txt: no General_Category Cn')
        self.category_of = [index['Cn']] * CODE_POINTS
        for first, last, fields in records(text):
            if fields[0] not in index or len(fields[0]) != 2:
                raise Fault(f'DerivedGeneralCategory.txt: {fields[0]!r} at {first:04X} is no value'
                            ' of two letters')
            for c in range(first, last + 1):
                self.category_of[c] = index[fields[0]]
        # A value of one letter (C, L, M, N, P, S, Z) groups the values of two that start with it;
        # LC, Cased_Letter, groups Lu, Ll and Lt.
        self.category_members: list[int] = []
        for names in self.categories:
            short = names[0]
            if short == 'LC':
                held = {'Lu', 'Ll', 'Lt'}
            elif len(short) == 1:
                held = {n[0] for n in self.categories if len(n[0]) == 2 and n[0][0] == short}
            else:
                held = {short}
            if not held:
                raise Fault(f'General_Category {short} groups no value')
            self.category_members.append(sum(1 << index[n] for n in held))

    def read_script_runs(self, inputs: dict[str, str]) -> None:
        """Each code point's Script and its Script_Extensions, as indices of the used scripts."""
        used = self.used_scripts()
        index = {alias: i for i, names in enumerate(used) for alias in names}
        self.script_of = [index['Unknown']] * CODE_POINTS
        for first, last, fields in records(inputs['ucd/Scripts.txt']):
            for c in range(first, last + 1):
                self.script_of[c] = index[fields[0]]
        extensions: dict[int, tuple[int, ...]] = {}
        for first, last, fields in records(inputs['ucd/ScriptExtensions.txt']):
            scripts = tuple(sorted({index[name] for name in fields[0].split()}))
            for c in range(first, last + 1):
                extensions[c] = scripts
        self.extensions_of = [extensions.get(c, (self.script_of[c],)) for c in range(CODE_POINTS)]

    def read_binary_members(self, inputs: dict[str, str]) -> None:
        """The code points of each binary property ECMA-262 lists, in its order."""
        members: dict[str, set[int]] = {name: set() for name in BINARY}
        for path in BINARY_FILES:
            for first, last, fields in records(inputs[path]):
                if len(fields) == 1 and fields[0] in members:
                    members[fields[0]].update(range(first, last + 1))
        members['ASCII'] = set(range(0x80))
        members['Any'] = set(range(CODE_POINTS))
        unassigned = next(i for i, names in enumerate(self.categories) if names[0] == 'Cn')
        members['Assigned'] = {c for c in range(CODE_POINTS) if self.category_of[c] != unassigned}
        empty = [name for name in BINARY if not members[name]]
        if empty:
            raise Fault(f'no file gives a code point of {empty[0]}, which ECMA-262 lists')
        self.binary_members = [members[name] for name in BINARY]

    def read_folding(self, text: str) -> None:
        """Simple case folding, its statuses C and S: what u-mode's Canonicalize applies."""
        self.folding: dict[int, int] = {}
        for first, _, fields in records(text):
            if fields[0] in ('C', 'S'):
                self.folding[first] = int(fields[1], 16)
        orbits: dict[int, set[int]] = {}
        for source, target in self.folding.items():
            orbits.setdefault(target, {target}).add(source)
        largest = max(len(orbit) for orbit in orbits.values())
        if largest > ORBIT_CAPACITY:
            raise Fault(f'CaseFolding.txt: an orbit of {largest} code points, past the capacity'
                        f' {ORBIT_CAPACITY}')

    def read_binary(self, aliases: str) -> None:
        """The binary properties ECMA-262 lists, each with its aliases."""
        self.binary_aliases: dict[str, int] = {name: index for index, name in enumerate(BINARY)}
        self.binary_short: dict[int, str] = {index: name for index, name in enumerate(BINARY)}
        found: set[str] = set()
        for fields in alias_lines(aliases):
            named = [name for name in fields if name in BINARY]
            if named:
                found.add(named[0])
                self.binary_short[BINARY.index(named[0])] = fields[0]
                for name in fields:
                    self.binary_aliases[name] = BINARY.index(named[0])
        missing = [name for name in BINARY if name not in found and name not in ECMA_OWN]
        if missing:
            raise Fault(f'PropertyAliases.txt: no property {missing[0]}, which ECMA-262 lists')

    def read_scripts(self, inputs: dict[str, str]) -> None:
        """The scripts that some code point has, as Script or among its Script_Extensions."""
        script = {alias: index for index, names in enumerate(self.script_names)
                  for alias in names}
        used: set[int] = set()
        listed = 0
        for first, last, fields in records(inputs['ucd/Scripts.txt']):
            if fields[0] not in script:
                raise Fault(f'Scripts.txt: unknown script {fields[0]!r} at {first:04X}')
            used.add(script[fields[0]])
            listed += last - first + 1
        for first, _, fields in records(inputs['ucd/ScriptExtensions.txt']):
            for name in fields[0].split():
                if name not in script:
                    raise Fault(f'ScriptExtensions.txt: unknown script {name!r} at {first:04X}')
                used.add(script[name])
        # Scripts.txt lists no unassigned code point, and each one is Unknown, the value its header
        # gives them; ECMA-262 names that value Unknown and Zzzz.
        if listed < CODE_POINTS:
            if 'Unknown' not in script:
                raise Fault('PropertyValueAliases.txt: no script Unknown, which ECMA-262 names')
            used.add(script['Unknown'])
        self.unnamed_scripts = [index for index in range(len(self.script_names))
                                if index not in used]

    def check_names(self) -> None:
        """Every name \\p{...} accepts is ASCII and names one value of its kind."""
        for kind, names in (('General_Category', [n for v in self.categories for n in set(v)]),
                            ('Script', [n for v in self.script_names for n in set(v)]),
                            ('binary', list(self.binary_aliases))):
            for name in names:
                if not name.isascii() or not name:
                    raise Fault(f'the {kind} name {name!r} is not ASCII')
            if len(names) != len(set(names)):
                duplicate = next(n for n in names if names.count(n) > 1)
                raise Fault(f'the {kind} name {duplicate!r} names two values')

    def used_scripts(self) -> list[list[str]]:
        """The names of each script some code point has, the short name first, in order."""
        return [names for index, names in enumerate(self.script_names)
                if index not in self.unnamed_scripts]

    def binary_values(self) -> list[tuple[str, str]]:
        """Each binary property ECMA-262 lists, its short name and its long name, in order."""
        return [(self.binary_short[index], name) for index, name in enumerate(BINARY)]

    def named_scripts(self) -> list[str]:
        """The names of the scripts some code point has."""
        return [name for index, names in enumerate(self.script_names)
                if index not in self.unnamed_scripts for name in names]


# The header


def ranges(members: set[int]) -> list[tuple[int, int]]:
    """The code points as sorted ranges, each first and last."""
    found: list[list[int]] = []
    for cp in sorted(members):
        if found and found[-1][1] == cp - 1:
            found[-1][1] = cp
        else:
            found.append([cp, cp])
    return [(first, last) for first, last in found]


def rows(items: Sequence[str], indent: str = '    ', width: int = 100) -> str:
    """The items, comma-separated, as many on a line as fit the width."""
    lines: list[str] = []
    line = indent
    for item in items:
        piece = item + ','
        if len(line) + len(piece) + 1 > width and line.strip():
            lines.append(line.rstrip())
            line = indent
        line += piece + ' '
    if line.strip():
        lines.append(line.rstrip())
    return '\n'.join(lines)


def comment(brief: str, width: int = 100) -> str:
    """A Doc Comment of the brief: on one line when it fits the width, else wrapped inside."""
    if len(f'/** {brief} */') <= width:
        return f'/** {brief} */\n'
    wrapped = textwrap.fill(brief, width, initial_indent=' ', subsequent_indent=' ')
    return f'/**\n{wrapped}\n*/\n'


def array(brief: str, kind: str, name: str, items: Sequence[str]) -> str:
    """A documented `inline constexpr std::array` of the items, an aggregate's each named by its
    type and initialized by designators, as the code of webcpp's own writes them."""
    return (comment(brief) +
            f'inline constexpr std::array<{kind}, {len(items)}> {name}{{\n'
            f'{rows(items)}\n'
            '};\n')


def names(brief: str, name: str, spelled: Sequence[str]) -> str:
    """A sorted array of names, as std::string_view."""
    return array(f'Every name of {brief}, sorted, as \\\\p{{...}} writes it.', 'std::string_view',
                 name, [f'"{n}"' for n in sorted(set(spelled))])


def packed_ranges(brief: str, name: str, members: set[int]) -> str:
    """An array of ranges, each a first code point shifted left by 21 and a last."""
    return array(f'{brief} ranges: a first code point shifted left by {CODE_POINT_BITS}, and a'
                 ' last.', 'std::uint64_t', name,
                 [f'0x{first << CODE_POINT_BITS | last:X}' for first, last in ranges(members)])


def value_table(brief: str, name: str, values: Sequence[tuple[str, str]]) -> str:
    """An array of values, each its short name and its long name, in the order given."""
    return array(f'Every {brief}, as its short name and its long name; a property is an index of'
                 ' it.', 'value_names', name,
                 [f'value_names{{.short_name = "{s}", .long_name = "{l}"}}' for s, l in values])


def index_table(brief: str, name: str, aliases: dict[str, int]) -> str:
    """An array of every name and the index of the value it names, sorted by name."""
    return array(f'Every name of {brief}, sorted, and the index of the value it names.',
                 'name_index', name,
                 [f'name_index{{.name = "{n}", .value = {aliases[n]}}}' for n in sorted(aliases)])


def runs(values: Sequence[int]) -> list[tuple[int, int]]:
    """The runs of equal values: each first code point and its value."""
    out: list[tuple[int, int]] = []
    for c, value in enumerate(values):
        if not out or out[-1][1] != value:
            out.append((c, value))
    return out


def packed_runs(brief: str, name: str, values: Sequence[int], bits: int) -> str:
    """An array of runs, each a first code point shifted left by `bits`, and its value."""
    found = runs(values)
    if max(value for _, value in found) >= 1 << bits:
        raise Fault(f'{name}: a value of more than {bits} bits')
    return array(f'{brief} runs: a first code point shifted left by {bits}, and a value.',
                 'std::uint32_t', name, [f'0x{first << bits | value:X}' for first, value in found])


def class_tables_header(version: str, unicode: Unicode) -> str:
    """The text of include/webcpp/lexical/detail/regex_class_tables.hpp."""
    sets = sorted(set(unicode.extensions_of), key=lambda s: (len(s), s))
    set_index = {scripts: i for i, scripts in enumerate(sets)}
    binary_ranges = [ranges(members) for members in unicode.binary_members]
    offsets = [0]
    for found in binary_ranges:
        offsets.append(offsets[-1] + len(found))
    folding = sorted(unicode.folding.items())
    sources = sorted((target, source) for source, target in unicode.folding.items())
    set_offsets = [0]
    for scripts in sets:
        set_offsets.append(set_offsets[-1] + len(scripts))
    parts = [
        NOTICE.format(version=version),
        '/**\n The Unicode ' + version + ' membership of ECMA-262\'s character classes: generated,'
        ' and read\n through regex/classes.hpp alone.\n*/\n',
        '#ifndef WEBCPP_LEXICAL_DETAIL_REGEX_CLASS_TABLES_HPP\n'
        '#define WEBCPP_LEXICAL_DETAIL_REGEX_CLASS_TABLES_HPP\n\n'
        '#include <webcpp/lexical/config.hpp>\n\n#include <array>\n#include <cstdint>\n\n'
        'namespace webcpp::lexical::detail::regex_class_tables {\n',
        '// The generator lays the data out, as many values a line as fit 100 columns, and states\n'
        '// each array\'s packing above it: clang-format would put one value on each line.\n'
        '// clang-format off\n',
        packed_runs('General_Category', 'category_runs', unicode.category_of, 6),
        array('Each General_Category value\'s values of two letters, as bits of their indices.',
              'std::uint64_t', 'category_members',
              [f'0x{m:X}' for m in unicode.category_members]),
        packed_runs('Script', 'script_runs', unicode.script_of, 9),
        packed_runs('Script_Extensions', 'extension_runs',
                    [set_index[s] for s in unicode.extensions_of], 11),
        array('Where each set of Script_Extensions starts in extension_scripts, and its end.',
              'std::uint16_t', 'extension_offsets', [str(o) for o in set_offsets]),
        array('The scripts of each set of Script_Extensions, in order.', 'std::uint16_t',
              'extension_scripts', [str(i) for scripts in sets for i in scripts]),
        array('Where each binary property\'s ranges start in binary_ranges, and their end, in'
              ' ECMA-262\'s order.', 'std::uint32_t', 'binary_offsets', [str(o) for o in offsets]),
        array(f'The binary properties\' ranges: a first code point shifted left by'
              f' {CODE_POINT_BITS}, and a last.', 'std::uint64_t', 'binary_ranges',
              [f'0x{first << CODE_POINT_BITS | last:X}'
               for found in binary_ranges for first, last in found]),
        array('The General_Category of each ASCII code point, as an index of the values.',
              'std::uint8_t', 'ascii_categories',
              [str(unicode.category_of[c]) for c in range(128)]),
        array('The Script of each ASCII code point, as an index of the scripts.', 'std::uint16_t',
              'ascii_scripts', [str(unicode.script_of[c]) for c in range(128)]),
        array('The set of Script_Extensions of each ASCII code point.', 'std::uint16_t',
              'ascii_extensions', [str(set_index[unicode.extensions_of[c]]) for c in range(128)]),
        array('The ASCII code points of each binary property, in ECMA-262\'s order: two words of'
              ' 64 bits each, the low first.', 'std::uint64_t', 'ascii_binary',
              [f'0x{word:X}' for members in unicode.binary_members
               for word in (sum(1 << c for c in members if c < 64),
                            sum(1 << (c - 64) for c in members if 64 <= c < 128))]),
        array(f'Simple case folding (C and S), sorted: a code point shifted left by'
              f' {CODE_POINT_BITS}, and its folding.', 'std::uint64_t', 'folding',
              [f'0x{source << CODE_POINT_BITS | target:X}' for source, target in folding]),
        array(f'Simple case folding reversed, sorted: a folding shifted left by'
              f' {CODE_POINT_BITS}, and a code point that folds to it.', 'std::uint64_t',
              'folding_sources',
              [f'0x{target << CODE_POINT_BITS | source:X}' for target, source in sources]),
        '// clang-format on\n',
        '}  // namespace webcpp::lexical::detail::regex_class_tables\n\n'
        '#endif  // WEBCPP_LEXICAL_DETAIL_REGEX_CLASS_TABLES_HPP\n',
    ]
    return '\n'.join(parts)


def tables_header(version: str, unicode: Unicode) -> str:
    """The text of include/webcpp/lexical/detail/regex_tables.hpp."""
    parts = [
        NOTICE.format(version=version),
        '/**\n The Unicode ' + version + ' tables of lexical\'s regular expressions: generated,'
        ' and read\n through detail/regex_unicode.hpp alone.\n*/\n',
        '#ifndef WEBCPP_LEXICAL_DETAIL_REGEX_TABLES_HPP\n'
        '#define WEBCPP_LEXICAL_DETAIL_REGEX_TABLES_HPP\n\n'
        '#include <webcpp/lexical/config.hpp>\n\n#include <array>\n#include <cstdint>\n'
        '#include <string_view>\n\nnamespace webcpp::lexical::detail::regex_tables {\n',
        f'/** The version of Unicode the tables were generated from. */\n'
        f'inline constexpr std::string_view unicode_version = "{version}";\n',
        '/** A value of a property: the short name and the long name \\\\p{...} writes. */\n'
        'struct value_names {\n'
        '    /** The short name, as PropertyValueAliases.txt or PropertyAliases.txt gives it. */\n'
        '    std::string_view short_name;\n'
        '    /** The long name. */\n'
        '    std::string_view long_name;\n'
        '};\n',
        '/** A name \\\\p{...} accepts and the index of the value it names. */\n'
        'struct name_index {\n'
        '    /** The name, as written. */\n'
        '    std::string_view name;\n'
        '    /** The index of its value in the kind\'s value table. */\n'
        '    std::uint16_t value;\n'
        '};\n',
        '// The generator lays the data out, as many values a line as fit 100 columns, and states\n'
        '// each array\'s packing above it: clang-format would put one value on each line.\n'
        '// clang-format off\n',
        names('a General_Category value', 'general_category_names',
              [name for values in unicode.categories for name in values]),
        names('a binary property ECMA-262 lists', 'binary_names', list(unicode.binary_aliases)),
        names('a script that a code point has', 'script_names', unicode.named_scripts()),
        value_table('General_Category value', 'general_category_values',
                    [(v[0], v[1]) for v in unicode.categories]),
        index_table('a General_Category value', 'general_category_index',
                    {n: i for i, v in enumerate(unicode.categories) for n in v}),
        value_table('binary property ECMA-262 lists', 'binary_values', unicode.binary_values()),
        index_table('a binary property ECMA-262 lists', 'binary_index', unicode.binary_aliases),
        value_table('script that a code point has', 'script_values',
                    [(v[0], v[1]) for v in unicode.used_scripts()]),
        index_table('a script that a code point has', 'script_index',
                    {n: i for i, v in enumerate(unicode.used_scripts()) for n in v}),
        packed_ranges('ID_Start', 'id_start', unicode.identifiers['ID_Start']),
        packed_ranges('ID_Continue', 'id_continue', unicode.identifiers['ID_Continue']),
        '// clang-format on\n',
        '}  // namespace webcpp::lexical::detail::regex_tables\n\n'
        '#endif  // WEBCPP_LEXICAL_DETAIL_REGEX_TABLES_HPP\n',
    ]
    return '\n'.join(parts)


# Main


def parse_arguments(argv: list[str]) -> argparse.Namespace:
    """The command line: the cache directory, and where the output goes."""
    parser = argparse.ArgumentParser(
        description='Writes the Unicode tables of lexical\'s regular expressions.')
    parser.add_argument('--cache', type=Path, default=None,
                        help='where the pinned files are kept (default: bin/unicode/<version>)')
    parser.add_argument('outputs', type=Path, nargs='*',
                        help=f'where {TABLES} and {CLASSES} are written (default: their places in'
                        ' the library)')
    arguments = parser.parse_args(argv)
    if len(arguments.outputs) not in (0, 2):
        parser.error(f'give no output path, or two: for {TABLES} and for {CLASSES}')
    return arguments


def generate(cache: Path | None, outputs: Sequence[Path]) -> None:
    """Reads every pinned file, checks the assumptions, and writes the output, or nothing."""
    version, inputs = read_inputs(cache)
    unicode = Unicode(inputs)
    tables = tables_header(version, unicode)
    classes = class_tables_header(version, unicode)
    write(outputs[0] if outputs else LIBRARY / TABLES, tables.encode('utf-8'))
    write(outputs[1] if outputs else LIBRARY / CLASSES, classes.encode('utf-8'))


def main(argv: list[str]) -> int:
    arguments = parse_arguments(argv)
    try:
        generate(arguments.cache, arguments.outputs)
    except (Fault, OSError, KeyError, ValueError) as fault:
        print(f'generate_tables.py: {fault}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
