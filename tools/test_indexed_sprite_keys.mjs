import assert from 'node:assert/strict';
import test from 'node:test';
import {patchIndices} from '../web/js/lib/artrebuild.js';

// One indexed texture in the image container read by patchIndices. The last 32
// texture bytes are draw commands. Bytes after the texture belong to the container.
function fixture({width = 3, height = 1, bpp = 8, headerSize = 0x30} = {}) {
  const texture = 0x30;
  const pixels = Math.ceil(width * height * bpp / 8);
  const size = headerSize + pixels + 32;
  const bytes = new Uint8Array(texture + size + 16);
  const header = new DataView(bytes.buffer);
  header.setUint32(20, texture - 16, true);
  header.setUint32(texture, size, true);
  header.setUint32(texture + 4, pixels, true);
  header.setUint32(texture + 8, headerSize, true);
  header.setUint32(texture + 12, headerSize + pixels, true);
  header.setUint16(texture + 20, width, true);
  header.setUint16(texture + 22, height, true);
  header.setUint16(texture + 24, bpp, true);
  if (headerSize === 0x30) header.setBigUint64(texture + 32, 123n, true);
  bytes.fill(0xaa, texture + headerSize + pixels);
  return bytes;
}

const keyOf = bytes => new DataView(bytes.buffer, bytes.byteOffset).getBigUint64(0x50, true);

test('base and numbered body copies get the same new key for the same Samurai pixels', () => {
  const donor = fixture();
  const desired = Uint8Array.of(1, 2, 3);
  const edited = patchIndices(donor, desired, 3, 1);
  assert.notEqual(keyOf(edited), keyOf(donor));
  assert.equal(keyOf(donor), 123n);
  const variant = donor.slice();
  variant[variant.length - 1] ^= 1;
  assert.equal(keyOf(patchIndices(variant, desired, 3, 1)), keyOf(edited));
  assert.notEqual(keyOf(patchIndices(donor, Uint8Array.of(1, 2, 4), 3, 1)), keyOf(edited));
  assert.notEqual(keyOf(patchIndices(fixture({width: 1, height: 3}), desired, 1, 3)), keyOf(edited));
  assert.deepEqual(patchIndices(donor, new Uint8Array(3), 3, 1), donor);
  assert.deepEqual(patchIndices(edited, desired, 3, 1), edited);
  assert.deepEqual(edited.subarray(0x60, 0x63), desired);
  assert.deepEqual(edited.subarray(0x63), donor.subarray(0x63));
});

test('4-bit sprites keep the spare nibble and shorter legacy headers keep their pixel offset', () => {
  const indices = Uint8Array.of(5, 6, 7);
  for (const headerSize of [0x20, 0x30]) {
    const donor = fixture({bpp: 4, headerSize});
    const start = 0x30 + headerSize;
    donor[start + 1] = 0xb0;
    const edited = patchIndices(donor, indices, 3, 1);
    assert.deepEqual([...edited.subarray(start, start + 2)], [0x65, 0xb7]);
    assert.deepEqual(edited.subarray(start + 2), donor.subarray(start + 2));
    if (headerSize === 0x20) assert.deepEqual(edited.subarray(0, start), donor.subarray(0, start));
    else assert.notEqual(keyOf(edited), keyOf(donor));
  }
});
