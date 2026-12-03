#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Exercise the real WASM color popup, inline hex drafts and picker synchronization."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_questionnaire_progress_gallery import compile_usage
from test_touch_components import Audit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium', type=Path, help='Path to a local Chromium executable')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(headless=True, executable_path=args.chromium)
            page = browser.new_page(viewport={'width': 1200, 'height': 1000}, device_scale_factor=2)
            errors = []
            page.on('pageerror', lambda error: errors.append(str(error)))
            page.goto(f'http://127.0.0.1:{server.server_port}/#ColorPicker')
            page.wait_for_function('window.cuiGallery?.renderedComponent==="ColorPicker"')
            def click(name):
                page.locator('#preview').scroll_into_view_if_needed()
                target = page.evaluate('''name=>{const w=cuiGallery.exports,d=new TextDecoder();
                  for(let i=0;i<w.gallery_semantic_count();i++){
                    const text=d.decode(new Uint8Array(w.memory.buffer,w.gallery_semantic_name(i),w.gallery_semantic_length(i)));
                    if(text===name)return {x:w.gallery_semantic(i,1),y:w.gallery_semantic(i,2),width:w.gallery_semantic(i,3),height:w.gallery_semantic(i,4)};
                  }throw Error('Missing target '+name);}''', name)
                bounds = page.locator('#preview').bounding_box()
                page.evaluate('(y)=>window.scrollBy(0,y-innerHeight/2)', bounds['y']+target['y'])
                bounds = page.locator('#preview').bounding_box()
                page.mouse.click(bounds['x']+target['x']+target['width']/2,
                                 bounds['y']+target['y']+target['height']/2)
            def painted(text):
                expression = '''text=>{const w=cuiGallery.exports,d=new TextDecoder();
                  return Array.from({length:w.gallery_count()},(_,i)=>d.decode(new Uint8Array(w.memory.buffer,w.gallery_command_text(i),w.gallery_command_length(i)))).join('').includes(text);}'''
                try:
                    page.wait_for_function(expression, arg=text)
                except Exception:
                    print('Missing:', text, 'Errors:', errors, flush=True)
                    print(page.evaluate('''()=>{const w=cuiGallery.exports,d=new TextDecoder();
                      return Array.from({length:w.gallery_count()},(_,i)=>d.decode(new Uint8Array(w.memory.buffer,w.gallery_command_text(i),w.gallery_command_length(i)))).join('|');}'''), flush=True)
                    raise
            def replace(text, enabled=True):
                click('Hex color')
                if enabled:
                    page.wait_for_function('document.activeElement?.id==="cui-ime-input" && cuiGallery.exports.gallery_text_config(0)')
                page.keyboard.press('Control+a')
                page.keyboard.type(text)
            trigger = page.locator('#accessible button[aria-label="Accent color"]')
            assert trigger.get_attribute('aria-haspopup') == 'dialog'
            assert trigger.get_attribute('aria-expanded') == 'false'
            assert trigger.get_attribute('aria-controls') is None
            trigger.evaluate('(button) => button.click()')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            assert trigger.count() == 0
            proxy = page.locator('#accessible [aria-modal="true"] #cui-ime-input')
            proxy.wait_for()
            assert proxy.get_attribute('aria-label') == 'Hex color'
            replace('#00FF00')
            page.keyboard.press('Enter')
            painted('Accent commits: 1')
            painted('#00FF00')
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            assert page.locator('#cui-ime-input').count() == 0
            assert trigger.get_attribute('aria-expanded') == 'false'
            assert page.locator('#preview').evaluate('(node) => node === document.activeElement')
            click('Accent color')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            page.wait_for_function('document.activeElement?.id==="cui-ime-input" && cuiGallery.exports.gallery_text_config(0)')
            page.keyboard.press('Shift+Tab')
            page.wait_for_function('''() => {
                if (document.activeElement !== document.querySelector('canvas')) return false;
                const w = cuiGallery.exports, decoder = new TextDecoder();
                for (let i = 0; i < w.gallery_semantic_count(); ++i) {
                    if (w.gallery_semantic(i, 0) !== 8 || !w.gallery_semantic(i, 7)) continue;
                    const name = new Uint8Array(w.memory.buffer, w.gallery_semantic_name(i), w.gallery_semantic_length(i));
                    return decoder.decode(name) === 'Palette';
                }
                return false;
            }''')
            page.keyboard.press('ArrowRight')
            painted('Saturation')
            click('Lightness')
            painted('Channel updates: 2')
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 1
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            compile_usage(page.locator('#snippet').inner_text())

            click('Accent color')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1 && cuiGallery.exports.gallery_text_config(0)')

            def focused_swatch(position):
                return page.wait_for_function('''position => {
                    const w = cuiGallery.exports, decoder = new TextDecoder();
                    for (let i = 0; i < w.gallery_semantic_count(); ++i) {
                        if (w.gallery_semantic(i, 0) !== 4 || !w.gallery_semantic(i, 7)) continue;
                        const wanted = position === -1 ? w.gallery_semantic(i, 32) : position;
                        if (w.gallery_semantic(i, 31) !== wanted) continue;
                        const label = new Uint8Array(w.memory.buffer, w.gallery_semantic_name(i), w.gallery_semantic_length(i));
                        return decoder.decode(label);
                    }
                    return false;
                }''', arg=position).json_value()

            page.keyboard.press('Tab')
            focused_swatch(1)
            page.keyboard.press('ArrowRight')
            focused_swatch(2)
            page.keyboard.press('ArrowDown')
            focused_swatch(8)
            page.keyboard.press('Home')
            focused_swatch(1)
            page.keyboard.press('End')
            color = focused_swatch(-1)
            painted('Accent commits: 1')
            page.keyboard.press('Enter')
            painted('Accent commits: 2')
            painted(color)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0

            before = page.evaluate('cuiGallery.exports.gallery_color_rgba()>>>0')
            replace('#12')
            painted('incomplete draft')
            page.keyboard.press('Enter')
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()>>>0') == before
            painted('Hex commits: 0')
            replace('#12345678')
            page.keyboard.press('Enter')
            painted('Hex commits: 1')
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()>>>0') == 0x12345678
            page.keyboard.press('Enter')  # Equal-value commits remain observable.
            painted('Hex commits: 2')
            replace('#F')
            painted('incomplete draft')
            painted('#F')
            page.evaluate('cuiGallery.exports.gallery_screen_color(0xABCDEF);cuiGallery.render();')
            painted('#F')  # Dirty draft survives an external picker update.
            click('Use picker color')
            painted('#ABCDEF78')
            page.locator('#disabled').check()
            replace('#000000', enabled=False)
            page.keyboard.press('Enter')
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()>>>0') == 0xABCDEF78
            painted('Hex commits: 2')
            page.locator('#disabled').uncheck()
            page.set_viewport_size({'width': 390, 'height': 844})
            painted('Hex draft')
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
            assert not errors, errors
            mobile = Audit(browser, f'http://127.0.0.1:{server.server_port}')
            mobile.page.set_viewport_size({'width': 390, 'height': 844})
            mobile.route('ColorPicker')
            mobile.tap(mobile.target('Accent color', 1))
            mobile.page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            mobile.tap(mobile.target('HSLA', 8))
            alpha = mobile.target('Alpha', 5)
            mobile.drag(alpha, -32, 0)
            assert mobile.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
            assert any(t.startswith('Channel updates: ') and t != 'Channel updates: 0'
                       for t in mobile.texts())
            mobile.tap(mobile.target('Palette', 8))
            swatch = mobile.target(role=4, predicate=lambda n: n['name'].startswith('#'))
            mobile.tap(swatch)
            mobile.page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            assert 'Accent commits: 1' in mobile.texts()
            assert swatch['name'] in mobile.texts()
            for size in ('3', '14'):
                before = mobile.page.evaluate('cuiGallery.frame')
                mobile.page.locator('#design-size').select_option(size)
                if size != '3':
                    mobile.page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before)
                button = mobile.target('Use picker color', 1)
                assert button['f'][2] + button['f'][4] <= mobile.page.locator('canvas').evaluate(
                    'element=>element.clientHeight')
                assert mobile.page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
            assert not mobile.errors, mobile.errors
            browser.close()
            print('PASS: color popup palette navigation, live HSLA, keyboard and touch, C usage, and inline hex drafts')
    finally:
        server.shutdown()
        server.server_close()


if __name__ == '__main__':
    main()
