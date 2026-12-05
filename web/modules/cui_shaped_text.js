/* SPDX-License-Identifier: MIT */
const FRAME_BYTES = 16 * 1024 * 1024;
const CACHE_BYTES = 4 * 1024 * 1024;
const CACHE_ENTRIES = 128;
const KEY_BYTES = 2048;
const EMPTY_TILE = {image: null, bytes: 0};

function tileKey(wasm, index, offset) {
    const length = wasm.gallery_shaped_text_key(index) >>> 0;
    if (!length) return null;
    const memory = wasm.memory.buffer;
    if (length > KEY_BYTES || offset + length > memory.byteLength)
        throw Error('CUI invalid shaped text key');
    return new Uint8Array(memory, offset, length);
}

function cachedTile(entry, key, clip) {
    return entry && key && entry.key.length === key.length &&
        entry.clip.every((edge, i) => edge === clip[i]) &&
        entry.key.every((byte, i) => byte === key[i]) ? entry : null;
}

function renderTile(wasm, index, width, height, scale, clip, remaining) {
    const result = wasm.gallery_prepare_shaped_text(index, width, height, scale, ...clip, remaining);
    if (result) throw Error(`CUI shaped text preparation failed (error ${result})`);
    const [x, y, w, h] = [0, 1, 2, 3].map(field => wasm.gallery_shaped_text_field(field) >>> 0);
    if (!w || !h) return EMPTY_TILE;
    const bytes = w * h * 4;
    const pointer = wasm.gallery_shaped_text_pixels() >>> 0;
    const memory = wasm.memory.buffer;
    if (x + w > width || y + h > height || bytes > remaining || !pointer || pointer + bytes > memory.byteLength)
        throw Error('CUI invalid shaped text tile');
    const image = new OffscreenCanvas(w, h);
    const data = new Uint8ClampedArray(memory, pointer, bytes);
    image.getContext('2d').putImageData(new ImageData(data, w, h), 0, 0);
    return {image, x, y, bytes};
}

function prepareFrame(wasm, commands, width, height, scale, keyOffset, previous) {
    const tiles = new Map();
    const entries = [];
    const clips = [];
    let clip = [0, 0, width / scale, height / scale];
    let remaining = FRAME_BYTES;
    let cacheRemaining = CACHE_BYTES;
    let uploaded = 0;
    let ordinal = 0;
    for (const [index, command] of commands.entries()) {
        if (command.type === 'clipPush') {
            const [x, y, w, h] = command.bounds;
            if (!command.bounds.every(Number.isFinite) || w < 0 || h < 0 || clips.length >= 64)
                throw Error('CUI invalid shaped text clip');
            clips.push(clip);
            clip = [Math.max(clip[0], x), Math.max(clip[1], y),
                    Math.min(clip[2], x + w), Math.min(clip[3], y + h)];
            continue;
        }
        if (command.type === 'clipPop') {
            if (!clips.length) throw Error('CUI shaped text clip underflow');
            clip = clips.pop();
            continue;
        }
        if (command.type !== 'shapedText') continue;
        const slot = ordinal++;
        if (clip[0] >= clip[2] || clip[1] >= clip[3]) continue;
        const key = keyOffset && slot < CACHE_ENTRIES ? tileKey(wasm, index, keyOffset) : null;
        let entry = cachedTile(previous?.[slot], key, clip);
        let tile;
        if (entry) {
            tile = entry.tile;
        } else {
            // Copy before the next WASM call can overwrite the scratch key or grow memory.
            const ownedKey = key?.slice();
            tile = renderTile(wasm, index, width, height, scale, clip, remaining);
            uploaded += tile.bytes;
            if (ownedKey) entry = {key: ownedKey, clip, tile};
        }
        if (tile.bytes > remaining) throw Error('CUI shaped text frame capacity');
        remaining -= tile.bytes;
        if (tile.image) tiles.set(index, tile);
        if (entry && tile.bytes <= cacheRemaining) {
            entries[slot] = entry;
            cacheRemaining -= tile.bytes;
        }
    }
    if (clips.length) throw Error('CUI unmatched shaped text clips');
    return {
        entries,
        uploaded,
        bytes: FRAME_BYTES - remaining,
        // The caller has temporarily removed Canvas clips. The tile already
        // uses CUI's physical pixel-center clip semantics.
        draw(index, target) {
            const tile = tiles.get(index);
            if (!tile) return;
            target.save();
            target.setTransform(1, 0, 0, 1, 0, 0);
            target.drawImage(tile.image, tile.x, tile.y);
            target.restore();
        },
    };
}

export function createShapedTextRenderer(wasm) {
    const keyOffset = wasm.gallery_shaped_text_key_data() >>> 0;
    let previous = null;
    return {
        clear() { previous = null; },
        prepare(commands, width, height, scale) {
            const reusable = previous && previous.width === width && previous.height === height &&
                previous.scale === scale ? previous.entries : null;
            const {entries, ...frame} = prepareFrame(wasm, commands, width, height, scale, keyOffset, reusable);
            previous = {width, height, scale, entries};
            return frame;
        },
    };
}
