// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The differential test's oracle: two other implementations of JSON Schema answer the cases of
// the cases directory, which ../generate.py writes. For each file <dialect>.json it writes, in
// the output directory, <dialect>.jsonl, one line a case:
// {"id": N, "hyperjump": [V, ...], "corvus": [V, ...]}, with a verdict an instance, in the
// order of the case. OpenAPI 3.0 has the verdicts of Hyperjump alone: Corvus does not read it.
//
// Nothing is fetched: every document a case names is in its registry. A reference that throws
// stops the oracle, which names the dialect and the case.
//
// Usage: node verdicts.mjs <cases directory> <output directory>

import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { compile, Dialect } from '@corvus-dotnet/json-schema';
import { registerSchema, unregisterSchema, validate } from '@hyperjump/json-schema/draft-2020-12';
import '@hyperjump/json-schema/draft-2019-09';
import '@hyperjump/json-schema/draft-07';
import '@hyperjump/json-schema/draft-06';
import '@hyperjump/json-schema/draft-04';
import '@hyperjump/json-schema/openapi-3-0';

const [cases, output] = process.argv.slice(2);
if (cases === undefined || output === undefined) {
  console.error('usage: node verdicts.mjs <cases directory> <output directory>');
  process.exit(2);
}

globalThis.fetch = (uri) => {
  throw new Error(`the oracle fetches nothing, and was asked for ${uri}`);
};

// The dialect of a schema that does not name one, as each reference names it; `documents` is
// that of the registry's documents where it is another.
const dialects = {
  'draft2020-12': {
    hyperjump: 'https://json-schema.org/draft/2020-12/schema',
    corvus: Dialect.Draft202012,
  },
  'draft2019-09': {
    hyperjump: 'https://json-schema.org/draft/2019-09/schema',
    corvus: Dialect.Draft201909,
  },
  draft7: { hyperjump: 'http://json-schema.org/draft-07/schema', corvus: Dialect.Draft7 },
  draft6: { hyperjump: 'http://json-schema.org/draft-06/schema', corvus: Dialect.Draft6 },
  draft4: { hyperjump: 'http://json-schema.org/draft-04/schema', corvus: Dialect.Draft4 },
  'openapi3-0': {
    hyperjump: 'https://spec.openapis.org/oas/3.0/dialect',
    documents: 'https://spec.openapis.org/oas/3.0/schema',
  },
};

/** Hyperjump's verdicts: its registry holds the case's documents while it answers. */
async function hyperjump({ schema, registry, instances }, root, dialect) {
  registerSchema(schema, root, dialect.hyperjump);
  for (const [uri, document] of Object.entries(registry)) {
    registerSchema(document, uri, dialect.documents ?? dialect.hyperjump);
  }
  const check = await validate(root);
  const verdicts = instances.map((instance) => check(instance).valid);
  for (const uri of [root, ...Object.keys(registry)]) {
    unregisterSchema(uri);
  }
  return verdicts;
}

/** Corvus's verdicts. */
function corvus({ schema, registry, instances }, root, dialect) {
  const check = compile(schema, {
    baseUri: root,
    defaultDialect: dialect.corvus,
    resolveDocument: (uri) => registry[uri],
  });
  return instances.map((instance) => check(instance));
}

mkdirSync(output, { recursive: true });
for (const file of readdirSync(cases).filter((name) => name.endsWith('.json')).sort()) {
  const name = file.replace(/\.json$/, '');
  const dialect = dialects[name];
  const lines = [];
  for (const each of JSON.parse(readFileSync(join(cases, file), 'utf8'))) {
    const root = `https://webcpp.test/differential/${name}/${each.id}`;
    try {
      const line = { id: each.id, hyperjump: await hyperjump(each, root, dialect) };
      if (dialect.corvus !== undefined) {
        line.corvus = corvus(each, root, dialect);
      }
      lines.push(`${JSON.stringify(line)}\n`);
    } catch (error) {
      throw new Error(`${name}, case ${each.id}: a reference threw`, { cause: error });
    }
  }
  writeFileSync(join(output, `${name}.jsonl`), lines.join(''));
}
