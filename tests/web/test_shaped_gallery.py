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
from urllib.parse import urlsplit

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
    page.locator(control).select_option(option)
    render_controls(page)


def render_controls(page):
    # The snapshots below sample the current control values. A queued focus
    # or resize frame can advance the counter before Playwright sets a value.
    page.evaluate('cuiGallery.render()')
    assert page.evaluate('cuiGallery.exports.gallery_error()') == 0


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


def check_variants(page):
    assert page.evaluate('''() => [0, 3].flatMap(family => [0, 1].map(italic =>
        cuiGallery.exports.gallery_font_weights(family, italic)))''') == [511, 511, 1, 1]
    assert page.locator('#text-weight option:enabled').count() == 9
    select(page, '#text-size', '36')
    select(page, '#text-paint', '2')

    def sample(weight, italic, family):
        heading, = [c for c in page.evaluate(PAINTS) if c['type'] == 2 and c['kind'] == 1]
        assert heading['family'] == family, heading
        assert page.evaluate('''i => [22, 23].map(field =>
            cuiGallery.exports.gallery_command(i, field))''', heading['i']) == [weight, italic]
        if weight != 4:
            check_glyph_pixels(page, heading, 1280, 1)
        pixels = page.evaluate('''async ([x, y, w, h]) => {
            const ctx = document.querySelector('#preview').getContext('2d');
            const data = ctx.getImageData(Math.floor(x), Math.floor(y), Math.ceil(w), Math.ceil(h)).data;
            let tinted = 0;
            for (let i = 0; i < data.length; i += 4)
                if (Math.max(data[i], data[i + 2]) - data[i + 1] > 24) ++tinted;
            return {tinted, sha: Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', data)))};
        }''', heading['rect'])
        assert pixels['tinted'] > 10, pixels
        return heading['rect'][2], pixels['sha']

    select(page, '#text-weight', '4')
    thin_width, thin = sample(4, 0, 0)
    select(page, '#text-weight', '8')
    heavy_width, upright = sample(8, 0, 0)
    assert heavy_width > thin_width and thin != upright, (thin_width, heavy_width)
    page.locator('#text-italic').check()
    render_controls(page)
    _, italic = sample(8, 1, 0)
    assert italic != upright
    code = page.locator('#snippet').inner_text()
    assert 'CUI_TEXT_WEIGHT_BLACK' in code and '.italic = true' in code, code
    select(page, '#text-family', '3')
    assert page.locator('#text-weight').is_hidden()
    assert page.locator('#text-weight').input_value() == '0'
    sample(0, 1, 3)
    page.locator('#text-italic').uncheck()
    render_controls(page)
    sample(0, 0, 3)
    select(page, '#text-family', '0')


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


def check_gallery(browser, base, width, dpr, with_variants):
    page = browser.new_page(viewport={'width': width, 'height': 900}, device_scale_factor=dpr,
                            permissions=['clipboard-read', 'clipboard-write'])
    try:
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        page.add_init_script(f'({OBSERVE_TILES})();')
        page.goto(base + '#Theme', wait_until='domcontentloaded')
        wait_for_frame(page, 'Theme')
        assert page.locator('#text-tracking').is_visible()
        assert page.locator('#text-weight').is_visible() == with_variants
        assert page.locator('#text-italic-control').is_visible() == with_variants
        assert page.locator('#text-family option').all_text_contents() == ['Regular face', 'Monospace face']
        if width == 1280:
            check_heading(page)
            if with_variants:
                check_variants(page)
        else:
            check_mixed_paragraph(page, width)
        assert page.evaluate('browserTextPaints') == 0
        page.evaluate('location.hash = "Button"')
        wait_for_frame(page, 'Button')
        page.evaluate('tiles.length = 0')
        previous = page.evaluate('cuiGallery.frame')
        page.locator('#button-gradient').check()
        wait_for_frame(page, 'Button', previous)
        # Resize/focus frames can arrive between reading the frame counter and
        # dispatching the checkbox event. Wait for the frame that consumed it.
        page.wait_for_function('cuiGallery.exports.gallery_draw_version() === 2')
        transferred = page.evaluate('''() => {
            const canvas = document.querySelector('#preview');
            return {count: tiles.length, tight: tiles.filter(([w,h]) => w < canvas.width && h < canvas.height).length};
        }''')
        assert transferred['tight'] > 0, transferred
        if width == 1280:
            check_table_hover_reuse(page)
            check_northstar_resize(page)
        check_text_view(page, width)
        assert page.evaluate('browserTextPaints') == 0
        assert not errors, errors
    finally:
        page.close()


