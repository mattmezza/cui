# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Real WASM typography paint controls, serialized stops and Canvas glyph pixels."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright

PAINTS = '''()=>{const e=cuiGallery.exports,d=new TextDecoder();
const read=(ptr,len)=>d.decode(new Uint8Array(e.memory.buffer,ptr,len));return Array.from(
 {length:e.gallery_count()},(_,i)=>({i,type:e.gallery_command(i,0),
 rect:[1,2,3,4].map(f=>e.gallery_command(i,f)),kind:e.gallery_command(i,25),
 family:e.gallery_command_family(i), size:e.gallery_command(i,11),
 color:[5,6,7].map(f=>e.gallery_command(i,f)),
 axis:[26,27,28,29].map(f=>e.gallery_command(i,f)),
 stops:Array.from({length:e.gallery_command(i,30)},(_,s)=>Array.from({length:5},(_,v)=>e.gallery_command(i,31+s*5+v))),
 paragraph:read(e.gallery_command_paragraph(i),e.gallery_command_paragraph_length(i)),
 text:read(e.gallery_command_text(i),e.gallery_command_length(i))}));}'''

OBSERVE_GLYPHS = '''() => {
    window.paintedLines = [];
    for (const proto of [CanvasRenderingContext2D.prototype, OffscreenCanvasRenderingContext2D.prototype]) {
        const fillText = proto.fillText;
        proto.fillText = function(text, x, y, ...rest) {
            if (text.includes('??') || text.includes('workspace') || text.includes('settings') ||
                text.startsWith('WiiW:'))
                window.paintedLines.push({text, x, y, direction: this.direction, align: this.textAlign,
                    font: this.font, baseline: this.textBaseline, stretch: this.fontStretch});
            return fillText.call(this, text, x, y, ...rest);
        };
    }
}'''


def check_bundled_fonts(page):
    page.evaluate('window.paintedLines.length = 0')
    page.locator('#text-size').select_option('36')
    page.locator('#text-weight').select_option('7')
    page.locator('#text-italic').check()
    page.locator('#text-paint').select_option('2')
    widths = []
    for family, name in [(4, 'Geist'), (5, 'Geist Mono')]:
        page.wait_for_function('id => !document.querySelector(`#text-family option[value="${id}"]`).disabled', arg=family)
        page.locator('#text-family').select_option(str(family))
        page.wait_for_function('id => (' + PAINTS + ')().some(c=>c.kind===1&&c.family===id&&c.size===36)', arg=family)
        command = next(c for c in page.evaluate(PAINTS) if c['kind'] == 1)
        assert command['text'] == 'WiiW: Build with CUI', command
        painted = page.evaluate('''({text, family}) => {
            const spec = `italic 800 36px "${family}"`;
            const ctx = new OffscreenCanvas(1, 1).getContext('2d');
            ctx.font = spec;
            return {
                loaded: document.fonts.check(spec, text),
                font: paintedLines.findLast(line => line.text === text)?.font,
                width: ctx.measureText(text).width,
            };
        }''', {'text': command['text'], 'family': name})
        assert painted['loaded'] and 'italic 800 36px' in painted['font'] and name in painted['font'], painted
        assert abs(painted['width'] - command['rect'][2]) < .1, (painted, command)
        widths.append(command['rect'][2])
        code = page.locator('#snippet').inner_text()
        assert f'.family = {family}' in code and '.font_size = 36' in code, code
        assert 'CUI_TEXT_WEIGHT_EXTRA_BOLD' in code and '.italic = true' in code, code
    assert widths[1] - widths[0] > 20, widths
    check_glyph_pixels(page, command, 1280, 1)
    page.locator('#text-paint').select_option('0')
    page.wait_for_function('document.querySelector("#snippet").textContent.includes("cui_set_text_defaults_v2")')
    code = page.locator('#snippet').inner_text()
    assert '.family = 5' in code and '.font_size = 36, .line_height = 45' in code, code


