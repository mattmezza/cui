/* SPDX-License-Identifier: MIT */
const FRAME_BYTES = 16 * 1024 * 1024;

export function prepareShapedText(wasm, commands, width, height, scale) {
    const tiles = new Map();
    const clips = [];
    let clip = [0, 0, width / scale, height / scale];
    let remaining = FRAME_BYTES;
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
        if (command.type !== 'shapedText' || clip[0] >= clip[2] || clip[1] >= clip[3]) continue;
        const result = wasm.gallery_prepare_shaped_text(index, width, height, scale, ...clip, remaining);
        if (result) throw Error(`CUI shaped text preparation failed (error ${result})`);
        const [x, y, w, h] = [0, 1, 2, 3].map(field => wasm.gallery_shaped_text_field(field) >>> 0);
        if (!w || !h) continue;
        const bytes = w * h * 4;
        const pointer = wasm.gallery_shaped_text_pixels() >>> 0;
        const memory = wasm.memory.buffer;
        if (x + w > width || y + h > height || bytes > remaining || !pointer || pointer + bytes > memory.byteLength)
            throw Error('CUI invalid shaped text tile');
        remaining -= bytes;
        const image = new OffscreenCanvas(w, h);
        const data = new Uint8ClampedArray(memory, pointer, bytes);
        image.getContext('2d').putImageData(new ImageData(data, w, h), 0, 0);
        tiles.set(index, {image, x, y});
    }
    if (clips.length) throw Error('CUI unmatched shaped text clips');
    return {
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
