// SPDX-License-Identifier: MIT
'use strict';
const littleEndian = require('node:os').endianness() === 'LE';
const ButtonPaintPhase = Object.freeze({INSTANCE: 0, HOVER: 1, ACTIVE: 2, SELECTED: 3, DISABLED: 4, FOCUS: 5});
const unavailable = 'Button paint requires cui_bridge_button_set_paint_v1';
const fields = ['backgroundRgba', 'borderRgba', 'foregroundRgba', 'radius', 'corners', 'opacity', 'shadows'];
const size = 248;

function paintWire(phase, paint, CornerRadii, BoxShadow) {
  if (!Number.isInteger(phase) || phase < ButtonPaintPhase.INSTANCE || phase > ButtonPaintPhase.FOCUS)
    throw new TypeError('phase must be ButtonPaintPhase');
  if (paint === null) return null;
  if (!paint || ![Object.prototype, null].includes(Object.getPrototypeOf(paint)))
    throw new TypeError('expected ButtonPaint or null');
  const bytes = Buffer.alloc(size);
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const uint = (offset, value) => view.setUint32(offset, value, littleEndian);
  const float = (offset, value) => view.setFloat32(offset, value, littleEndian);
  let mask = 0;
  for (const [key, value] of Object.entries(paint)) {
    const index = fields.indexOf(key);
    if (index === -1) throw new TypeError(`unknown ButtonPaint field ${key}`);
    if (value === undefined) continue;
    mask |= 1 << index;
    if (index < 3) {
      if (!Number.isInteger(value) || value < 0 || value > 0xffffffff)
        throw new TypeError(`${key} must be uint32 RGBA`);
      uint(16 + 4 * index, value);
    } else if (key === 'corners') {
      if (!(value instanceof CornerRadii)) throw new TypeError('corners must be CornerRadii');
      value.values.forEach((corner, i) => float(36 + 4 * i, corner));
    } else if (key === 'shadows') {
      if (!Array.isArray(value) || value.length > 8)
        throw new TypeError('shadows must contain at most eight BoxShadow values');
      const count = value.length;
      uint(28, count);
      for (let i = 0; i < count; ++i) {
        const layer = value[i];
        if (!(layer instanceof BoxShadow)) throw new TypeError('shadows must use BoxShadow values');
        const offset = 56 + i * 24;
        const [x, y, sigma, spread, kind, rgba] = layer.values;
        [x, y, sigma, spread].forEach((number, j) => float(offset + j * 4, number));
        uint(offset + 16, kind);
        uint(offset + 20, rgba);
      }
    } else {
      const max = key === 'radius' ? 16384 : 1;
      if (!Number.isFinite(value) || value < 0 || value > max)
        throw new TypeError(`${key} must be a finite number from 0 to ${max}`);
      float(key === 'radius' ? 32 : 52, value);
    }
  }
  if (!mask) return null;
  uint(0, size);
  uint(4, 1);
  uint(8, mask);
  return bytes;
}

module.exports = {ButtonPaintPhase, paintWire, unavailable};
