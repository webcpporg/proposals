// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The regex conformance test's oracle: V8, through Node, answers the patterns and texts of the
// cases directory (fuzz.py writes them) as JSON Schema asks them. For each file <name>.json of
// [pattern, [texts...]] records it writes, in the output directory, <name>.jsonl, one record a
// line in the corvus-dotnet corpus's form, which corpus.cpp reads beside that corpus:
// {"pattern", "flags": "", "valid": {"unicode"}, "tests": [{"text", "unicode"}]}.
//
// A search is answered as ECMA-262 defines one (RegExpBuiltinExec): a sticky match tried from
// each code point boundary in turn, so that V8's own search optimisations play no part. V8 14.6
// (Node 26.7.0, the CI's) answers `/[^a]$/u.test("\u{10400}")` false through `test`, and true
// through this; where `test` and this differ, the case is listed in deviations.json, and the
// answer is this one, still V8's.
//
// Usage: node v8.mjs <cases directory> <output directory>

import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [cases, output] = process.argv.slice(2);
if (cases === undefined || output === undefined) {
  console.error('usage: node v8.mjs <cases directory> <output directory>');
  process.exit(2);
}

/** Whether `pattern` matches somewhere in `text`, tried from each code point boundary. */
function search(pattern, text) {
  const re = new RegExp(pattern, 'uy');
  for (let i = 0; ; ) {
    re.lastIndex = i;
    if (re.test(text)) {
      return true;
    }
    if (i >= text.length) {
      return false;
    }
    i += text.codePointAt(i) > 0xffff ? 2 : 1;
  }
}

// The records whose V8 answers depart from ECMA-262 in a way no sticky scan corrects, each with
// the corvus-dotnet corpus's name for its kind: marked `v8_deviation`, which corpus.cpp skips.
const knownDeviations = new Map([
  // `(?i:...)` in one alternative folds `\W` in another: "U+017F" is no word character outside i.
  [String.raw`^(?:\.{1,2}?.{1,}(?i:\p{L})|[^\W\d])`, 'modifier-group'],
]);

const deviations = [];
mkdirSync(output, { recursive: true });
for (const file of readdirSync(cases).filter((f) => f.endsWith('.json')).sort()) {
  const name = file.replace(/\.json$/, '');
  const lines = [];
  for (const [pattern, texts] of JSON.parse(readFileSync(join(cases, file), 'utf8'))) {
    let valid = true;
    try {
      new RegExp(pattern, 'u');
    } catch (error) {
      if (!(error instanceof SyntaxError)) {
        throw error;
      }
      valid = false;
    }
    const record = { pattern, flags: '', valid: { unicode: valid } };
    if (knownDeviations.has(pattern)) {
      record.v8_deviation = true;
      record.deviation = knownDeviations.get(pattern);
    }
    if (valid && texts.length > 0) {
      record.tests = texts.map((text) => {
        const answer = search(pattern, text);
        if (new RegExp(pattern, 'u').test(text) !== answer) {
          deviations.push([name, pattern, text, answer]);
        }
        return { text, unicode: answer };
      });
    }
    lines.push(JSON.stringify(record));
  }
  writeFileSync(join(output, `${name}.jsonl`), lines.join('\n') + '\n');
}
writeFileSync(
  join(output, 'deviations.json'),
  `[\n${deviations.map((d) => JSON.stringify(d)).join(',\n')}\n]\n`,
);