def check_text_view(page, width):
    page.evaluate('location.hash = "TextView"')
    wait_for_frame(page, 'TextView')

    def set_control(selector, value=None):
        control = page.locator(selector)
        if value is None:
            control.check()
        else:
            control.select_option(value)
        render_controls(page)

    def sample():
        runs = [run for run in page.evaluate(PAINTS) if run['type'] == 2]
        arabic, = [run for run in runs if run['text'].strip() == 'سلام']
        numbers, = [run for run in runs if run['text'] == '12-34']
        code, = [run for run in runs if run['text'] == 'cui_text_view']
        context = [run for run in runs if run['paragraph'].startswith('مراجعة CUI')]
        assert arabic['family'] == 0 and arabic['size'] == 18, arabic
        assert code['family'] == 3, code
        assert page.evaluate('i => cuiGallery.exports.gallery_command(i, 22)', numbers['i']) == 3
        assert context and all(run['paragraph'].endswith('workspace settings.') for run in context)
        return arabic, code, {run['rect'][1] for run in context}

    set_control('#text-view-format', '3')
    set_control('#text-view-reading-type')
    natural, natural_code, natural_rows = sample()
    set_control('#text-tracking', '3')
    tracked, tracked_code, tracked_rows = sample()
    assert tracked['rect'][2] > natural['rect'][2]
    assert tracked_code['rect'][2] > natural_code['rect'][2]
    if width == 390:
        assert len(tracked_rows) > len(natural_rows), (natural_rows, tracked_rows)
    assert 'CUI_TEXT_DEFAULT_LETTER_SPACING' in page.locator('#snippet').inner_text()

    canvas = page.locator('#preview')
    canvas.scroll_into_view_if_needed()
    rect = canvas.bounding_box()
    x, y, advance, line_height = tracked['rect']
    page.mouse.dblclick(rect['x'] + x + advance * .55, rect['y'] + y + line_height * .5)
    selection = '() => [2, 3].map(i => cuiGallery.exports.gallery_text_view_stats(i)).sort((a,b) => a-b)'
    page.wait_for_function(f'() => {{ const [a, b] = ({selection})(); return b - a === 8; }}')
    selected = page.evaluate(selection)
    set_control('#text-tracking', '0')
    assert page.evaluate(selection) == selected
    page.keyboard.press('Control+c')
    page.wait_for_function('async () => await navigator.clipboard.readText() === "سلام"')


def check_northstar_resize(page):
    page.evaluate('location.hash = "examples/northstar"')
    wait_for_frame(page, 'Northstar workspace')
    warm_bytes = page.evaluate('''() => {
        const canvas = document.querySelector('#preview');
        const width = canvas.width;
        canvas.style.width = (canvas.clientWidth - 12) + 'px';
        tiles.length = 0;
        cuiGallery.render();
        if (canvas.width >= width) throw Error('The Northstar preview did not narrow');
        window.savedResize = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
        return tiles.reduce((bytes, [w, h]) => bytes + w * h * 4, 0);
    }''')
    page.evaluate('location.hash = "home"')
    page.wait_for_function('document.body.classList.contains("home-route")')
    page.evaluate('() => { tiles.length = 0; location.hash = "examples/northstar"; }')
    wait_for_frame(page, 'Northstar workspace')
    cold = page.evaluate('''() => {
        const canvas = document.querySelector('#preview');
        const pixels = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
        const equal = pixels.width === savedResize.width && pixels.height === savedResize.height &&
            pixels.data.every((byte, i) => byte === savedResize.data[i]);
        delete window.savedResize;
        return {equal, bytes: tiles.reduce((bytes, [w, h]) => bytes + w * h * 4, 0)};
    }''')
    assert cold['equal'] and warm_bytes < cold['bytes'], (warm_bytes, cold)