def check_condensed_fonts(page, viewport, dpr):
    text = 'WiiW: Build with CUI'
    family = page.locator('#text-family')
    size = page.locator('#text-size')
    paint = page.locator('#text-paint')
    page.wait_for_function('!document.querySelector(\'#text-family option[value="7"]\').disabled')
    text_size = 36 if viewport == 1280 else 30
    size.select_option(str(text_size))
    page.locator('#text-weight').select_option('2')
    page.locator('#text-italic').uncheck()
    snippet = page.locator('#snippet')

    def choice(id, axis, kind=1, mode='2'):
        page.evaluate('window.paintedLines.length = 0')
        family.select_option(str(id))
        paint.select_option(mode)
        snippet.filter(has_text=f'wdth={axis}').wait_for(state='attached')
        # Wait for both properties in the draw list. The heading's horizontal
        # gradient and the paragraph's vertical gradient share a paint kind.
        ready = page.wait_for_function('''args => {
            const rows = (''' + PAINTS + ''')().filter(row => row.type === 2 &&
                row.family === args.id && row.kind === args.kind && row.size === args.size);
            return rows.length && rows.every(row =>
                args.mode === '5' ? row.axis[0] === row.axis[2] && row.axis[1] < row.axis[3] :
                args.mode === '2' ? row.axis[0] < row.axis[2] && row.axis[1] === row.axis[3] :
                true) && rows;
        }''', arg={'id': id, 'kind': kind, 'mode': mode, 'size': text_size})
        return ready.json_value()

    if viewport == 1280:
        widths = []
        for id, width, stretch in [(6, 100, 'normal'), (7, 75, 'condensed'), (6, 100, 'normal')]:
            command, = choice(id, width)
            assert command['text'] == text, command
            assert 'CUI_TEXT_WEIGHT_SEMIBOLD' in snippet.inner_text()
            raster = page.evaluate('''({text, stretch}) => {
                const observed = paintedLines.findLast(line => line.text === text);
                const reference = new OffscreenCanvas(1, 1).getContext('2d');
                reference.font = '600 36px "Noto Sans Width Demo"';
                reference.fontStretch = stretch;
                return {observed, width: reference.measureText(text).width};
            }''', {'text': text, 'stretch': stretch})
            assert raster['observed']['stretch'] == stretch, raster
            assert 'Noto Sans Width Demo' in raster['observed']['font'], raster
            assert abs(raster['width'] - command['rect'][2]) < .1, (raster, command)
            check_glyph_pixels(page, command, viewport, dpr)
            widths.append(command['rect'][2])
        assert widths[0] - widths[1] > 25 and widths[0] == widths[2], widths
        command, = choice(7, 75, kind=0, mode='0')
        assert command['text'] == text
        assert page.evaluate("paintedLines.findLast(line=>line.text.startsWith('WiiW:')).stretch") == 'condensed'
        page.locator('#copy-snippet').click()
        page.wait_for_function('window.copiedCode?.includes("wdth=75") && window.copiedCode.includes(".family = 7")')
        choice(6, 100, kind=0, mode='0')
        assert page.evaluate("paintedLines.findLast(line=>line.text.startsWith('WiiW:')).stretch") == 'normal'
    else:
        regular = choice(6, 100, mode='5')
        condensed = choice(7, 75, mode='5')
        assert len(regular) > 1 and len(condensed) == 1, (regular, condensed)
        assert all(row['paragraph'] == text for row in regular), regular
        assert ''.join(row['text'] for row in regular) == condensed[0]['text'] == text, (
            regular, condensed
        )
        check_glyph_pixels(page, condensed[0], viewport, dpr)

    family.select_option('0')
    size.select_option('24')
    page.locator('#text-weight').select_option('0')
    paint.select_option('0')


