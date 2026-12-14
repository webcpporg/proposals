// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Writes the records corpus.cpp reads from the corvus-dotnet corpus of V8's answers
// (https://github.com/corvus-dotnet/ecma262-regex-test-data), asking each pattern as JSON Schema
// asks it: in u mode, a record's flags i, m and s as a modifier group, `(?ims:pattern)`, which
// means the same, and only texts that are well-formed UTF-8. It answers each again with this
// Node's V8, keeps both answers, and prints by family where the two V8s disagree; an answer of the
// corpus's that the overlay of Unicode 18.0 changes is counted apart.
//
// Skipped: the records the corpus marks `v8_deviation`, and the files JSON Schema cannot ask
// (captures.jsonl and exec/, which ask for positions; ill-formed-utf8.jsonl, lone-surrogates.jsonl
// and test262-lone-surrogates.jsonl, whose texts are not UTF-8).
//
// A record: `R <family> <line> <flags or -> <V8 valid> <here valid> <base64 pattern>`, then one
// `T <V8 answer> <here answer> <base64 text>` per test, fields separated by tabs.
//
// Usage: node records.mjs <corpus>/data <records.tsv>
import { createWriteStream, readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

const [dir, outPath] = process.argv.slice(2);
if (!dir || !outPath) {
  console.error("usage: node records.mjs <corpus>/data <records.tsv>");
  process.exit(2);
}
const skipped = new Set([
  "captures.jsonl",
  "ill-formed-utf8.jsonl",
  "lone-surrogates.jsonl",
  "test262-lone-surrogates.jsonl",
]);
const files = readdirSync(dir)
  .filter((f) => f.endsWith(".jsonl") && !skipped.has(f))
  .sort();

// The answers Unicode 18.0 changes, to tell a change of V8 from one of Unicode.
const unicode18 = new Set();
for (const line of readFileSync(join(dir, "unicode/18.0.jsonl"), "utf8").split("\n")) {
  if (!line) continue;
  const o = JSON.parse(line);
  if (o.grammar === "unicode" && o.test !== undefined) {
    unicode18.add(`${o.file}:${o.line}:${o.test}`);
  }
}

const out = createWriteStream(outPath);
const base64 = (s) => Buffer.from(s, "utf8").toString("base64");
const totals = {};
const examples = [];
const note = (kind, text) => {
  if (examples.filter((e) => e.kind === kind).length < 8) examples.push({ kind, text });
};

for (const file of files) {
  const family = file.replace(/\.jsonl$/, "");
  const t = (totals[family] = {
    records: 0,
    deviation: 0,
    lone_pattern: 0,
    flagged: 0,
    valid: 0,
    validity_differs: 0,
    tests: 0,
    lone_text: 0,
    test_deviation: 0,
    differs: 0,
    differs_unicode18: 0,
    differs_flagged: 0,
  });
  const lines = readFileSync(join(dir, file), "utf8").split("\n");
  for (let n = 0; n < lines.length; ++n) {
    if (!lines[n]) continue;
    const r = JSON.parse(lines[n]);
    ++t.records;
    if (r.v8_deviation) {
      ++t.deviation;
      continue;
    }
    if (!r.pattern.isWellFormed()) {
      ++t.lone_pattern;
      continue;
    }
    const flags = r.flags ?? "";
    if (flags) ++t.flagged;
    const pattern = flags ? `(?${flags}:${r.pattern})` : r.pattern;
    let re = null;
    try {
      re = new RegExp(pattern, "u");
    } catch {
      re = null;
    }
    const valid = r.valid.unicode;
    if (valid) ++t.valid;
    if ((re !== null) !== valid) {
      ++t.validity_differs;
      note("validity", `${family}:${n + 1} /${pattern}/u corpus=${valid} here=${re !== null}`);
    }
    out.write(
      `R\t${family}\t${n + 1}\t${flags || "-"}\t${+valid}\t${+(re !== null)}\t${base64(pattern)}\n`,
    );
    if (!valid || re === null || !r.tests) continue;
    r.tests.forEach((test, i) => {
      if (test.unicode === undefined) return;
      if (test.v8_deviation) {
        ++t.test_deviation;
        return;
      }
      if (!test.text.isWellFormed()) {
        ++t.lone_text;
        return;
      }
      ++t.tests;
      const here = re.test(test.text);
      re.lastIndex = 0;
      if (here !== test.unicode) {
        const kind = unicode18.has(`${file}:${n + 1}:${i}`) ? "unicode18" : flags ? "flags" : "v8";
        ++t[kind === "unicode18" ? "differs_unicode18" : kind === "flags" ? "differs_flagged" : "differs"];
        note(
          kind,
          `${family}:${n + 1}#${i} /${pattern}/u ${JSON.stringify(test.text).slice(0, 60)} ` +
            `corpus=${test.unicode} here=${here}`,
        );
      }
      out.write(`T\t${+test.unicode}\t${+here}\t${base64(test.text)}\n`);
    });
  }
}
out.end();

console.log(`node ${process.version}, V8 ${process.versions.v8}, Unicode ${process.versions.unicode}`);
const columns = Object.keys(Object.values(totals)[0]);
console.log(["family", ...columns].join("\t"));
const sum = Object.fromEntries(columns.map((c) => [c, 0]));
for (const [family, t] of Object.entries(totals)) {
  console.log([family, ...columns.map((c) => t[c])].join("\t"));
  for (const c of columns) sum[c] += t[c];
}
console.log(["TOTAL", ...columns.map((c) => sum[c])].join("\t"));
for (const e of examples) console.log(`  [${e.kind}] ${e.text}`);
