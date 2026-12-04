#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Split-button paint policies and shadow gates through real WASM and input."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit
from test_questionnaire_progress_gallery import compile_usage


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(headless=True, executable_path=args.chromium)
            for mobile, dpr in ((False, 1), (False, 2), (True, 2)):
                context = browser.new_context(viewport={'width':390 if mobile else 1280,'height':1000},has_touch=mobile,device_scale_factor=dpr)
                a = Audit.__new__(Audit)
                a.page = context.new_page(); a.errors = []; a.active_touch = False
                a.page.on('pageerror', lambda error:a.errors.append(str(error)))
                a.session = context.new_cdp_session(a.page)
                a.page.goto(f'http://127.0.0.1:{server.server_port}/#DropdownButton')
                a.page.wait_for_function('window.cuiGallery?.renderedComponent === "DropdownButton"')
                def activate(name, role=1):
                    target = a.target(name, role)
                    if mobile:
                        a.tap(target)
                    else:
                        point = a.point(target)
                        a.page.mouse.click(point['x'], point['y'])
                    a.page.wait_for_timeout(80)
                def shadows():
                    return a.page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===7).length;}')
                assert a.page.locator('#dropdown-paint').input_value() == '1'
                assert a.page.locator('#dropdown-shadow').is_disabled()
                unstyled_height = a.target('Export workspace', 1)['f'][4]
                a.configure('choice-typography', True)
                def typography(label):
                    return a.page.evaluate("""text => {
                        const e = cuiGallery.exports, decoder = new TextDecoder();
                        for (let i = 0; i < e.gallery_count(); ++i) {
                            if (e.gallery_command(i, 0) !== 2) continue;
                            const label = decoder.decode(new Uint8Array(
                                e.memory.buffer, e.gallery_command_text(i), e.gallery_command_length(i)));
                            if (label === text)
                                return [e.gallery_command_family(i), e.gallery_command(i, 11),
                                        e.gallery_command(i, 4), e.gallery_command(i, 22)];
                        }
                    }""", label)
                assert a.target('Export workspace', 1)['f'][4] == unstyled_height
                assert typography('Export workspace') == [2, 16, min(40, unstyled_height), 2]
                assert 'cui_set_text_defaults_v2' in a.page.locator('#snippet').inner_text()
                for policy in ('0', '1'):
                    a.configure('dropdown-paint', policy)
                    compile_usage(a.page.locator('#snippet').inner_text())
                    before = a.page.evaluate('cuiGallery.exports.gallery_clicks()')
                    activate('Export workspace')
                    assert a.page.evaluate('cuiGallery.exports.gallery_clicks()') == before+1
                    activate('Export options')
                    assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                    assert a.target('Priority', 16)['f'][4] >= 40
                    row_type = typography('Priority')
                    assert row_type == [2, 16, 40, 2], row_type
                    activate('Priority', 16)
                    assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                    assert a.page.evaluate('cuiGallery.exports.gallery_clicks()') == before+1
                a.configure('choice-typography', False)
                if not mobile:
                    a.configure('theme', '1')
                    a.configure('dropdown-variant', '5')
                    point = a.point(a.target('Export workspace', 1))
                    a.page.mouse.move(point['x'], point['y'])
                    a.page.wait_for_timeout(80)
                    def action_alpha():
                        bounds = a.target('Export workspace', 1)['f'][1:5]
                        return a.page.evaluate('''b=>{const e=cuiGallery.exports;for(let i=0;i<e.gallery_count();i++)if(e.gallery_command(i,0)===0&&[1,2,3,4].every((f,k)=>Math.abs(e.gallery_command(i,f)-b[k])<.01))return e.gallery_command(i,8);throw Error('missing action surface');}''',bounds)
                    assert action_alpha() == 255 // 2, action_alpha()
                    a.configure('dropdown-paint', '0')
                    assert action_alpha() == 255
                    a.configure('dropdown-paint', '1')
                a.configure('dropdown-variant', '11')
                assert not a.page.locator('#dropdown-shadow').is_disabled()
                assert shadows() == 0
                a.configure('dropdown-shadow', True)
                assert shadows() == 2
                compile_usage(a.page.locator('#snippet').inner_text())
                a.configure('dropdown-action', '2')
                before = a.page.evaluate('cuiGallery.exports.gallery_clicks()')
                activate('Export workspace')
                assert a.page.evaluate('cuiGallery.exports.gallery_clicks()') == before
                assert shadows() == 2
                a.configure('disabled', True)
                assert shadows() == 0
                activate('Export options')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                a.configure('disabled', False)
                a.configure('dropdown-action', '0')
                a.configure('dropdown-paint', '0')
                assert a.page.locator('#dropdown-shadow').is_disabled()
                assert shadows() == 0
                a.route('Button')
                assert a.page.locator('#dropdown-paint').is_hidden()
                assert a.page.locator('#dropdown-shadow-control').is_hidden()
                a.route('DropdownButton')
                assert a.page.locator('#dropdown-paint').input_value() == '1'
                assert not a.page.locator('#dropdown-shadow').is_checked()
                assert a.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                assert not a.errors, a.errors
                print(f'PASS DropdownButton policies, shadow gates and input mobile={mobile} DPR={dpr}')
                context.close()
            browser.close()
    finally:
        server.shutdown(); server.server_close()


if __name__ == '__main__':
    main()
