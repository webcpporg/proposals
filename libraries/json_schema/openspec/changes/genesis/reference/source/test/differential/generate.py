#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""Writes the cases of the differential test: small schemas nobody wrote, with their instances.

Usage: generate.py <cases/<dialect>.json>...

Each file is a JSON array of CASES cases, one a line:

    {"id": N, "schema": S, "registry": {URI: S, ...}, "instances": [I, ...]}

The root's URI is https://webcpp.test/differential/<dialect>/<id>, and each URI of the registry
begins with it. The output is the same on every run: every choice comes from random.Random's
random(), whose sequence for a seed is the one thing Python promises to keep.

What is left out is what the references are known to answer otherwise, or do not answer:

* a number is an integer of at most 2^31 in magnitude or a decimal of few digits, which a double
  holds as written, `multipleOf` takes integers alone, and no integer is written 1.0, which
  JavaScript reads as 1: numbers/oracle.py is the judge of exact arithmetic;
* a pattern is one of PATTERNS, which JavaScript and every backend read alike:
  regex_conformance/ is the judge of patterns;
* `format` and content only annotate, and are not written;
* no reference leaves the case, and none leads back to itself without going down the instance;
* a schema with an identifier of its own inside a document is named from that document alone:
  Hyperjump finds it only when it has read the document already;
* a resource with an anchor for `$dynamicRef` or `$recursiveRef`, of which a definition is used,
  has its root used too: Hyperjump reads what references name, and throws when an anchor leads
  to a root that none does.
