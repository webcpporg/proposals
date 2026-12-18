// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { hrtime } from 'node:process'
import { setImmediate } from 'node:timers/promises'
import bencode from 'bencode'

assert.equal(process.versions.node, '24.22.3')
const pkg = JSON.parse(readFileSync(new URL('node_modules/bencode/package.json', import.meta.url)))
assert.equal(pkg.version, '4.0.1')

// Read the exact frames produced from the C++ fixture generator.
const source = readFileSync(0)
const fixtures = []
for (let offset = 0; offset < source.length;) {
  const end = source.indexOf(10, offset)
  assert.ok(end > offset)
  const [name, batch, length] = source.toString('ascii', offset, end).split(' ')
  const input = source.subarray(end + 1, end + 1 + Number(length))
  assert.equal(input.length, Number(length))
  fixtures.push({ name, batch: Number(batch), input })
  offset = end + 1 + input.length
}
const counts = { datagram: 8192, metadata: 64, depth48: 1024, keys256: 1024 }
assert.deepEqual(fixtures.map(f => f.name), Object.keys(counts))

function check ({ input, name }) {
  const copy = Buffer.from(input)
  const tree = bencode.decode(copy)
  assert.equal(bencode.decode.position, input.length)
  assert.deepEqual(Buffer.from(bencode.encode(tree)), input)
  if (name === 'datagram' || name === 'metadata') {
    const payload = name === 'datagram' ? tree.a.id : tree.info.pieces
    assert.ok(payload instanceof Uint8Array)
    assert.equal(payload.length, name === 'datagram' ? 20 : 262140)
    const saved = Buffer.from(payload)
    copy.fill(0)
    assert.deepEqual(Buffer.from(payload), saved)
    bencode.decode.data.fill(0)
    assert.deepEqual(Buffer.from(payload), saved)
  } else if (name === 'depth48') {
    let child = tree
    for (let i = 0; i < 48; i++) {
      assert.ok(Array.isArray(child) && child.length === 1)
      child = child[0]
    }
    assert.equal(child, 1)
  } else {
    assert.equal(Object.keys(tree).length, 256)
    assert.equal(tree.common__1255, 1255)
  }
}

// Let each result escape. Keep just the latest one between calls.
let last
function run (input, batch) {
  for (let i = 0; i < batch; i++) last = bencode.decode(input)
}

function timing ({ name, input, batch }) {
  const values = []
  for (let i = 0; i < 31; i++) {
    const start = hrtime.bigint()
    run(input, batch)
    values.push(Number(hrtime.bigint() - start) / batch)
  }
  assert.deepEqual(Buffer.from(bencode.encode(last)), input)
  values.sort((a, b) => a - b)
  console.log([name, input.length, batch, values[15].toFixed(3), values[29].toFixed(3)].join(','))
}

async function snapshot () {
  global.gc()
  await setImmediate()
  global.gc()
  await setImmediate()
  return process.memoryUsage()
}

async function retention ({ name, input }) {
  const count = counts[name]
  const trials = []
  for (let trial = 0; trial < 5; trial++) {
    const roots = Array(count).fill(null)
    const before = await snapshot()
    for (let i = 0; i < count; i++) roots[i] = bencode.decode(input)
    const after = await snapshot()
    const heap = (after.heapUsed - before.heapUsed) / count
    const buffers = (after.arrayBuffers - before.arrayBuffers) / count
    trials.push({ heap, buffers, total: heap + buffers })
    assert.deepEqual(Buffer.from(bencode.encode(roots[0])), input)
    assert.notEqual(roots[0], roots[count - 1])
    roots.fill(null)
    await setImmediate()
  }
  trials.sort((a, b) => a.total - b.total)
  const middle = trials[2]
  const values = [middle.heap, middle.buffers, middle.total, trials[0].total, trials[4].total]
  console.log([name, input.length, count, ...values.map(v => v.toFixed(1))].join(','))
}

const memory = process.argv[2] === 'retention'
assert.ok(memory || process.argv[2] === 'timing')
if (memory) assert.equal(typeof global.gc, 'function')
fixtures.forEach(check)
console.log(memory
  ? 'case,bytes,roots,heap_used_B,array_buffers_B,retained_B,min_B,max_B'
  : 'case,bytes,batch,median_ns,p95_ns')
for (const f of fixtures) {
  for (let i = 0; i < 40; i++) run(f.input, f.batch)
  if (memory) await retention(f)
  else timing(f)
}
