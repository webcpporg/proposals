import bencode from 'bencode'
import { readFileSync } from 'node:fs'

for (const input of readFileSync(0, 'ascii').trim().split('\n')) {
  try {
    const got = bencode.decode(Buffer.from(input))
    const encoded = Buffer.from(bencode.encode(got)).toString('ascii')
    console.log(input, 'value', got, 'position', bencode.decode.position,
      'bytes', bencode.decode.bytes, 'encoded', encoded)
  } catch (error) {
    console.log(input, String(error))
  }
}

// One binary dictionary key, 0xff.
const wire = Buffer.from('64313aff69316565', 'hex')
const value = bencode.decode(wire)
console.log('binary', wire.toString('hex'), value,
  Buffer.from(bencode.encode(value)).toString('hex'))

// Two byte-array keys, 0x02 and 0x0a.
const entries = new Map([[new Uint8Array([2]), 1], [new Uint8Array([10]), 2]])
console.log('map order', Buffer.from(bencode.encode(entries)).toString('hex'))