def check_mixed_direction(page, width, dpr):
    page.evaluate(OBSERVE_GLYPHS)
    page.locator('#text-size').select_option('24')
    for mode, kind in [('3', 0), ('4', 1)]:
        page.evaluate('window.paintedLines.length = 0')
        page.locator('#text-paint').select_option(mode)
        page.wait_for_function('kind => (' + PAINTS + ')().some(c=>c.kind===kind && c.text==="(456) ??")', arg=kind)
        commands = page.evaluate(PAINTS)
        rtl = next(c for c in commands if c['text'] == '(123) ??')
        ltr = next(c for c in commands if c['text'] == '(456) ??')
        assert rtl['paragraph'].startswith('مراجعة') and '\u2028' in rtl['paragraph'], rtl
        assert ltr['paragraph'].startswith('\u2067مراجعة\u2069 Release\u2028'), ltr
        assert rtl['rect'][0] == ltr['rect'][0]
        if width == 390:
            # The leading RTL paragraph wraps to a line beginning in English.
            wrapped = next(c for c in commands if c['paragraph'] == rtl['paragraph']
                           and c['text'].endswith('settings'))
            assert wrapped['text'].isascii(), wrapped
            assert page.evaluate('text => paintedLines.findLast(line=>line.text===text).direction',
                                 wrapped['text']) == 'rtl'
        for command, direction in [(rtl, 'rtl'), (ltr, 'ltr')]:
            result = page.evaluate('''({command, direction}) => {
                const canvas = document.querySelector('#preview');
                const ctx = canvas.getContext('2d');
                const {x, y, font, baseline, direction: painted, align} =
                    paintedLines.findLast(line => line.text === command.text);
                const scale = ctx.getTransform().a;
                const [cx, cy, cw, ch] = command.rect;
                const left = Math.floor((cx - 2) * scale), top = Math.floor(cy * scale);
                const w = Math.ceil((cw + 4) * scale), h = Math.ceil(ch * scale);
                const actual = ctx.getImageData(left, top, w, h).data;
                function reference(dir) {
                    const ref = new OffscreenCanvas(w, h).getContext('2d');
                    ref.setTransform(scale, 0, 0, scale, -left, -top);
                    ref.font = font; ref.textAlign = 'left'; ref.textBaseline = baseline; ref.direction = dir;
                    ref.fillText(command.text, cx, y);
                    return ref.getImageData(0, 0, w, h).data;
                }
                const expected = reference(direction), opposite = reference(direction === 'rtl' ? 'ltr' : 'rtl');
                let expectedMatches = 0, oppositeMatches = 0;
                for (let i = 0; i < actual.length; i += 4) {
                    const f = ((left + (i / 4) % w + .5) / scale - command.axis[0]) /
                              (command.axis[2] - command.axis[0]);
                    const t = Math.max(0, Math.min(1, f));
                    const color = command.kind === 1 ? [244 - 214*t, 40 + 50*t, 90 + 160*t] : command.color;
                    if (actual[i+3] < 250 || !color.every((value, k) => Math.abs(actual[i+k]-value) <= 2))
                        continue;
                    if (expected[i+3] >= 250 && opposite[i+3] === 0) expectedMatches++;
                    if (opposite[i+3] >= 250 && expected[i+3] === 0) oppositeMatches++;
                }
                return {painted, align, leftAligned: x === cx, expectedMatches, oppositeMatches};
            }''', {'command': command, 'direction': direction})
            assert result['painted'] == direction and result['align'] == 'left', result
            assert result['leftAligned'] and result['expectedMatches'] > 10, (width, dpr, mode, result)
            assert result['oppositeMatches'] == 0, (width, dpr, mode, result)
        assert 'cui_text_paragraph' in page.locator('#snippet').inner_text()

    for value, name in [('3', 'START'), ('4', 'END')]:
        page.locator('#text-alignment').select_option(value)
        page.wait_for_function('name => document.querySelector("#snippet").textContent.includes(name)',
                               arg='CUI_TEXT_ALIGN_' + name)
        commands = [c for c in page.evaluate(PAINTS) if c['kind'] == 1]
        assert len(commands) >= 4
        for c in commands:
            rtl = c['paragraph'].startswith('مراجعة')
            x, _, advance, _ = c['rect']
            left, _, right, _ = c['axis']
            expected = right - advance if rtl == (name == 'START') else left
            assert abs(x - expected) < .05, (name, c)
            painted = page.evaluate('text => paintedLines.findLast(line=>line.text===text)?.x',
                                    c['text'])
            # The first row may have no watched words. Whenever captured, the
            # actual Canvas origin must follow the Core draw-list position.
            if painted is not None:
                assert abs(painted - expected) < .05, (name, c, painted)
    page.locator('#text-alignment').select_option('-1')

