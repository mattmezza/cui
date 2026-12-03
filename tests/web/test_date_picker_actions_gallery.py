#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Real WASM date-only actions with desktop pointer/keyboard and CDP touch."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import threading
from playwright.sync_api import expect, sync_playwright
from test_touch_components import Audit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--url', help='Optional published gallery base URL')
    parser.add_argument('--chromium')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

    server = None
    url = args.url.rstrip('/') if args.url else None
    if not url:
        server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}'
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(headless=True, executable_path=args.chromium)
            for touch in (False, True):
                a = Audit(browser, url)
                if touch:
                    a.page.set_viewport_size({'width': 390, 'height': 844})
                a.route('DatePicker')
                a.configure('date-locale', 0)

                def click(name, role=1):
                    target = a.target(name, role)
                    if touch:
                        a.tap(target)
                    else:
                        point = a.point(target)
                        a.page.mouse.click(point['x'], point['y'])
                    a.page.wait_for_timeout(90)

                def value(expected):
                    a.page.wait_for_function('(n)=>cuiGallery.exports.gallery_date_value()===n', arg=expected)

                def absent(name):
                    assert not any(s['name'] == name for s in a.snapshot()), name

                def changes(count):
                    assert f'Date changes: {count}' in a.texts(), a.texts()

                def copy_compile(clear):
                    code = a.page.locator('#snippet').inner_text()
                    assert '#include "cui/cui_date_picker_actions.h"' in code
                    assert 'cui_date_picker_actions_present_scrollable_v1(' in code
                    assert f'.cleanable = {str(clear).lower()}' in code
                    assert ('CUI_DATE_PICKER_DELETE_SCOPE' if clear else 'CUI_DATE_PICKER_DELETE_OFF') in code
                    a.page.context.grant_permissions(['clipboard-read', 'clipboard-write'])
                    a.page.locator('#copy-snippet').click()
                    a.page.wait_for_timeout(80)
                    assert a.page.evaluate('navigator.clipboard.readText()') == code
                    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                                    '-I', str(root / 'include'), '-x', 'c', '-fsyntax-only', '-'],
                                   input=code, text=True, check=True, capture_output=True)

                assert 'cui_date_picker_present_scrollable_v1(' in a.page.locator('#snippet').inner_text()
                absent('Clear button and Delete')
                absent('Clear date')
                opener = a.page.locator('#accessible button[aria-haspopup="dialog"]')
                assert opener.get_attribute('aria-expanded') == 'false'
                assert opener.get_attribute('aria-controls') is None
                if touch:
                    click('10/12/2026')
                else:
                    opener.evaluate('(button) => button.click()')
                dialog = a.page.locator('#accessible [role="dialog"][aria-modal="true"]')
                dialog.wait_for(state='attached')
                assert dialog.get_attribute('aria-label') == 'Date'
                assert opener.count() == 0
                day = dialog.locator('button[aria-label="10/12/2026"]')
                assert day.get_attribute('aria-expanded') is None
                year = dialog.locator('button[aria-label="Choose year"]')
                month = dialog.locator('button[aria-label="Choose month"]')
                assert year.get_attribute('aria-expanded') == month.get_attribute('aria-expanded') == 'false'
                year.evaluate('(button) => button.click()')
                expect(year).to_have_attribute('aria-expanded', 'true')
                absent('Launch day')
                a.page.keyboard.press('Escape')
                day.wait_for(state='attached')
                assert year.get_attribute('aria-expanded') == 'false'
                a.page.keyboard.press('Escape')
                dialog.wait_for(state='detached')
                assert opener.get_attribute('aria-expanded') == 'false'
                value(20261012)
                click('Date-only actions', 2)
                value(20261012)
                changes(0)
                copy_compile(False)
                absent('Clear date')
                click('10/12/2026')
                assert dialog.get_attribute('aria-label') == 'Date'
                assert dialog.locator('button[aria-label="Launch day"]').get_attribute('aria-expanded') is None
                click('Launch day')
                value(20261105)
                changes(1)
                click('11/05/2026')
                click('Launch day')
                value(20261105)
                changes(1)
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                a.assert_shows_text('Calendar closed after applying a preset')
                a.page.keyboard.press('Delete')
                value(20261105)  # Delete policy remains OFF until explicitly enabled.
                changes(1)
                click('Clear button and Delete', 2)
                a.configure('design-size', 14)
                clear = a.target('Clear date', 1)['f']
                assert clear[4] == 264
                assert clear[2] + clear[4] < a.page.locator('canvas').bounding_box()['height']
                a.configure('design-size', 6)
                assert a.target('Clear date', 1)['f'][4] == 48
                assert a.target('11/05/2026', 1)['f'][4] == 48
                copy_compile(True)
                assert a.target('Clear date', 1)['f'][5] == 0
                click('Clear date')
                value(0)
                changes(2)
                absent('Clear date')
                click('Date')
                click('Review day')
                value(20261218)
                changes(3)
                # Preset focuses its trigger; real browser Delete clears once.
                a.page.keyboard.press('Delete')
                value(0)
                changes(4)
                click('Date')
                click('Launch day')
                value(20261105)
                # Scope Delete also works from a real Calendar header in its popup.
                click('11/05/2026')
                click('Choose month')
                a.page.keyboard.press('Delete')
                value(0)
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                a.assert_shows_text('Calendar closed after clearing the date')
                click('Date')
                click('Launch day')
                value(20261105)
                click('11/05/2026')
                # Host disabled state closes the popup and gates every action.
                a.configure('disabled', True)
                absent('Launch day')
                assert a.target('Clear date', 1)['f'][5] == 1
                assert a.target('11/05/2026', 1)['f'][5] == 1
                click('Clear date')
                click('11/05/2026')
                a.page.keyboard.press('Delete')
                value(20261105)
                changes(7)
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                a.configure('disabled', False)
                click('Clear button and Delete', 2)
                absent('Clear date')
                click('Date-only actions', 2)
                value(20261105)
                assert 'cui_date_picker_present_scrollable_v1(' in a.page.locator('#snippet').inner_text()
                absent('Clear button and Delete')
                click('11/05/2026')
                absent('Launch day')
                a.page.keyboard.press('Escape')
                a.page.set_viewport_size({'width': a.page.viewport_size['width'], 'height': 410})
                a.page.wait_for_function('document.querySelector("canvas").clientHeight < 260')
                click('Date-only actions', 2)
                click('11/05/2026')
                viewport = a.target('Scrollable content', predicate=lambda s: s['f'][21] > 40)
                if touch:
                    for _ in range(7):
                        body = a.target('Scrollable content')
                        if body['f'][19] >= body['f'][21] - .1:
                            break
                        a.drag(body, 0, -55, .5, .7)
                else:
                    point = a.point(viewport)
                    a.page.mouse.move(point['x'], point['y'])
                    a.page.mouse.wheel(0, 500)
                    a.page.wait_for_timeout(100)
                body = a.target('Scrollable content')['f']
                review = a.target('Review day', 1)['f']
                assert body[19] > 0
                assert body[2] <= review[2] and review[2] + review[4] <= body[2] + body[4] + 1
                value(20261105)
                click('Review day')
                value(20261218)
                a.assert_shows_text('Calendar closed after applying a preset')
                assert a.page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
                assert not a.errors, a.errors
                a.page.close()
                print(f'PASS: DatePicker presets, Clear and Delete, disabled state, short-window scrolling and copied C11 usage; touch={touch}', flush=True)
            browser.close()
    finally:
        if server:
            server.shutdown()
            server.server_close()


if __name__ == '__main__':
    main()