def check_invalid_italic(browser, base):
    page = browser.new_page()
    try:
        page.route('**/shaped-italic.ttf', lambda route: route.fulfill(body=b'invalid font'))
        page.goto(base + '#Theme', wait_until='domcontentloaded')
        page.wait_for_function('''() => document.querySelector('#preview-note').textContent
            .includes('Cannot initialize gallery shaping fonts')''')
        assert page.evaluate('window.cuiGallery === undefined')
    finally:
        page.close()


def check_optional_selection(browser, base, shaped_names):
    page = browser.new_page()
    requested = set()
    page.on('request', lambda request: requested.add(urlsplit(request.url).path.split('/')[-1]))
    try:
        page.goto(base + 'components/theme/', wait_until='domcontentloaded')
        wait_for_frame(page, 'Theme')
        assert 'gallery.wasm' in requested and requested.isdisjoint(shaped_names), requested
        assert page.locator('#text-tracking').is_hidden()
        switch = page.locator('#text-profile')
        assert switch.inner_text() == 'Try shaped text'
        requested.clear()
        switch.click()
        wait_for_frame(page, 'Theme')
        assert 'gallery.wasm' not in requested and shaped_names <= requested, requested
        assert page.locator('#text-tracking').is_visible()
        assert page.locator('link[rel=canonical]').get_attribute('href').endswith('/components/theme/')
        page.locator('#catalog a[href="#TextView"]').click()
        wait_for_frame(page, 'TextView')
        assert urlsplit(page.url).query == 'text=shaped'
        page.reload(wait_until='domcontentloaded')
        wait_for_frame(page, 'TextView')
        assert page.locator('#text-tracking').is_visible()
        assert switch.inner_text() == 'Use Canvas text'
        switch.click()
        wait_for_frame(page, 'TextView')
        assert not urlsplit(page.url).query and page.locator('#text-tracking').is_hidden()
    finally:
        page.close()


def check_canvas_fallback(browser, base):
    for path, body in [('gallery-shaped.wasm', b'invalid wasm'), ('shaped-regular.ttf', b'invalid font')]:
        page = browser.new_page()
        requested = set()
        page.on('request', lambda request: requested.add(urlsplit(request.url).path.split('/')[-1]))
        try:
            page.route('**/' + path, lambda route: route.fulfill(body=body))
            page.goto(base + 'components/theme/?text=shaped', wait_until='domcontentloaded')
            wait_for_frame(page, 'Theme')
            assert {path, 'gallery-shaped.wasm', 'gallery.wasm'} <= requested, requested
            assert page.locator('#text-tracking').is_hidden()
            assert 'Shaped text unavailable. Using Canvas text.' in page.locator('#preview-note').text_content()
            assert page.evaluate('!cuiGallery.exports.gallery_install_fonts')
        finally:
            page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, required=True)
    parser.add_argument('--chromium')
    parser.add_argument('--with-variants', action='store_true', help='Use the documented variable and italic test fonts')
    args = parser.parse_args()
    info = json.loads((args.directory / 'build-info.json').read_text(encoding='utf-8'))
    optional = info['build_options'].get('CUI_GALLERY_SHAPED_TEXT_OPTIONAL', False)
    assert optional or info['build_options']['CUI_GALLERY_SHAPED_TEXT']
    assets = info['gallery_assets_sha256']
    assert all(any(path.endswith(f'/assets/fonts/shaped-{name}.ttf') for path in assets)
               for name in ('regular', 'mono', 'arabic'))
    assert all(any(path.endswith(f'/assets/fonts/shaped-{name}.ttf') for path in assets) == args.with_variants
               for name in ('italic', 'mono-italic'))
    server = ThreadingHTTPServer(
        ('127.0.0.1', 0), partial(QuietServerHandler, directory=str(args.directory.resolve())))
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(
                headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            base = f'http://127.0.0.1:{server.server_port}/'
            if optional:
                shaped_names = {Path(path).name for path in assets if Path(path).name.startswith('shaped-')}
                check_optional_selection(browser, base, shaped_names | {'gallery-shaped.wasm'})
                check_canvas_fallback(browser, base)
                base += '?text=shaped'
            check_gallery(browser, base, 1280, 1, args.with_variants)
            check_gallery(browser, base, 390, 2, args.with_variants)
            if args.with_variants and not optional:
                check_invalid_italic(browser, base)
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
    print('PASS gallery tracking, Arabic gradient pixels, Draw V2 composition and hover and resize tile reuse')


if __name__ == '__main__':
    main()
