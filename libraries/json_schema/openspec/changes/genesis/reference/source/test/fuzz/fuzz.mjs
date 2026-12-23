// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Runs a libFuzzer target for --seconds, with a fixed seed and 10 s for any one input, from a
// scratch corpus: the cases of the official suite at --suite, each a schema (--form schema) or a
// schema and an instance (--form instance), and what the lane once failed on, --regressions. The
// suite's text is written into the scratch directory alone, never into the source tree. It passes
// with the target's exit status: libFuzzer exits 0 when the time ran out with no crash, and with
// another status on a crash, a sanitizer's report, a timeout or a leak. Each input that libFuzzer
// wrote as an artifact is printed in base64, so that the log alone reproduces it: `base64 -d >
// input` into test/fuzz/regressions, where fuzz_regressions replays it on every lane.
import {spawnSync} from 'node:child_process'
import {
    mkdirSync,
    mkdtempSync,
    readdirSync,
    readFileSync,
    rmSync,
    writeFileSync,
} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'

const option = name => {
    const at = process.argv.indexOf(name)
    if (at === -1 || at + 1 >= process.argv.length - 1) {
        console.error(`fuzz.mjs: ${name} <value> is required, before the program`)
        process.exit(1)
    }
    return process.argv[at + 1]
}
const program = process.argv[process.argv.length - 1]
const suite = option('--suite')
const regressions = option('--regressions')
const form = option('--form')
const seconds = option('--seconds')

// The first byte of an input, which names its dialect (bodies.hpp), by the suite's directory; draft
// 4's cases are read as OpenAPI 3.0's too, which has no suite.
const DIALECTS = [
    ['0', 'draft2020-12'],
    ['1', 'draft2019-09'],
    ['2', 'draft7'],
    ['3', 'draft6'],
    ['4', 'draft4'],
    ['5', 'draft4'],
]

// JSON as the suite writes it: a number keeps its text, `1.0` and those no double holds.
const parsed = text => JSON.parse(text, (key, value, {source}) =>
    typeof value === 'number' ? JSON.rawJSON(source) : value)

const inputs = new Set()
for (const [first, dialect] of DIALECTS) {
    const directory = join(suite, 'tests', dialect)
    const files = readdirSync(directory, {recursive: true}).filter(name => name.endsWith('.json'))
    for (const file of files.sort()) {
        for (const {schema, tests} of parsed(readFileSync(join(directory, file), 'utf8'))) {
            const start = first + JSON.stringify(schema)
            if (form === 'schema') {
                inputs.add(start)
                continue
            }
            for (const {data} of tests) {
                inputs.add(`${start}\0${JSON.stringify(data)}`)
            }
        }
    }
}
if (inputs.size === 0) {
    console.error(`fuzz.mjs: no case under ${suite}`)
    process.exit(1)
}
const scratch = mkdtempSync(join(tmpdir(), 'webcpp-json-schema-fuzz-'))
const corpus = join(scratch, 'corpus')
const artifacts = join(scratch, 'artifacts')
mkdirSync(corpus)
mkdirSync(artifacts)
let count = 0
for (const input of inputs) {
    writeFileSync(join(corpus, `suite-${count++}`), input)
}
for (const name of readdirSync(regressions)) {
    if (name !== '.gitattributes') {
        writeFileSync(join(corpus, `regression-${name}`), readFileSync(join(regressions, name)))
    }
}

const run = spawnSync(program, [`-max_total_time=${seconds}`, '-seed=20261223', '-timeout=10',
    '-print_final_stats=1', `-artifact_prefix=${artifacts}/`, corpus], {stdio: 'inherit'})
let status = run.status ?? 1
if (run.error) {
    console.error(`fuzz.mjs: ${program} could not run: ${run.error.message}`)
    status = 1
} else if (run.signal) {
    console.error(`fuzz.mjs: ${program} ended by ${run.signal}`)
}
for (const name of readdirSync(artifacts).sort()) {
    const input = readFileSync(join(artifacts, name))
    console.error(`fuzz.mjs: ${name}, ${input.length} bytes, in base64: ${input.toString('base64')}`)
}
rmSync(scratch, {recursive: true, force: true})
process.exit(status)
