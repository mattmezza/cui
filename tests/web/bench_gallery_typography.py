# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Compare actual gallery frame submission in headless Chromium."""
import argparse
from contextlib import contextmanager
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
import math
from pathlib import Path
from statistics import median
from threading import Thread

from playwright.sync_api import sync_playwright
from test_shaped_gallery import wait_for_frame


class QuietHandler(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass


@contextmanager
def serve(directory):
    handler = partial(QuietHandler, directory=str(directory.resolve()))
    with ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            yield f'http://127.0.0.1:{server.server_port}/'
        finally:
            server.shutdown()
            thread.join()


SAMPLE_FRAMES = """async ({samples, warmup, hover, resize}) => {
    const gallery = window.cuiGallery;
    const wasm = gallery.exports;
    const canvas = document.querySelector('#preview');
    const startWidth = canvas.clientWidth;
    const frame = () => new Promise(requestAnimationFrame);
    const points = [];
    if (hover) {
        const decoder = new TextDecoder();
        for (let i = 0; i < wasm.gallery_count(); i++) {
            if (wasm.gallery_command(i, 0) !== 2) continue;
            const text = decoder.decode(new Uint8Array(wasm.memory.buffer,
                wasm.gallery_command_text(i), wasm.gallery_command_length(i)));
            if (text !== 'File 0001' && text !== 'File 0002') continue;
            const [x, y, w, h] = [1,2,3,4].map(f => wasm.gallery_command(i, f));
            points.push([x + w / 2, y + h / 2]);
        }
        if (points.length !== 2) throw Error('Expected both DataTable hover targets');
    }
    function submit(sample) {
        if (hover) wasm.gallery_event(0, ...points[sample % 2], 0, 0, 0, 0, 0);
        if (resize) canvas.style.width = `${startWidth - 12 * (sample % 4)}px`;
        const previous = gallery.frame;
        const start = performance.now();
        gallery.render();
        const elapsed = performance.now() - start;
        if (gallery.frame !== previous + 1 || wasm.gallery_error())
            throw Error('CUI did not submit a complete gallery frame');
        return elapsed;
    }
    const timings = [];
    for (let i = 0; i < warmup + samples; i++) {
        await frame();
        const elapsed = submit(i);
        if (i >= warmup) timings.push(elapsed);
    }

    // Count explicit Canvas uploads on a separate frame. This leaves the
    // timing samples free of hooks and excludes internal browser transfers.
    const contexts = [CanvasRenderingContext2D.prototype, OffscreenCanvasRenderingContext2D.prototype];
    const put = contexts.map(ctx => ctx.putImageData);
    let uploaded = 0;
    try {
        for (const [i, ctx] of contexts.entries()) {
            ctx.putImageData = function(image, ...args) {
                uploaded += image.data.byteLength;
                return put[i].call(this, image, ...args);
            };
        }
        submit(warmup + samples);
    } finally {
        for (const [i, ctx] of contexts.entries()) ctx.putImageData = put[i];
    }
    const text = Array.from({length: wasm.gallery_count()}, (_, i) => wasm.gallery_command(i, 0))
        .filter(kind => kind === 2).length;
    if (!text) throw Error('Gallery frame has no text');
    return {timings, uploaded, text, wasmBytes: wasm.memory.buffer.byteLength};
}"""


def run_workload(browser, base, workload, samples, warmup, *, tracking=False, resize=False):
    name, route, width, dpr, hover = workload
    page = browser.new_page(viewport={'width': width, 'height': 900},
                            device_scale_factor=dpr, color_scheme='light', reduced_motion='reduce')
    try:
        page.goto(base + '#' + route, wait_until='domcontentloaded')
        wait_for_frame(page, name)
        if name == 'Theme':
            previous = page.evaluate('cuiGallery.frame')
            page.locator('#text-size').select_option('30')
            page.locator('#text-paint').select_option('4')
            if tracking:
                page.locator('#text-tracking').select_option('3')
            wait_for_frame(page, name, previous)
        return page.evaluate(SAMPLE_FRAMES, {
            'samples': samples, 'warmup': warmup, 'hover': hover, 'resize': resize})
    finally:
        page.close()


def stats(timings):
    ordered = sorted(timings)
    return f'{median(ordered):.2f} / {ordered[math.ceil(.95 * len(ordered)) - 1]:.2f}'


def show(label, variant, result):
    print(f'| {label} | {variant} | {stats(result["timings"])} | {result["text"]} | '
          f'{result["uploaded"]:,} | {result["wasmBytes"]:,} |', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--canvas-directory', type=Path, required=True)
    parser.add_argument('--shaped-directory', type=Path, required=True)
    parser.add_argument('--chromium')
    parser.add_argument('--samples', type=int, default=60)
    parser.add_argument('--warmup', type=int, default=30)
    args = parser.parse_args()
    if args.samples < 20 or args.warmup < 1:
        parser.error('Require at least twenty samples and one warmup frame')
    canvas, shaped = [json.loads((path / 'build-info.json').read_text(encoding='utf-8'))
                      for path in (args.canvas_directory, args.shaped_directory)]
    if (canvas['source_revision'] != shaped['source_revision'] or
        canvas['build_options'].get('CUI_GALLERY_SHAPED_TEXT') or
        not shaped['build_options'].get('CUI_GALLERY_SHAPED_TEXT') or
        canvas['build_options']['CUI_GALLERY_REGEX'] != shaped['build_options']['CUI_GALLERY_REGEX']):
        parser.error('Use Canvas and shaped builds from the same revision and with the same regex option')
    workloads = [
        ('Theme', 'Theme', 1280, 1, False),
        ('Theme', 'Theme', 390, 2, False),
        ('DataTable', 'DataTable', 1280, 2, True),
        ('Northstar workspace', 'examples/northstar', 1280, 2, False),
    ]
    with serve(args.canvas_directory) as canvas_url, serve(args.shaped_directory) as shaped_url:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(
                headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            print(f'Chromium {browser.version}, {args.samples} measured frames, '
                  f'{args.warmup} warmup, revision {canvas["source_revision"]}')
            print(f'WASM SHA-256: Canvas {canvas["gallery_wasm_sha256"]}, '
                  f'Shaped {shaped["gallery_wasm_sha256"]}')
            print('| Workload | Profile | ms p50 / p95 | Text commands | Canvas upload B | WASM linear B |')
            print('| --- | --- | ---: | ---: | ---: | ---: |')
            for workload in workloads:
                name, _, width, dpr, _ = workload
                label = f'{name}, {width}px, DPR {dpr}'
                for variant, base in [('Canvas', canvas_url), ('Shaped', shaped_url)]:
                    show(label, variant,
                         run_workload(browser, base, workload, args.samples, args.warmup))
                if name == 'Theme' and width == 390:
                    show(label, 'Shaped + 3px tracking',
                         run_workload(browser, shaped_url, workload, args.samples, args.warmup, tracking=True))
                if name == 'Northstar workspace':
                    for variant, base in [('Canvas', canvas_url), ('Shaped', shaped_url)]:
                        show(label + ', changing preview width', variant,
                             run_workload(browser, base, workload, args.samples, args.warmup, resize=True))
            browser.close()


if __name__ == '__main__':
    main()