"""

from __future__ import annotations

import json
import random
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable, Iterable, Sequence, TypeVar

CASES = 1000
INSTANCES = 6
DEPTH = 3
# The references by which a schema leads back to one before it. Whoever reports every error
# follows each at each level of the instance, so more of them only make a case slow.
LOOPS = 2
BASE = 'https://webcpp.test/differential'
Json = Any
Item = TypeVar('Item')

# Each pattern, with a few strings about it: some it finds, some it does not.
PATTERNS: tuple[tuple[str, tuple[str, ...]], ...] = (
    ('^a', ('a', 'ab', 'ba')), ('b$', ('b', 'ab', 'ba')), ('^$', ('', 'a')),
    ('a', ('a', 'cab', 'b')), ('ab', ('ab', 'cab', 'ba')), ('^[a-c]$', ('a', 'c', 'd', 'ab')),
    ('^[a-c]+$', ('abc', 'cab', 'abd', '')), ('^[^a]', ('b', 'ba', 'a', '')),
    ('[0-9]', ('1', 'a1', 'a')), ('^[0-9]+$', ('1', '10', 'a1')), ('^\\d', ('1', '1a', 'a1')),
    ('\\d$', ('1', 'a1', '1a')), ('^\\w+$', ('a_1', 'ab', 'x-y')), ('\\W', ('x-y', 'a b', 'ab')),
    ('\\s', ('a b', ' ', 'ab')), ('^\\S*$', ('', 'ab', 'a b')), ('^.$', ('a', '\u00e9', 'ab')),
    ('^..$', ('ab', 'a\u00e9', 'a')), ('^.{2,3}$', ('ab', 'abc', 'a', 'abcd')),
    ('a.c', ('abc', 'a-c', 'ac')), ('^a?b', ('b', 'ab', 'aab')), ('^ab*$', ('a', 'abb', 'aba')),
    ('^(a|b)$', ('a', 'b', 'ab')), ('^(?:ab|c)+$', ('abc', 'cab', 'ac')),
    ('^(?:a|ab)$', ('a', 'ab', 'abb')), ('a{2}', ('aa', 'baab', 'aba')),
    ('^a{1,2}$', ('a', 'aa', 'aaa')), ('^[a-z]{2,}$', ('ab', 'abc', 'a')),
    ('^x-', ('x-y', 'x-', 'x')), ('^x-[a-z]+$', ('x-y', 'x-', 'x-1')), ('[A-Z]', ('A', 'aB', 'ab')),
    ('^[A-Za-z0-9_]*$', ('', 'aB1', 'x-y')), ('\\.', ('a.b', '.', 'ab')),
    ('^a\\.b$', ('a.b', 'a-b')), ('^\\u0061', ('a', 'ab', 'ba')), ('^\u00e9', ('\u00e9', 'e')),
    ('^\\u{1F600}$', ('\U0001f600', 'a')), ('^(?!a)', ('b', '', 'ab')),
    ('^(?=a)', ('ab', 'a', 'ba')), ('^(a)b\\1$', ('aba', 'ab', 'abb')))
NAMES = ('a', 'b', 'c', 'ab', 'x-y', '1', '\u00e9', '')
STRINGS = ('', 'a', 'b', 'ab', 'abc', 'foo', '1', 'x-y', 'a b', '\u00e9', '\U0001f600')
NUMBERS = (0, 1, -1, 2, 3, 4, 6, 10, 0.5, 1.5, -2.25, 0.1, 2147483647, -2147483648)
BOUNDS = (-2, -1, 0, 1, 2, 3, 5, 10, 0.5, 1.5, -0.25, 2.75, 0.1)
SCALARS = (None, True, False, *NUMBERS, *STRINGS)
TYPES = ('null', 'boolean', 'object', 'array', 'number', 'string', 'integer')

# The keywords that speak of one type of instance, by the type.
THEMES = {
    'object': ('properties', 'patternProperties', 'additionalProperties', 'required',
               'minProperties', 'maxProperties', 'dependentRequired', 'dependentSchemas',
               'dependencies', 'propertyNames', 'unevaluatedProperties'),
    'array': ('prefixItems', 'items', 'additionalItems', 'contains', 'uniqueItems', 'minItems',
              'maxItems', 'unevaluatedItems'),
    'number': ('minimum', 'maximum', 'exclusiveMinimum', 'exclusiveMaximum', 'multipleOf'),
    'string': ('minLength', 'maxLength', 'pattern')}


class Draw:
    """Choices made with random() alone."""

    def __init__(self, seed: int) -> None:
        self._random = random.Random(seed)

    def below(self, count: int) -> int:
        """An integer from 0 up to count, without it."""
        return int(self._random.random() * count)

    def chance(self, probability: float) -> bool:
        return self._random.random() < probability

    def pick(self, items: Sequence[Item]) -> Item:
        return items[self.below(len(items))]

    def some(self, items: Iterable[Item], least: int, most: int) -> list[Item]:
        """From least to most of the items, each once, in any order."""
        left = list(items)
        count = min(least + self.below(most - least + 1), len(left))
        return [left.pop(self.below(len(left))) for _ in range(count)]


@dataclass(frozen=True)
class Dialect:
    """A dialect, by what decides the form of a keyword."""

    name: str
    # The draft's number, with 8 for 2019-09 and 9 for 2020-12; OpenAPI 3.0 goes from draft 4.
    level: int
    openapi: bool = False

    @property
    def definitions(self) -> str:
        return '$defs' if self.level >= 8 else 'definitions'


DIALECTS = {dialect.name: dialect for dialect in (
    Dialect('draft2020-12', 9), Dialect('draft2019-09', 8), Dialect('draft7', 7),
    Dialect('draft6', 6), Dialect('draft4', 4), Dialect('openapi3-0', 4, openapi=True))}


@dataclass
class Resource:
    """A schema resource: a document, or a schema with an identifier of its own inside one."""

    uri: str
    # The URI of the document it is written in.
    document: str
    # Whether `node` names something in it, for `$dynamicRef`; for `$recursiveRef`, its root.
    anchored: bool = False

    def seen_from(self, other: Resource) -> bool:
        """Whether a reference written in the other may name it."""
        return self.uri == self.document or self.document == other.document


@dataclass
class Target:
    """What a reference may name: the root of a resource, or one of its definitions."""

    resource: Resource
    pointer: str
    schema: Json = field(default=None)


@dataclass(frozen=True)
class Place:
    """Where a schema is written."""

    resource: Resource
    # The index, among the targets, of the one that the schema is part of.
    rank: int
    # The levels of schemas that may still be opened under it.
    depth: int
    # Whether the instance is below the target's own, so that a reference to anything ends.
    below: bool
    # The type its keywords speak of.
    theme: str

    def inside(self, theme: str, below: bool) -> Place:
        return Place(self.resource, self.rank, self.depth - 1, self.below or below, theme)


def number(value: float) -> int | float:
    """A number as JSON holds it here: an integer when it is whole."""
    rounded = round(value, 6)
    return int(rounded) if rounded == int(rounded) else rounded


def text_of(value: Json) -> str:
    """A text that two values share when they are the same JSON value."""
    return json.dumps(value, sort_keys=True)


def distinct(values: Iterable[Json]) -> list[Json]:
    return list({text_of(value): value for value in values}.values())


class Schemas:
    """The schemas of one case."""

    def __init__(self, draw: Draw, dialect: Dialect, uri: str) -> None:
        self.draw = draw
        self.dialect = dialect
        self.targets: list[Target] = []
        # The references that lead back, by the target they are written in.
        self.loops: list[int] = []
        # What each `$ref`, `$dynamicRef` and `$recursiveRef` first leads to, by its schema's id():
        # with the schema, since one that a later draw replaced would leave its id() to another.
        self.led: dict[int, tuple[Json, Target]] = {}
        self.registry: dict[str, Json] = {}
        self.root = self._case(uri)

    # The case ------------------------------------------------------------------------------------

    def _case(self, uri: str) -> Json:
        """Every resource: first what references may name, then the schemas, which refer to it."""
        draw, dialect = self.draw, self.dialect
        documents = [Resource(uri, uri)]
        for i in range(1 if dialect.openapi else draw.pick((0, 0, 1, 1, 2))):
            documents.append(Resource(f'{uri}/r{i}', f'{uri}/r{i}'))
        pointers = '/components/schemas' if dialect.openapi else f'/{dialect.definitions}'
        plan: list[tuple[Resource, Target | None, dict[str, Target]]] = []
        for i, document in enumerate(documents):
            holds_components = dialect.openapi and i > 0
            root = None if holds_components else Target(document, '')
            if root is not None:
                self.targets.append(root)
            held = {}
            count = 0 if dialect.openapi and i == 0 else 1 + draw.below(3) if holds_components \
                else draw.pick((0, 1, 1, 2))
            for name in ('d0', 'd1', 'd2')[:count]:
                embedded = not dialect.openapi and draw.chance(0.15)
                held[name] = Target(Resource(f'{uri}/{name}{i}', document.uri), '') \
                    if embedded else Target(document, f'{pointers}/{name}')
                self.targets.append(held[name])
            plan.append((document, root, held))
        for target in self.targets:
            if target.pointer == '':
                target.resource.anchored = dialect.level >= 8 and draw.chance(0.6)
        self.loops = [0] * len(self.targets)
        for rank, target in enumerate(self.targets):
            target.schema = self._target(rank, target)
        made = [self._document(*each) for each in plan]
        self.registry = {document.uri: schema
                         for document, schema in list(zip(documents, made))[1:]}
        return made[0]

    def _target(self, rank: int, target: Target) -> Json:
        """The schema of a target; the root of a resource also says what the resource is."""
        theme = self.draw.pick(('object', 'object', 'object', 'array', 'array', 'number', 'string'))
        # The case's own schema goes to the full depth, what it refers to one level less.
        place = Place(target.resource, rank, DEPTH if rank == 0 else DEPTH - 1, False, theme)
        schema: dict[str, Json] = self._object(place)
        if target.pointer == '':
            # Up to draft 7 a `$ref` hides what stands beside it, an `$id` and definitions too.
            if '$ref' in schema and self.dialect.level < 8:
                schema = {'allOf': [schema]}
            if target.resource.anchored:
                if self.dialect.level == 8:
                    schema['$recursiveAnchor'] = True
                else:
                    schema['$anchor' if self.draw.chance(0.15) else '$dynamicAnchor'] = 'node'
        return schema

    def _document(self, document: Resource, root: Target | None,
                  held: dict[str, Target]) -> Json:
        """A whole document, its definitions in it and its keywords in the order of a reader."""
        definitions = {}
        for name, target in held.items():
            schema = target.schema
            if target.resource is not document:
                key = 'id' if self.dialect.level == 4 else '$id'
                # The schema stays the object the instances are drawn from.
                own = dict(schema)
                schema.clear()
                schema.update({key: target.resource.uri, **own})
            definitions[name] = schema
        if root is None:
            return {'openapi': '3.0.3', 'info': {'title': 'Schemas', 'version': '1'}, 'paths': {},
                    'components': {'schemas': definitions}}
        if definitions:
            root.schema[self.dialect.definitions] = definitions
        return root.schema

    def every_anchor_is_read(self) -> bool:
        """Whether the root of each anchored resource is read whenever a part of it is."""
        read: dict[int, Json] = {}
        work: list[Json] = [self.root]
        while work:
            each = work.pop()
            if isinstance(each, list):
                work += each
            elif isinstance(each, dict) and id(each) not in read:
                read[id(each)] = each
                work += [value for name, value in each.items() if name != self.dialect.definitions]
                if id(each) in self.led:
                    work.append(self.led[id(each)][1].schema)
        roots = {target.resource.uri: target for target in self.targets if target.pointer == ''}
        return all(id(roots[target.resource.uri].schema) in read for target in self.targets
                   if id(target.schema) in read and target.resource.anchored)

    # A schema ------------------------------------------------------------------------------------

    def _schema(self, place: Place) -> Json:
        """A schema: a boolean now and then, where the dialect has them."""
        if self.dialect.level >= 6 and self.draw.chance(0.08):
            return self.draw.chance(0.7)
        return self._object(place)

    def _object(self, place: Place) -> dict[str, Json]:
        """A schema of one to three keywords, some of which bring others."""
        draw = self.draw
        choices = self._keywords(place)
        schema: dict[str, Json] = {}
        for _ in range(1 + draw.below(3 if place.depth == DEPTH else 2)):
            choices.pop(draw.below(len(choices)))(place, schema)
            if '$ref' in schema and self.dialect.level < 8:
                return self._beside_a_reference(schema)
        return schema

    def _beside_a_reference(self, schema: dict[str, Json]) -> dict[str, Json]:
        """Up to draft 7 what is beside a `$ref` is ignored: kept at times, to see that it is."""
        if self.dialect.openapi or self.draw.chance(0.6):
            for name in [name for name in schema if name != '$ref']:
                del schema[name]
        return schema

    def _keywords(self, place: Place) -> list[Callable[[Place, dict[str, Json]], None]]:
        """What may be written at a place, each as often as it is to be."""
        level, openapi = self.dialect.level, self.dialect.openapi
        found = [self._type]
        # At the top of a schema a list of values leaves the rest of it little to say.
        if place.depth < DEPTH - 1:
            found += [self._enum]
            found += [self._const] if level >= 6 else []
        found += {
            'object': [self._properties] * 3 + [self._required, self._property_count],
            'array': [self._items] * 3 + [self._unique, self._item_count],
            'number': [self._bounds] * 2 + [self._multiple],
            'string': [self._lengths, self._pattern]}[place.theme]
        if place.theme == 'object' and not openapi:
            found += [self._pattern_properties, self._dependencies]
        if self._references(place):
            found += [self._reference] * 2
        if self._may_lead_back(place) and level >= 8:
            found += [self._dynamic_reference] * 2
        if place.depth > 0:
            found += [self._all_of, self._any_of, self._one_of, self._not]
            found += [self._if] if level >= 7 else []
            if place.theme == 'object' and level >= 6:
                found += [self._property_names]
            if place.theme == 'array' and level >= 6:
                found += [self._contains] * 2
            if level >= 8 and place.theme in ('object', 'array'):
                found += [self._unevaluated] * 3
        return found

    def _theme(self) -> str:
        return self.draw.pick(('object', 'array', 'number', 'number', 'string', 'string'))

    def _below(self, place: Place) -> Json:
        """A schema for a part of the instance."""
        if place.depth <= 0:
            return self._leaf(place)
        return self._schema(place.inside(self._theme(), True))

    def _beside(self, place: Place) -> Json:
        """A schema for the same instance."""
        return self._schema(place.inside(place.theme, False))

    def _leaf(self, place: Place) -> Json:
        schema: dict[str, Json] = {}
        self.draw.pick((self._type, self._enum))(place, schema)
        return schema

    # The keywords of any instance ----------------------------------------------------------------

    def _type(self, place: Place, schema: dict[str, Json]) -> None:
        draw, openapi = self.draw, self.dialect.openapi
        named = 'integer' if place.theme == 'number' and draw.chance(0.4) else place.theme
        one = named if draw.chance(0.85) else draw.pick(TYPES[1:] if openapi else TYPES)
        if openapi:
            schema['type'] = one
            if one == 'array' and 'items' not in schema:
                schema['items'] = self._below(place)
            if draw.chance(0.3):
                schema['nullable'] = draw.chance(0.8)
        elif draw.chance(0.3):
            schema['type'] = [one, *draw.some([t for t in TYPES if t != one], 0, 2)]
        else:
            schema['type'] = one

    def _enum(self, place: Place, schema: dict[str, Json]) -> None:
        schema['enum'] = distinct(self._value(place.theme) for _ in range(1 + self.draw.below(4)))

    def _const(self, place: Place, schema: dict[str, Json]) -> None:
        schema['const'] = self._value(place.theme)

    def _value(self, theme: str) -> Json:
        """A value for `enum` and `const`, most often of the type spoken of."""
        draw = self.draw
        if draw.chance(0.1):
            return draw.pick(SCALARS)
        if theme == 'object':
            return {name: draw.pick(SCALARS) for name in draw.some(NAMES, 0, 2)}
        if theme == 'array':
            return [draw.pick(SCALARS) for _ in range(draw.below(3))]
        return draw.pick(NUMBERS if theme == 'number' else STRINGS)

    def _all_of(self, place: Place, schema: dict[str, Json]) -> None:
        schema['allOf'] = [self._beside(place) for _ in range(1 + self.draw.below(2))]

    def _any_of(self, place: Place, schema: dict[str, Json]) -> None:
        schema['anyOf'] = [self._beside(place) for _ in range(1 + self.draw.below(3))]

    def _one_of(self, place: Place, schema: dict[str, Json]) -> None:
        schema['oneOf'] = [self._beside(place) for _ in range(1 + self.draw.below(3))]

    def _not(self, place: Place, schema: dict[str, Json]) -> None:
        schema['not'] = self._beside(place)

    def _if(self, place: Place, schema: dict[str, Json]) -> None:
        schema['if'] = self._beside(place)
        for name in ('then', 'else'):
            if self.draw.chance(0.75):
                schema[name] = self._beside(place)

    # References ----------------------------------------------------------------------------------

    def _may_lead_back(self, place: Place) -> bool:
        """Whether a reference may name what is written before: it ends, below the instance."""
        return place.below and self.loops[place.rank] < LOOPS

    def _references(self, place: Place) -> list[Target]:
        """The targets a `$ref` may name here: any, else those written after."""
        return [target for target in
                self.targets[0 if self._may_lead_back(place) else place.rank + 1:]
                if target.resource.seen_from(place.resource)]

    def _reference(self, place: Place, schema: dict[str, Json]) -> None:
        targets = self._references(place)
        if not targets:  # the last that may lead back was written since this one was chosen
            self._type(place, schema)
            return
        target = self.draw.pick(targets)
        if any(target is each for each in self.targets[:place.rank + 1]):
            self.loops[place.rank] += 1
        same = target.resource is place.resource
        schema['$ref'] = ('' if same else target.resource.uri) + (
            f'#{target.pointer}' if same or target.pointer else '')
        self.led[id(schema)] = (schema, target)

    def _dynamic_reference(self, place: Place, schema: dict[str, Json]) -> None:
        self.loops[place.rank] += 1
        roots = [target for target in self.targets if target.pointer == '']
        own = next(target for target in roots if target.resource is place.resource)
        if self.dialect.level == 8:
            schema['$recursiveRef'] = '#'
            self.led[id(schema)] = (schema, own)
            return
        anchored = [target for target in roots if target.resource.anchored
                    and target.resource.seen_from(place.resource)]
        if not anchored:
            schema['$ref'] = '#'
            self.led[id(schema)] = (schema, own)
            return
        target = own if own in anchored and self.draw.chance(0.7) else self.draw.pick(anchored)
        schema['$dynamicRef'] = ('' if target is own else target.resource.uri) + '#node'
        self.led[id(schema)] = (schema, target)

    # The keywords of an object -------------------------------------------------------------------

    def _properties(self, place: Place, schema: dict[str, Json]) -> None:
        schema['properties'] = {
            name: self._below(place) for name in self.draw.some(NAMES, 1, 3)}
        if self.draw.chance(0.4):
            self._additional(place, schema, 'additionalProperties')

    def _pattern_properties(self, place: Place, schema: dict[str, Json]) -> None:
        schema['patternProperties'] = {
            pattern: self._below(place) for pattern, _ in self.draw.some(PATTERNS, 1, 2)}
        if self.draw.chance(0.4):
            self._additional(place, schema, 'additionalProperties')

    def _additional(self, place: Place, schema: dict[str, Json], keyword: str) -> None:
        """A keyword for the rest, whose value is a boolean in every dialect too."""
        schema[keyword] = self.draw.chance(0.2) if self.draw.chance(0.5) else self._below(place)

    def _required(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        schema['required'] = self.draw.some(NAMES, 1, 2)

    def _property_count(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        self._range(schema, 'minProperties', 'maxProperties', 4)

    def _range(self, schema: dict[str, Json], least: str, most: str, up_to: int) -> None:
        """One bound of a count, or both."""
        which = self.draw.below(3)
        low = self.draw.below(up_to)
        if which != 1:
            schema[least] = low
        if which != 0:
            schema[most] = low + self.draw.below(up_to - 1)

    def _dependencies(self, place: Place, schema: dict[str, Json]) -> None:
        draw = self.draw
        names = draw.some(NAMES, 1, 2)
        with_schemas = place.depth > 0 and draw.chance(0.5)

        def needed() -> Json:
            return self._beside(place) if with_schemas else draw.some(NAMES, 1, 2)

        keyword = 'dependencies' if self.dialect.level < 8 else (
            'dependentSchemas' if with_schemas else 'dependentRequired')
        schema[keyword] = {name: needed() for name in names}

    def _property_names(self, place: Place, schema: dict[str, Json]) -> None:
        schema['propertyNames'] = self._schema(place.inside('string', True))

    def _unevaluated(self, place: Place, schema: dict[str, Json]) -> None:
        """The keyword for what no other evaluated, beside something that evaluates."""
        self._additional(place, schema, 'unevaluatedProperties' if place.theme == 'object'
                         else 'unevaluatedItems')
        self.draw.pick((self._all_of, self._any_of, self._one_of, self._if, self._not))(
            place, schema)

    # The keywords of an array --------------------------------------------------------------------

    def _items(self, place: Place, schema: dict[str, Json]) -> None:
        """One schema for every item, or one for each of the first and one for the rest."""
        draw, level = self.draw, self.dialect.level
        if self.dialect.openapi or draw.chance(0.4):
            schema['items'] = self._below(place)
            return
        schema['prefixItems' if level == 9 else 'items'] = [
            self._below(place) for _ in range(1 + draw.below(3))]
        if draw.chance(0.5):
            if level == 9:
                schema['items'] = self._below(place)
            else:
                self._additional(place, schema, 'additionalItems')

    def _contains(self, place: Place, schema: dict[str, Json]) -> None:
        schema['contains'] = self._below(place)
        if self.dialect.level >= 8 and self.draw.chance(0.6):
            self._range(schema, 'minContains', 'maxContains', 3)

    def _unique(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        schema['uniqueItems'] = self.draw.chance(0.9)

    def _item_count(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        self._range(schema, 'minItems', 'maxItems', 4)

    # The keywords of a number and of a string ----------------------------------------------------

    def _bounds(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        draw = self.draw
        for inclusive, exclusive in draw.some((('minimum', 'exclusiveMinimum'),
                                               ('maximum', 'exclusiveMaximum')), 1, 2):
            bound = draw.pick(BOUNDS)
            if self.dialect.level == 4:
                schema[inclusive] = bound
                if draw.chance(0.5):
                    schema[exclusive] = draw.chance(0.7)
            else:
                schema[exclusive if draw.chance(0.5) else inclusive] = bound

    def _multiple(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        schema['multipleOf'] = 1 + self.draw.below(5)

    def _lengths(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        self._range(schema, 'minLength', 'maxLength', 4)

    def _pattern(self, place: Place, schema: dict[str, Json]) -> None:
        del place
        schema['pattern'] = self.draw.pick(PATTERNS)[0]


class Instances:
    """Instances drawn from a schema: near what it asks for, on both sides of each bound."""

    def __init__(self, draw: Draw, schemas: Schemas) -> None:
        self.draw = draw
        self.schemas = schemas

    def of(self, count: int) -> list[Json]:
        """That many, each once, the last without a look at the schema."""
        found: dict[str, Json] = {}
        while len(found) < count - 1:
            instance = self._near(self.schemas.root, DEPTH - 1) if self.draw.chance(0.9) \
                else self._any(2)
            found.setdefault(text_of(instance), instance)
        while len(found) < count:
            instance = self._any(2)
            found.setdefault(text_of(instance), instance)
        return list(found.values())

    def _any(self, depth: int) -> Json:
        draw = self.draw
        kind = draw.below(4) if depth > 0 else 2
        if kind == 0:
            return {name: self._any(depth - 1) for name in draw.some(NAMES, 0, 3)}
        if kind == 1:
            return [self._any(depth - 1) for _ in range(draw.below(4))]
        return draw.pick(SCALARS)

    def _in_place(self, schema: Json) -> list[dict[str, Json]]:
        """The schemas that speak of the same instance, through applicators and references."""
        found: dict[int, dict[str, Json]] = {}
        work = [schema]
        while work:
            each = work.pop()
            if not isinstance(each, dict) or id(each) in found:
                continue
            found[id(each)] = each
            for name in ('allOf', 'anyOf', 'oneOf'):
                work += each.get(name, [])
            work += [each[name] for name in ('not', 'if', 'then', 'else') if name in each]
            for name in ('dependentSchemas', 'dependencies'):
                work += each.get(name, {}).values()
            if id(each) in self.schemas.led:
                work.append(self.schemas.led[id(each)][1].schema)
        return list(found.values())

    def _near(self, schema: Json, depth: int) -> Json:
        """A value that the schema has an opinion about."""
        draw = self.draw
        nodes = self._in_place(schema)
        values = [value for node in nodes for value in node.get('enum', [])]
        values += [node['const'] for node in nodes if 'const' in node]
        if values and draw.chance(0.4):
            return draw.pick(values)
        kinds = [kind for node in nodes for kind, words in THEMES.items()
                 if any(word in node for word in words)]
        for node in nodes:
            named = node.get('type', [])
            kinds += [named] if isinstance(named, str) else named
            kinds += ['null'] if node.get('nullable') else []
        kind = draw.pick(kinds) if kinds and draw.chance(0.92) else ''
        if kind == 'object' and depth > 0:
            return self._object(nodes, depth)
        if kind == 'array' and depth > 0:
            return self._array(nodes, depth)
        if kind in ('number', 'integer'):
            return self._number(nodes)
        if kind == 'string':
            return self._string(nodes)
        if kind == 'boolean':
            return draw.chance(0.5)
        return None if kind == 'null' else self._any(depth - 1)

    def _part(self, schemas: list[Json], depth: int) -> Json:
        """A value for a part that some schemas speak of."""
        if schemas and self.draw.chance(0.8):
            return self._near(self.draw.pick(schemas), depth - 1)
        return self._any(depth - 1)

    def _count(self, nodes: list[dict[str, Json]], words: Sequence[str], usual: int) -> int:
        """A count at a bound, or beside one."""
        bounds = [node[word] for node in nodes for word in words if word in node]
        if bounds and self.draw.chance(0.7):
            return max(0, self.draw.pick(bounds) + self.draw.below(3) - 1)
        return self.draw.below(usual + 2)

    def _object(self, nodes: list[dict[str, Json]], depth: int) -> dict[str, Json]:
        draw = self.draw
        spoken: dict[str, list[Json]] = {}
        needed: list[str] = []
        rest: list[Json] = []
        samples = {pattern: found for pattern, found in PATTERNS}
        for node in nodes:
            needed += node.get('required', [])
            for name, schema in node.get('properties', {}).items():
                spoken.setdefault(name, []).append(schema)
            for pattern, schema in node.get('patternProperties', {}).items():
                spoken.setdefault(draw.pick(samples[pattern]), []).append(schema)
            for word in ('dependentRequired', 'dependentSchemas', 'dependencies'):
                for name, names in node.get(word, {}).items():
                    for each in [name, *(names if isinstance(names, list) else [])]:
                        spoken.setdefault(each, [])
            if isinstance(node.get('propertyNames'), dict):
                name = self._near(node['propertyNames'], 0)
                spoken.setdefault(name if isinstance(name, str) else 'a', [])
            rest += [node[word] for word in ('additionalProperties', 'unevaluatedProperties')
                     if isinstance(node.get(word), dict)]
        names = list(needed) if draw.chance(0.85) else []
        pool = [name for name in [*spoken, *draw.some(NAMES, 0, 2)] if name not in names]
        count = self._count(nodes, ('minProperties', 'maxProperties'), len(spoken))
        names += draw.some(pool, count, count)
        return {name: self._part(spoken.get(name) or rest, depth) for name in names}

    def _array(self, nodes: list[dict[str, Json]], depth: int) -> list[Json]:
        draw = self.draw
        first: list[list[Json]] = []
        rest: list[Json] = []
        for node in nodes:
            for word in ('prefixItems', 'items'):
                if isinstance(node.get(word), list):
                    first.append(node[word])
            rest += [node[word] for word in (
                'items', 'additionalItems', 'contains', 'unevaluatedItems')
                if isinstance(node.get(word), dict)]
        count = self._count(nodes, ('minItems', 'maxItems', 'minContains', 'maxContains'),
                            max(map(len, first), default=1))
        items: list[Json] = []
        for i in range(count):
            spoken = [schemas[i] for schemas in first if i < len(schemas)]
            items.append(draw.pick(items) if items and draw.chance(0.15)
                         else self._part(spoken or rest, depth))
        return items

    def _number(self, nodes: list[dict[str, Json]]) -> int | float:
        draw = self.draw
        near = [value for node in nodes for word in THEMES['number'][:4]
                if not isinstance(value := node.get(word, True), bool)]
        multiples = [node['multipleOf'] for node in nodes if 'multipleOf' in node]
        if near and draw.chance(0.6):
            return number(draw.pick(near) + draw.pick((-1, -0.5, 0, 0, 0.5, 1)))
        if multiples and draw.chance(0.7):
            return number(draw.pick(multiples) * draw.below(5) + draw.pick((0, 0, 0, 1, 0.5)))
        return draw.pick(NUMBERS)

    def _string(self, nodes: list[dict[str, Json]]) -> str:
        draw = self.draw
        samples = [text for node in nodes for pattern, found in PATTERNS
                   if node.get('pattern') == pattern for text in found]
        if samples and draw.chance(0.6):
            return draw.pick(samples)
        if draw.chance(0.6):
            count = self._count(nodes, ('minLength', 'maxLength'), 2)
            return ''.join(draw.pick(('a', 'b', '\u00e9', '\U0001f600')) for _ in range(count))
        return draw.pick(STRINGS)


def case_of(draw: Draw, dialect: Dialect, identifier: int) -> Json:
    schemas = Schemas(draw, dialect, f'{BASE}/{dialect.name}/{identifier}')
    while not schemas.every_anchor_is_read():
        schemas = Schemas(draw, dialect, f'{BASE}/{dialect.name}/{identifier}')
    return {'id': identifier, 'schema': schemas.root, 'registry': schemas.registry,
            'instances': Instances(draw, schemas).of(INSTANCES)}


def main() -> None:
    """Writes each file, its dialect named by the file's own name."""
    paths = [Path(argument) for argument in sys.argv[1:]]
    if not paths or any(path.stem not in DIALECTS for path in paths):
        sys.exit(f'usage: generate.py <{"|".join(DIALECTS)}>.json...')
    for path in paths:
        draw = Draw(20261219 + list(DIALECTS).index(path.stem))
        lines = [json.dumps(case_of(draw, DIALECTS[path.stem], identifier), separators=(',', ':'))
                 for identifier in range(CASES)]
        path.write_bytes(('[\n' + ',\n'.join(lines) + '\n]\n').encode('ascii'))


if __name__ == '__main__':
    main()
