// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// All calls below run inside one browser page. Playwright only transports results.
'use strict'

const peer = globalThis.webtorrentBencode
const implementations = ['js', 'wasm', 'wasm_copy']
const now = performance.now.bind(performance)
const requireCheck = (ok, why) => { if (!ok) throw new Error(why) }

function equal (a, b) {
  return a.length === b.length && a.every((v, i) => v === b[i])
}

function decode (input) {
  const value = peer.decode(input)
  requireCheck(peer.decode.position === input.length, 'Incomplete JavaScript decode')
  return value
}

function recordToken (record) {
  return (record.id ^ record.payload.length) >>> 0
}

function observe (value) {
  const n = value.length
  return n ^ value[0] ^ (value[n - 1] << 8)
}

function jobs (mod, input, label, operation, expectedField, ptr) {
  const n = input.length
  const batch = label === 'records'
  const ping = label === 'ping'
  const heap = mod.HEAPU8
  heap.set(input, ptr)
  const reference = decode(input)
  const field = value => ping ? value.a.id : value.info.name
  const token = value => batch
    ? (value.length ^ recordToken(value[value.length - 1])) >>> 0
    : recordToken(value)
  const output = (size, copy) => {
    requireCheck(size > 0, 'Wasm returned no bytes')
    const start = mod._output_data()
    return copy ? heap.slice(start, start + size) : heap.subarray(start, start + size)
  }

  // Check every byte outside the timer. Both sides must own decoded records.
  if (operation === 'extract') {
    requireCheck(equal(field(reference), expectedField), 'Unexpected JavaScript field')
    requireCheck(equal(output(mod._read_field(ptr, n, ping), false), expectedField), 'Unexpected Wasm field')
  } else {
    requireCheck(equal(peer.encode(reference), input), 'JavaScript round trip')
    requireCheck(mod._read_record(ptr, n, batch) >>> 0 === token(reference), 'Wasm decode')
    heap.fill(0, ptr, ptr + n)
    requireCheck(equal(output(mod._write_record(batch), false), input), 'Wasm ownership')
    heap.set(input, ptr)
    const scratch = input.slice()
    const independent = decode(scratch)
    scratch.fill(0)
    peer.decode.data.fill(0)
    requireCheck(equal(peer.encode(independent), input), 'JavaScript ownership')
  }

  // Preserve the last owned result on both sides. Decode leaves objects local
  // to their runtime. Encode starts with the prepared record in each runtime.
  let live
  const js = {
    decode: () => token((live = decode(input))),
    encode: () => observe((live = peer.encode(reference))),
    roundtrip: () => observe((live = peer.encode(decode(input)))),
    extract: () => observe((live = field(decode(input))))
  }[operation]
  const wasm = copy => {
    const position = () => {
      if (copy) heap.set(input, ptr)
      return ptr
    }
    const bytes = size => observe((live = output(size, copy)))
    return {
      decode: () => mod._read_record(position(), n, batch) >>> 0,
      encode: () => bytes(mod._write_record(batch)),
      roundtrip: () => bytes(mod._transcode(position(), n, batch)),
      extract: () => bytes(mod._read_field(position(), n, ping))
    }[operation]
  }
  const expected = operation === 'decode' ? token(reference)
    : observe(operation === 'extract' ? expectedField : input)
  const work = { js, wasm: wasm(false), wasm_copy: wasm(true) }

  function check (impl) {
    requireCheck(work[impl]() === expected, 'Output token mismatch')
    const bytes = operation !== 'decode' ? live
      : impl === 'js' ? peer.encode(live) : output(mod._write_record(batch), false)
    requireCheck(equal(bytes, operation === 'extract' ? expectedField : input), 'Output byte mismatch')
    requireCheck(equal(heap.subarray(ptr, ptr + n), input), 'Modified input')
  }
  return { work, check, expected }
}

function batchTime (fn, loops, expected) {
  let sum = 0
  const start = now()
  for (let i = 0; i < loops; ++i) sum += fn()
  const elapsed = now() - start
  requireCheck(sum === loops * expected, 'Timed output mismatch')
  return elapsed
}

function calibrate (fn, expected) {
  let count = 1
  // Scale each implementation independently to avoid rounding fast jobs
  // to the timer resolution or running a slow peer for minutes per block.
  for (;;) {
    const samples = Array.from({ length: 3 }, () => batchTime(fn, count, expected))
    const ms = samples.sort((a, b) => a - b)[1]
    if (ms >= 4 || count >= 1048576) {
      return Math.max(1, Math.min(1048576, Math.ceil(count * 10 / ms)))
    }
    count *= 2
  }
}

function shuffle (seed) {
  let state = seed >>> 0
  return () => {
    const order = implementations.slice()
    for (let i = order.length - 1; i > 0; --i) {
      state = (Math.imul(state, 1664525) + 1013904223) >>> 0
      const j = Math.floor((i + 1) * state / 4294967296)
      const tmp = order[i]
      order[i] = order[j]
      order[j] = tmp
    }
    return order
  }
}

globalThis.startStudy = async () => {
  const mod = await globalThis.createBencode()
  const cache = new Map()
  globalThis.measure = async ({ label, operation, seed, expected, checkOnly }) => {
    if (!cache.has(label)) {
      const response = await fetch('/' + label + '.bin')
      requireCheck(response.ok, 'Missing fixture')
      cache.set(label, new Uint8Array(await response.arrayBuffer()))
    }
    const input = cache.get(label)
    const ptr = mod._malloc(input.length)
    requireCheck(ptr > 0, 'Wasm allocation')
    try {
      const job = jobs(mod, input, label, operation, new Uint8Array(expected), ptr)
      const order = shuffle(seed)
      const loops = {}
      const result = []
      for (const impl of order()) {
        job.check(impl)
        if (!checkOnly) loops[impl] = calibrate(job.work[impl], job.expected)
      }
      if (checkOnly) return []
      for (let block = -5; block < 15; ++block) {
        for (const [rank, impl] of order().entries()) {
          const elapsed = batchTime(job.work[impl], loops[impl], job.expected)
          if (block >= 0) {
            requireCheck(elapsed > 0, 'Increase the batch duration')
            result.push([block, rank, impl, loops[impl], elapsed])
          }
        }
      }
      for (const impl of implementations) job.check(impl)
      return result
    } finally {
      mod._free(ptr)
    }
  }
  return { isolated: crossOriginIsolated, heapBytes: mod.HEAPU8.length }
}
