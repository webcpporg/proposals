// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Run with Node.js and the path to bencode 4.0.1's index.js.
import {pathToFileURL} from 'node:url'
const {default: peer} = await import(pathToFileURL(process.argv[2]))
const names = ['z', 'a', 'x\0y', '', 'item', 'item 2', 'é']
for (let id = 0; id < 1024; ++id) {
  const files = {}
  for (let j = 0; j < id % 8; ++j) {
    files[names[j]] = Array.from({length: (id + j) % 5}, (_, k) => ({
      'byte count': (id - 512) * (k + 1),
      data: Uint8Array.from({length: (id * 5 + j + k) % 64}, (_, n) => (id + j + 31*n) & 255)
    }))
  }
  const doc = peer.encode({id, files})
  const size = Buffer.alloc(4)
  size.writeUInt32LE(doc.length)
  process.stdout.write(size)
  process.stdout.write(doc)
}