def check_large_mixed_text(page):
    page.set_viewport_size({'width': 320, 'height': 900})
    page.locator('#text-size').select_option('128')
    page.wait_for_function('''() => {
        const e = cuiGallery.exports, canvas = document.querySelector('#preview');
        return e.gallery_typography_bottom() > 1800 && canvas.clientHeight >= e.gallery_typography_bottom();
    }''')
    commands = [c for c in page.evaluate(PAINTS) if c['kind'] == 1]
    # A host font may fit one or both question marks on the final line.
    paragraph = commands[-1]['paragraph']
    last_paragraph = ''.join(c['text'] for c in commands if c['paragraph'] == paragraph)
    assert last_paragraph.rstrip().endswith('??'), last_paragraph
    height = page.locator('#preview').evaluate('(e)=>e.clientHeight')
    assert all(c['rect'][1] + c['rect'][3] <= height for c in commands)
    page.locator('#text-size').select_option('24')
    page.wait_for_function("document.querySelector('#preview').clientHeight < 1400")


def check_layout_controls(page, dpr):
    page.wait_for_function('!document.querySelector(\'#text-family option[value="5"]\').disabled')
    page.locator('#text-family').select_option('5')
    page.locator('#text-size').select_option('48')
    page.locator('#text-paint').select_option('5')
    page.locator('#text-line-height').select_option('1')

    def lines():
        return [c for c in page.evaluate(PAINTS) if c['kind'] == 1]

    def wait_for_line_height(height):
        page.wait_for_function('h => (' + PAINTS + ')().some(c=>c.kind===1 && c.axis[3]-c.axis[1]===h)',
                               arg=height)

    wait_for_line_height(48)
    tight = lines()
    page.locator('#text-line-height').select_option('2')
    wait_for_line_height(96)
    loose = lines()
    assert len(loose) == len(tight) > 1 and [c['text'] for c in loose] == [c['text'] for c in tight]
    for i, (a, b) in enumerate(zip(tight, loose)):
        assert a['rect'][2] == b['rect'][2]
        assert abs((b['rect'][1] - a['rect'][1]) - (24 + i * 48)) < .05, (a, b)
    check_glyph_pixels(page, loose[0], 390, dpr)

    page.locator('#text-wrap').select_option('2')
    page.wait_for_function('() => document.querySelector("#snippet").textContent.includes("CUI_TEXT_WRAP_ANYWHERE")')
    anywhere = lines()
    assert ''.join(c['text'] for c in anywhere) == 'WiiW: Build with CUI'
    assert len(anywhere[0]['text']) > len(loose[0]['text']), (anywhere, loose)
    page.locator('#text-wrap').select_option('1')
    page.wait_for_function('() => document.querySelector("#snippet").textContent.includes("CUI_TEXT_WRAP_NONE")')
    nowrap = lines()
    assert len(nowrap) == 1 and nowrap[0]['text'] == 'WiiW: Build with CUI', nowrap
    assert nowrap[0]['rect'][2] > page.locator('#preview').evaluate('(e)=>e.clientWidth') - 48
    page.locator('#copy-snippet').click()
    page.wait_for_function('window.copiedCode?.includes("CUI_TEXT_WRAP_NONE")')
    assert '.line_height = 96' in page.evaluate('window.copiedCode')
    if dpr == 2:
        page.locator('#text-paint').select_option('4')
        page.locator('#text-size').select_option('128')
        page.wait_for_function('() => (' + PAINTS +
                               ')().some(c=>c.kind===1 && c.size===128 && c.text==="(456) ??")')
        mixed = lines()
        assert len(mixed) == 4 and mixed[0]['rect'][2] > 2000, mixed
        assert page.locator('#preview').is_visible()
    page.locator('#text-family').select_option('0')
    page.locator('#text-wrap').select_option('0')
    page.locator('#text-line-height').select_option('0')


