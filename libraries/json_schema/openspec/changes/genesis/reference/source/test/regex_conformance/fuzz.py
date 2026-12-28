#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""The fuzz and the spike's cases of the regex conformance test, as patterns and their texts.

Usage: fuzz.py <lexical's tools/generate_patterns.py> <fuzz.json> <spike.json>

fuzz.json holds the study's fuzz (reference/research, "Boost.Regex as webcpp's ECMA-262 engine",
section 1): seeds 2 to 9, 3,000 patterns each, every pattern followed by four texts of up to
seven characters chosen for case folding and line terminators. The grammar is lexical's, whose
tools/generate_patterns.py draws the same patterns and drops the texts: this script loads it by
the path given and keeps them, so that both libraries read one grammar. spike.json holds the
cases of the spike's section 2.6, which the suite does not test (JSON_SCHEMA_ENGINE_SPIKE.md);
its runaway searches are not here, V8 having no answer to them, and the regex test has them.

Each file is a JSON array, one record a line, [pattern, [texts...]], a pattern's texts in the
order first drawn, every character outside printable ASCII escaped; a pattern without texts is
asked only whether it compiles. The oracle (oracle/v8.mjs, the own lane regex-oracle) writes
V8's answers to them in fuzz/expected/. Two runs write the same bytes.
"""

from __future__ import annotations

import importlib.machinery
import importlib.util
import json
import random
import sys
from pathlib import Path
from typing import Any

# The spike's section 2.6: searches, then compiles.
SPIKE: list[tuple[str, list[str]]] = [
    ('^abc$', ['abc\n', 'x\nabc']),
    ('^a.c$', ['a\nc', 'a\u2028c']),
    ('^.$', ['\U0001F432']),
    ('^[^a]$', ['\u00e9']),
    ('A', ['A']),
    ('\\u{1F432}', ['\U0001F432']),
    ('^\\p{Lu}+$', ['\u00c9COLE']),
    ('^\\p{Script=Greek}+$', ['\u03c0\u03bb']),
    ('(?<=\\$\\d*)x', ['$12x']),
    ('a{,5}', []),
    ('\\Z', []),
    ('a++', []),
    ('(?>a)', []),
    ('\\Qa.b\\E', []),
    ('[[:alpha:]]', []),
    ('(?i:a)b', []),
]


def load_grammar(path: Path) -> Any:
    """lexical's generator, loaded by its path, its sibling generate_tables importable."""
    sys.path.insert(0, str(path.parent))
    loader = importlib.machinery.SourceFileLoader('generate_patterns', str(path))
    spec = importlib.util.spec_from_loader('generate_patterns', loader)
    if spec is None:
        raise SystemExit(f'cannot load {path}')
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


def fuzz(grammar: Any) -> list[tuple[str, list[str]]]:
    """The study's draws, as lexical's fuzz_patterns makes them, the texts kept."""
    texts: dict[str, list[str]] = {}
    for seed in grammar.SEEDS:
        rng = random.Random(seed)
        for _ in range(grammar.PATTERNS_PER_SEED):
            pattern = grammar.fuzz_pattern(rng)
            kept = texts.setdefault(pattern, [])
            for _ in range(grammar.SUBJECTS_PER_PATTERN):
                text = ''.join(rng.choice(grammar.ALPHA) for _ in range(rng.randint(0, 7)))
                if text not in kept:
                    kept.append(text)
    return list(texts.items())


def write(path: Path, records: list[tuple[str, list[str]]]) -> None:
    with open(path, 'w', encoding='ascii', newline='\n') as out:
        out.write('[\n')
        out.write(',\n'.join(json.dumps([p, t]) for p, t in records))
        out.write('\n]\n')


def main(argv: list[str]) -> int:
    if len(argv) != 4:
        print('usage: fuzz.py <generate_patterns.py> <fuzz.json> <spike.json>', file=sys.stderr)
        return 2
    grammar = load_grammar(Path(argv[1]).resolve())
    records = fuzz(grammar)
    write(Path(argv[2]), records)
    write(Path(argv[3]), SPIKE)
    queries = sum(len(t) for _, t in records)
    print(f'{len(records)} fuzz patterns, {queries} texts; {len(SPIKE)} spike cases')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
