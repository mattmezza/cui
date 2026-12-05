# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Verify the opt-in shaped typography profile on actual gallery routes."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread

from playwright.sync_api import sync_playwright
from test_gradient_gallery import PAINTS, check_glyph_pixels


class QuietServerHandler(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass


OBSERVE_TILES = """() => {
    window.tiles = [];
    window.browserTextPaints = 0;
    for (const proto of [CanvasRenderingContext2D.prototype, OffscreenCanvasRenderingContext2D.prototype]) {
        const fill = proto.fillText;
        proto.fillText = function(...args) {
            browserTextPaints++;
            return fill.apply(this, args);
        };
        const put = proto.putImageData;
        proto.putImageData = function(image, ...args) {
            tiles.push([image.width, image.height]);
            return put.call(this, image, ...args);
        };
    }
}"""


def wait_for_frame(page, target, previous=0):
    page.wait_for_function('''({target,previous}) =>
        (window.cuiGallery?.renderedComponent === target && cuiGallery.frame > previous) ||
        document.querySelector('#preview-note').textContent.startsWith('Browser preview unavailable')
    ''', arg={'target': target, 'previous': previous})
    note = page.locator('#preview-note').text_content()
    assert not note.startswith('Browser preview unavailable'), note
    assert page.evaluate('cuiGallery.exports.gallery_error()') == 0, note


def select(page, control, option):
    previous = page.evaluate('cuiGallery.frame')
    page.locator(control).select_option(option)
    wait_for_frame(page, 'Theme', previous)


def check_heading(page):
    select(page, '#text-size', '24')
    select(page, '#text-paint', '2')
    widths = []
    for spacing in ['0', '6', '-0.5', '0']:
        select(page, '#text-tracking', spacing)
        heading, = [c for c in page.evaluate(PAINTS) if c['type'] == 2 and c['kind'] == 1]
        assert heading['text'] == 'WiiW: Build with CUI', heading
        widths.append(heading['rect'][2])
        code = page.locator('#snippet').inner_text()
        assert ('.letter_spacing' in code) == (spacing != '0'), code
        if spacing != '0':
            assert f'.letter_spacing = {spacing}' in code, code
    assert widths[1] > widths[0] + 30 and widths[0] > widths[2], widths
    assert widths[0] == widths[3], widths
    check_glyph_pixels(page, heading, 1280, 1)
    select(page, '#text-paint', '0')
    select(page, '#text-tracking', '3')
    assert 'CUI_TEXT_DEFAULT_LETTER_SPACING' in page.locator('#snippet').inner_text()


def check_mixed_paragraph(page, width):
    select(page, '#text-size', '30')
    select(page, '#text-tracking', '3')
    select(page, '#text-paint', '4')
    mixed = [c for c in page.evaluate(PAINTS) if c['kind'] == 1 and c['paragraph'].startswith('مراجعة')]
    assert len(mixed) > 2 and all(c['type'] == 2 for c in mixed), mixed
    assert any(c['text'].startswith('مراجعة') for c in mixed), mixed
    check_glyph_pixels(page, mixed[0], width, 2)


def check_table_hover_reuse(page):
    page.evaluate('tiles.length = 0; location.hash = "DataTable"')
    wait_for_frame(page, 'DataTable')
    assert page.evaluate('tiles.length') > 0
    rows = [c for c in page.evaluate(PAINTS) if c['text'] in ('File 0001', 'File 0002')]
    assert len(rows) == 2, rows
    uploads = page.evaluate('''rows => rows.map(({rect: [x,y,w,h]}) => {
        tiles.length = 0;
        cuiGallery.exports.gallery_event(0, x + w / 2, y + h / 2, 0, 0, 0, 0, 0);
        cuiGallery.render();
        return tiles.length;
    })''', rows)
    assert uploads == [0, 0], uploads


def check_gallery(browser, base, width, dpr):
    page = browser.new_page(viewport={'width': width, 'height': 900}, device_scale_factor=dpr)
    try:
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        page.add_init_script(f'({OBSERVE_TILES})();')
        page.goto(base + '#Theme', wait_until='domcontentloaded')
        wait_for_frame(page, 'Theme')
        assert page.locator('#text-tracking').is_visible()
        assert page.locator('#text-weight').is_hidden()
        assert page.locator('#text-family option').all_text_contents() == ['Regular face', 'Monospace face']
        if width == 1280:
            check_heading(page)
        else:
            check_mixed_paragraph(page, width)
        assert page.evaluate('browserTextPaints') == 0
        page.evaluate('location.hash = "Button"')
        wait_for_frame(page, 'Button')
        page.evaluate('tiles.length = 0')
        previous = page.evaluate('cuiGallery.frame')
        page.locator('#button-gradient').check()
        wait_for_frame(page, 'Button', previous)
        assert page.evaluate('cuiGallery.exports.gallery_draw_version()') == 2
        transferred = page.evaluate('''() => {
            const canvas = document.querySelector('#preview');
            return {count: tiles.length, tight: tiles.filter(([w,h]) => w < canvas.width && h < canvas.height).length};
        }''')
        assert transferred['tight'] > 0, transferred
        if width == 1280:
            check_table_hover_reuse(page)
        assert page.evaluate('browserTextPaints') == 0
        assert not errors, errors
    finally:
        page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, required=True)
    parser.add_argument('--chromium')
    args = parser.parse_args()
    info = json.loads((args.directory / 'build-info.json').read_text(encoding='utf-8'))
    assert info['build_options']['CUI_GALLERY_SHAPED_TEXT']
    assets = info['gallery_assets_sha256']
    assert all(any(path.endswith(f'/assets/fonts/shaped-{name}.ttf') for path in assets)
               for name in ('regular', 'mono', 'arabic'))
    server = ThreadingHTTPServer(
        ('127.0.0.1', 0), partial(QuietServerHandler, directory=str(args.directory.resolve())))
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(
                headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            base = f'http://127.0.0.1:{server.server_port}/'
            check_gallery(browser, base, 1280, 1)
            check_gallery(browser, base, 390, 2)
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
    print('PASS gallery tracking and copied C, Arabic gradient pixels, Draw V2 composition and hover tile reuse')


if __name__ == '__main__':
    main()