def check_glyph_pixels(page, paint, width, dpr):
    # Read glyph interiors whose colors match the spatial field.
    result = page.evaluate('''c => {
        const canvas = document.querySelector('#preview');
        const ctx = canvas.getContext('2d');
        const scale = canvas.width / canvas.clientWidth;
        const [x, y, , height] = c.rect;
        const left = Math.floor(x * scale), top = Math.floor(y * scale);
        const width = Math.ceil(40 * scale), rows = Math.ceil(height * scale);
        const pixels = ctx.getImageData(left, top, width, rows).data;
        const dx = c.axis[2] - c.axis[0], dy = c.axis[3] - c.axis[1];
        const colors = [];
        for (let py = 0; py < rows; py++) {
            for (let px = 0; px < width; px++) {
                const at = (py * width + px) * 4;
                const x = (left + px + .5) / scale - c.axis[0];
                const y = (top + py + .5) / scale - c.axis[1];
                const fraction = (x * dx + y * dy) / (dx * dx + dy * dy);
                const t = Math.max(0, Math.min(1, fraction));
                const expected = [244 - 214 * t, 40 + 50 * t, 90 + 160 * t].map(Math.round);
                if (expected.every((value, channel) => Math.abs(pixels[at + channel] - value) <= 2))
                    colors.push(pixels[at]);
            }
        }
        return {count: colors.length, range: Math.max(...colors) - Math.min(...colors)};
    }''', paint)
    assert result['count'] > 10 and result['range'] > 3, (width, dpr, result, paint)


def check_heading(page, width, dpr):
    page.wait_for_function('(' + PAINTS + ')().some(c=>c.type===2&&c.text==="Draft")')
    commands = page.evaluate(PAINTS)
    heading = [c for c in commands if c['kind'] == 1]
    draft = next(c for c in commands if c['type'] == 2 and c['text'] == 'Draft')
    assert heading and all(c['axis'] == heading[0]['axis'] for c in heading)
    assert all(c['stops'] == [[0,244,40,90,255],[1,30,90,250,255]] for c in heading)
    label = ''.join(c['text'] for c in heading)
    if width == 390:
        assert len(heading) == 2 and label.endswith('…') and label.startswith('WiiW'), heading
    else:
        assert len(heading) == 1 and label == 'WiiW: Build with CUI', heading
    assert abs(heading[-1]['rect'][0] + heading[-1]['rect'][2] - heading[0]['axis'][2]) < .1
    assert heading[0]['axis'][2] < draft['rect'][0]
    check_glyph_pixels(page, heading[0], width, dpr)


