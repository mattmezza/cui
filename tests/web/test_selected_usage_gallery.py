#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Real clipboard code matches gallery modes, including choices inside a dialog."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import tempfile
import threading
from playwright.sync_api import sync_playwright
from test_questionnaire_progress_gallery import compile_usage
from test_touch_components import Audit, SNAPSHOT

ROOT = Path(__file__).resolve().parents[2]


def nested_choices(page, url):
    audit = Audit.__new__(Audit)
    audit.page = page

    def wait_for(name, *, focused=False, present=True):
        page.wait_for_function(
            f'args=>({SNAPSHOT})().some(s=>s.name===args.name&&(!args.focused||s.f[7]===1))===args.present',
            arg={'name': name, 'focused': focused, 'present': present})

    def activate(name, role=None):
        wait_for(name)
        point = audit.point(audit.target(name, role))
        if page.viewport_size['width'] < 500:
            page.touchscreen.tap(point['x'], point['y'])
        else:
            page.mouse.click(point['x'], point['y'])

    for family in ('Select', 'Combobox'):
        page.goto(f'{url}/#{family}')
        page.wait_for_function('name=>window.cuiGallery?.renderedComponent===name', arg=family)
        page.locator('#combobox-dialog').check()
        page.locator('#control-cursor').select_option('13')
        select = family == 'Select'
        opener = 'Choose a service in a dialog' if select else 'Choose fruit in a dialog'
        dialog = 'Service selection' if select else 'Fruit selection'
        for multiple in (False, True):
            field = 'Delivery' if select else 'Find fruits' if multiple else 'Find a fruit'
            item = 'Standard' if select else 'Apple'
            call = f'cui_{family.lower()}{"_multi" if multiple else ""}('
            page.locator('#selection-mode').select_option(str(int(multiple)))
            page.wait_for_function("""call=>{
                const code=document.querySelector('#snippet').textContent;
                return code.includes(call) && code.includes('cui_surface_begin(') &&
                       code.includes('cui_set_cursor(ui, field, CUI_CURSOR_HELP)');
            }""", arg=call)
            compile_usage(page.locator('#snippet').text_content())
            activate(opener, 1)
            wait_for(dialog)
            activate(field, 1 if select else None)
            if select:
                wait_for(item, focused=True)
                page.keyboard.press('Shift+Tab')
            else:
                wait_for(item)
            wait_for(field, focused=True)
            wait_for(item)
            page.keyboard.press('Escape')
            wait_for(item, present=False)
            wait_for(dialog)
            wait_for(field, focused=True)
            page.keyboard.press('Escape')
            wait_for(dialog, present=False)
            wait_for(opener, focused=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0),
        partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as pw, tempfile.TemporaryDirectory() as temporary:
            browser = pw.chromium.launch(headless=True,
                **({'executable_path': args.chromium} if args.chromium else {}))
            for width in [1280, 390]:
                page = browser.new_page(viewport={'width': width, 'height': 900},
                    has_touch=width < 500, permissions=['clipboard-read', 'clipboard-write'])
                errors = []
                page.on('pageerror', lambda error: errors.append(str(error)))
                for name, modes in [('Button', [1, 2, 3, 4]), ('Input', [4, 5, 6, 7, 8, 9])]:
                    page.goto(f'http://127.0.0.1:{server.server_port}/#{name}')
                    page.wait_for_function('(name)=>window.cuiGallery&&cuiGallery.renderedComponent===name', arg=name)
                    control = '#button-collection' if name == 'Button' else '#input-mode'
                    if name == 'Input' and not page.evaluate('cuiGallery.exports.gallery_regex_available()'):
                        assert page.locator('#input-mode option[value="9"]').is_disabled()
                        modes = [mode for mode in modes if mode != 9]
                    for mode in modes:
                        page.locator(control).select_option(str(mode))
                        page.locator('#design-size').select_option('5')
                        page.locator('#disabled').check()
                        group_shadows = name == 'Button' and mode in (3, 4)
                        expected = ['.design_size = CUI_DESIGN_LG', '.disabled = true']
                        if name == 'Button':
                            page.locator('#button-focus').select_option('2')
                            expected += [f'.multiple = {str(mode == 2).lower()}',
                                         f'.vertical = {str(mode == 3).lower()}',
                                         'cui_button_group_focus_ex', 'CUI_BUTTON_FOCUS_OUTER_RING']
                            if group_shadows:
                                page.locator('#control-shadows').check()
                                expected.remove('cui_button_group_focus_ex')
                                expected += ['cui_button_group_wrap_ex' if mode == 4
                                             else 'cui_button_group_surface_ex',
                                             '.active = button_shadow']
                        elif mode == 9:
                            expected += ['cui_regex_matcher(&view->session)', 'cui_regex_compile']
                        elif mode >= 7:
                            expected += ['CUI_EDIT_FORMAT_PATTERN' if mode == 7 else 'CUI_EDIT_FORMAT_NUMBER']
                        else:
                            expected += [f'.masked = {str(mode != 5).lower()}',
                                         'NEW_PASSWORD' if mode == 6 else 'PURPOSE_PASSWORD']
                        page.wait_for_function('(expected)=>expected.every(part=>document.querySelector("#snippet").textContent.includes(part))', arg=expected)
                        code = page.locator('#snippet').text_content()
                        if name == 'Button':
                            assert f'.multiple = {str(mode == 2).lower()}' in code
                            assert f'.vertical = {str(mode == 3).lower()}' in code
                            assert '.change_user = view' in code
                        elif mode == 9:
                            assert 'cui_regex_matcher(&view->session)' in code
                            assert 'cui_regex_session_destroy' in code
                        elif mode >= 7:
                            assert ('CUI_EDIT_FORMAT_PATTERN' if mode == 7 else 'CUI_EDIT_FORMAT_NUMBER') in code
                            assert '.format_workspace = {workspace, capacity}' in code
                        else:
                            assert f'.masked = {str(mode != 5).lower()}' in code
                            assert ('NEW_PASSWORD' if mode == 6 else 'PURPOSE_PASSWORD') in code
                        page.locator('#copy-snippet').click()
                        page.wait_for_function('()=>document.querySelector("#copy-snippet").textContent==="Copied"')
                        assert page.evaluate('navigator.clipboard.readText()') == code
                        source = Path(temporary) / 'copied.c'
                        source.write_text(code)
                        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-fsyntax-only', '-I', str(ROOT / 'include'),
                            str(source)], check=True, capture_output=True)
                        page.locator('#disabled').uncheck()
                        if group_shadows:
                            page.locator('#control-shadows').uncheck()
                    page.locator(control).select_option('0')
                    page.wait_for_function('()=>!document.querySelector("#snippet").textContent.includes("#include")')
                nested_choices(page, f'http://127.0.0.1:{server.server_port}')
                assert not errors, errors
                page.close()
            browser.close()
    finally:
        server.shutdown()
    print('PASS: desktop/mobile usage examples, C11 snippets and Escape in nested choice popups')


if __name__ == '__main__':
    main()
