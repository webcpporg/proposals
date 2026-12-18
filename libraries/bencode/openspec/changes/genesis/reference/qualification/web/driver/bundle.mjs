// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

import { build } from 'esbuild'
import { readFile } from 'node:fs/promises'
import { fileURLToPath } from 'node:url'
import { resolve } from 'node:path'

// Keep the published codec's functions, including decode.position, intact.
const root = fileURLToPath(new URL('.', import.meta.url))
const license = await readFile(new URL('node_modules/bencode/LICENSE.md', import.meta.url), 'utf8')
const result = await build({
  absWorkingDir: root,
  stdin: {
    contents: "import bencode from 'bencode'; globalThis.webtorrentBencode = bencode",
    resolveDir: root,
    sourcefile: 'webtorrent-peer.mjs'
  },
  outfile: resolve(process.argv[2] ?? 'bencode.js'),
  banner: { js: '/*! bencode 4.0.1 and uint8-util 2.3.2 (ThaUnknown), MIT\n' + license + '\n*/' },
  platform: 'browser',
  format: 'iife',
  target: 'es2022',
  metafile: true,
  bundle: true,
  minify: true
})
const inputs = Object.keys(result.metafile.inputs)
if (!inputs.includes('node_modules/uint8-util/dist/src/browser.js') ||
    inputs.includes('node_modules/uint8-util/dist/src/node.js')) {
  throw new Error('Expected the browser implementation of uint8-util')
}