def check_vertical_lines(page, width, dpr):
    page.locator('#text-size').select_option('48')
    page.locator('#text-paint').select_option('5')
    for family in [0, 4]:
        page.wait_for_function('id => !document.querySelector(`#text-family option[value="${id}"]`).disabled', arg=family)
        page.locator('#text-family').select_option(str(family))
        page.wait_for_function('id => (' + PAINTS + ')().some(c=>c.kind===1&&c.family===id&&c.axis[3]>c.axis[1])', arg=family)
        lines = [c for c in page.evaluate(PAINTS) if c['kind'] == 1]
        assert (len(lines) > 1) == (width == 390), lines
        assert ''.join(c['text'] for c in lines) == 'WiiW: Build with CUI'
        height = page.locator('#preview').evaluate('(element) => element.clientHeight')
        center = lines[0]['rect'][0] + lines[0]['rect'][2] / 2
        for index, line in enumerate(lines):
            x, y, advance, pitch = line['rect']
            x0, y0, x1, y1 = line['axis']
            assert abs(x + advance / 2 - center) < .1
            assert abs(x0 - x) < .1 and x1 == x0
            assert abs(y0 - (y - 12)) < .1 and abs(y1 - y0 - pitch) < .1, line
            assert pitch == 84 and y1 <= height
            assert abs(y0 - lines[0]['axis'][1] - index * pitch) < .1
        check_glyph_pixels(page, lines[0], width, dpr)
    page.locator('#copy-snippet').click()
    page.wait_for_function('window.copiedCode?.includes("CUI_TEXT_ANCHOR_LINE")')
    code = page.evaluate('window.copiedCode')
    assert '.y1 = 1' in code and '.line_height = 84' in code
    page.locator('#text-family').select_option('0')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory',type=Path,default=Path('build/web'))
    parser.add_argument('--url', help='Optional published Pages base URL')
    parser.add_argument('--chromium')
    args=parser.parse_args()
    font_requested = threading.Event()
    width_font_requested = threading.Event()
    release_font = threading.Event()
    class Handler(SimpleHTTPRequestHandler):
        def do_GET(self):
            path = urlsplit(self.path).path
            if path.endswith('/assets/fonts/geist-mono.woff2') or path.endswith('/assets/fonts/noto-sans-variable.woff2'):
                requested = font_requested if path.endswith('/geist-mono.woff2') else width_font_requested
                requested.set()
                if not release_font.wait(timeout=25):
                    self.send_error(503)
                    return
            super().do_GET()
        def log_message(self,*_args):pass
    server = None
    if args.url:
        base = args.url.rstrip('/') + '/'
    else:
        server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = f'http://127.0.0.1:{server.server_port}/'
    try:
        with sync_playwright() as pw:
            browser=pw.chromium.launch(headless=True,**({'executable_path':args.chromium} if args.chromium else {}))
            for width in [1280,390]:
                for dpr in [1,2]:
                    context=browser.new_context(viewport={'width':width,'height':900},device_scale_factor=dpr)
                    page=context.new_page();errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
                    check_font_loading = not args.url and width == 1280 and dpr == 1
                    page.goto(base + '#Theme', wait_until='domcontentloaded')
                    page.wait_for_function('window.cuiGallery?.renderedComponent==="Theme"')
                    if check_font_loading:
                        assert font_requested.wait(timeout=5)
                        assert width_font_requested.wait(timeout=5)
                        assert page.locator('#text-family option[value="5"]').is_disabled()
                        assert page.locator('#text-family option[value="6"]').is_disabled()
                        assert page.locator('#text-family option[value="7"]').is_disabled()
                        release_font.set()
                    page.locator('#text-size').select_option('48')
                    page.locator('#text-paint').select_option('1')
                    page.wait_for_function('('+PAINTS+')().some(c=>c.kind===1)')
                    paints=[c for c in page.evaluate(PAINTS) if c['kind']==1]
                    assert paints and all(c['type']==2 for c in paints)
                    assert all(c['stops']==[[0,244,40,90,255],[1,30,90,250,255]] for c in paints)
                    assert all(c['axis'][2]>c['axis'][0] for c in paints)
                    check_glyph_pixels(page, paints[0], width, dpr)
                    assert 'cui_text_paragraph(' in page.locator('#snippet').inner_text()
                    page.evaluate('''()=>{window.copiedCode=null;Object.defineProperty(navigator,'clipboard',{configurable:true,value:{writeText:async text=>{window.copiedCode=text;}}});}''')
                    page.locator('#copy-snippet').click()
                    page.wait_for_function('window.copiedCode?.includes("cui_text_gradient_stop")')
                    page.locator('#text-paint').select_option('2')
                    check_heading(page, width, dpr)
                    assert 'cui_text_ellipsis_painted' in page.locator('#snippet').inner_text()
                    page.locator('#copy-snippet').click()
                    page.wait_for_function('window.copiedCode?.includes("cui_text_ellipsis_painted")')
                    if width == 1280 and dpr == 2:
                        for target in (390, 1280):
                            page.set_viewport_size({'width': target, 'height': 900})
                            page.wait_for_function(
                                'expected=>(' + PAINTS +
                                ')().some(c=>c.kind===1&&c.text==="…")===expected',
                                arg=target == 390)
                            check_heading(page, target, dpr)
                    check_vertical_lines(page, width, dpr)
                    if width == 390:
                        check_layout_controls(page, dpr)
                    check_mixed_direction(page, width, dpr)
                    if width == 390 and dpr == 1:
                        check_large_mixed_text(page)
                        page.set_viewport_size({'width': width, 'height': 900})
                    page.locator('#text-paint').select_option('0')
                    page.wait_for_function('!('+PAINTS+')().some(c=>c.kind===1)')
                    if width == 1280 and dpr == 1:
                        check_bundled_fonts(page)
                    check_condensed_fonts(page, width, dpr)
                    assert page.evaluate('cuiGallery.exports.gallery_error()')==0
                    page.locator('#component-guides').get_by_role('link',name='Gradient text',exact=True).click()
                    page.locator('#docs-title').filter(has_text='Gradient text').wait_for(state='visible')
                    assert not errors,errors
                    context.close()
            browser.close()
        print('PASS WASM gradient line anchors and paragraph-direction pixels at DPR 1/2, 128px type at 320px width, bundled and condensed fonts, copied API and guide')
    finally:
        if server:
            release_font.set()
            server.shutdown()
            server.server_close()
if __name__=='__main__':main()
