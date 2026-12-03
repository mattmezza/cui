#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Real optional DateTime WASM popup; desktop and CDP touch, no direct value mutation."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import threading
from playwright.sync_api import sync_playwright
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
                    a.page.wait_for_timeout(100)

                def absent(name):
                    assert not any(s['name'] == name for s in a.snapshot()), name

                def value(date, time):
                    a.page.wait_for_function('([d,t])=>cuiGallery.exports.gallery_date_value()===d && cuiGallery.exports.gallery_control_stats(12)===t', arg=[date, time])

                def modal(expected):
                    assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == expected

                def changes(count):
                    assert f'Date and time changes: {count}' in a.texts(), a.texts()

                def copy_snippet(code):
                    a.page.context.grant_permissions(['clipboard-read', 'clipboard-write'])
                    a.page.locator('#copy-snippet').click()
                    a.page.wait_for_timeout(80)
                    assert a.page.evaluate('navigator.clipboard.readText()') == code
                    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                                    '-I', str(root / 'include'), '-x', 'c', '-fsyntax-only', '-'],
                                   input=code, text=True, check=True, capture_output=True)

                def pattern_display(name, text, function, pattern):
                    painted = a.texts()
                    if touch and ' · ' in text and text not in painted:
                        # The single-line trigger elides wide formats when the system font
                        # cannot fit the entire timestamp on this viewport.
                        date_prefix = text.split(' · ', 1)[0]
                        assert '…' in painted and any(
                            fragment.startswith(date_prefix) and text.startswith(fragment)
                            for fragment in painted
                        ), painted
                    else:
                        assert text in painted, painted
                    node = a.page.locator('#accessible').get_by_role('button', name=name, exact=True)
                    assert node.get_attribute('aria-description') == text
                    code = a.page.locator('#snippet').inner_text()
                    assert function + '(' in code and f'cui_string("{pattern}")' in code
                    copy_snippet(code)

                def snippet(seconds, twelve, clear, locale='EN_US'):
                    code = a.page.locator('#snippet').inner_text()
                    assert '#include "cui/cui_date_time_picker.h"' in code
                    assert 'cui_date_time_picker_present_scrollable_v1(' in code
                    assert ('CUI_DATE_TIME_SECOND' if seconds else 'CUI_DATE_TIME_MINUTE') in code
                    assert f'.twelve_hour = {str(twelve).lower()}' in code
                    assert f'.cleanable = {str(clear).lower()}' in code
                    assert f'CUI_DATE_LOCALE_{locale}' in code
                    copy_snippet(code)

                assert 'cui_date_picker_present_scrollable_v1(' in a.page.locator('#snippet').inner_text()
                a.configure('date-display-pattern', 1)
                pattern_display('Date', '12 Oct 2026', 'cui_date_picker_present_scrollable_v1', '%d %b %Y')
                assert a.page.evaluate('cuiGallery.exports.gallery_date_value()') == 20261012
                a.configure('date-display-pattern', 0)
                absent('Include seconds'); absent('12-hour clock')
                click('Date + time', 2)
                value(20261012, 93000)
                changes(0)
                absent('Date-only actions')
                snippet(False, False, False)
                opener = a.page.locator('#accessible button[aria-label="Date and time"]')
                assert opener.get_attribute('aria-haspopup') == 'dialog'
                assert opener.get_attribute('aria-expanded') == 'false'
                if touch:
                    click('Date and time')
                else:
                    opener.evaluate('(button) => button.click()')
                dialog = a.page.locator('#accessible [role="dialog"][aria-modal="true"][aria-label="Date and time"]')
                dialog.wait_for(state='attached')
                assert opener.count() == 0
                modal(1)
                absent('Second'); absent('AM/PM')
                a.page.keyboard.press('Escape')
                dialog.wait_for(state='detached')
                assert opener.get_attribute('aria-expanded') == 'false'
                click('Include seconds', 2)
                click('12-hour clock', 2)
                click('Clear button and Delete', 2)
                a.configure('date-typography', True)
                snippet(True, True, True)
                assert '.line_height = 24' in a.page.locator('#snippet').inner_text()
                click('Date and time')
                minute = a.target('Minute', 6)['f']
                assert minute[4] == 28
                assert a.page.evaluate('''([x,y,w,h])=>{
                    const e=cuiGallery.exports, d=new TextDecoder();
                    for(let i=0;i<e.gallery_count();i++){
                        const at=f=>e.gallery_command(i,f);
                        if(at(0)!==2 || at(11)!==18 || e.gallery_command_family(i)!==2 ||
                           at(22)!==2 || at(4)!==24 || at(1)<x-.01 || at(2)<y-.01 ||
                           at(1)+at(3)>x+w+.01 || at(2)+18*1.25>y+h+.01) continue;
                        const label=d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                           e.gallery_command_length(i)));
                        if(label==="30") return true;
                    }
                    return false;
                }''', minute[1:5])
                click('Minute', 6)
                a.page.keyboard.type('4')
                value(20261012, 90400)
                a.page.wait_for_timeout(180)  # Idle repaint preserves one-digit draft.
                a.page.keyboard.type('5')
                value(20261012, 94500)
                click('Second', 6)
                a.page.keyboard.type('5')
                value(20261012, 94505)
                a.page.wait_for_timeout(180)
                a.page.keyboard.type('9')
                value(20261012, 94559)
                click('AM/PM', 6)
                a.page.keyboard.type('p')
                value(20261012, 214559)
                changes(5)
                a.page.keyboard.press('Escape')
                a.configure('date-typography', False)
                a.configure('date-display-pattern', 2)
                pattern_display('Date and time', 'October 12, 2026 · 09:45:59 PM',
                                'cui_date_time_picker_present_scrollable_v1', '%B %d, %Y · %I:%M:%S %p')
                changes(5)
                a.configure('date-display-pattern', 0)
                click('Date and time')
                click('10/13/2026')
                value(20261013, 214559); modal(1)
                changes(6)
                click('10/13/2026')
                modal(0)
                changes(6)
                a.assert_shows_text('Calendar closed after date confirmation')
                click('Date and time'); click('Launch day')
                value(20261105, 214559); modal(0)
                click('Date and time'); click('Timed review')
                value(20261218, 231530); modal(0)
                changes(8)
                click('Date and time'); click('Timed review')
                value(20261218, 231530); modal(0)
                changes(8)
                a.assert_shows_text('Calendar closed after applying a preset')
                click('Include seconds', 2)
                value(20261218, 231500)
                click('Include seconds', 2)
                value(20261218, 231500)  # Raising precision cannot restore dropped seconds.
                changes(8)
                click('Clear date')
                value(0, 93000); absent('Clear date')
                changes(9)
                click('Date and time'); click('Launch day')
                value(20261105, 93000)
                # Precision truncation and period controls remain opt-in.
                click('Include seconds', 2)
                click('12-hour clock', 2)
                click('Date and time'); absent('Second'); absent('AM/PM')
                a.page.keyboard.press('Escape')
                click('Date + time', 2)
                assert 'cui_date_picker_present_scrollable_v1(' in a.page.locator('#snippet').inner_text()
                a.target('11/05/2026', 1); absent('Include seconds')
                click('Date + time', 2)
                value(20261105, 93000)
                changes(0)
                a.configure('date-locale', 3)
                snippet(False, False, True, 'FR')
                click('Date and time'); click('06/11/2026')
                value(20261106, 93000); modal(1)
                changes(1)
                click('06/11/2026'); modal(0)
                click('Date and time')
                a.configure('disabled', True)
                modal(0); absent('Minute'); absent('Launch day')
                assert a.target('Date and time', 1)['f'][5] == 1
                click('Date and time'); value(20261106, 93000); modal(0)
                changes(1)
                a.configure('disabled', False)
                click('Date and time'); click('Minute', 6)
                a.page.keyboard.press('Delete')
                value(0, 93000); modal(0); absent('Clear date')
                changes(2)
                # Date-only actions retain their opt-in selection when returning from time mode.
                click('Date + time', 2)
                click('Date-only actions', 2)
                a.configure('date-display-pattern', 1)
                click('Date'); click('Review day')
                value(20261218, 93000)
                pattern_display('Date', '18 déc. 2026', 'cui_date_picker_actions_present_scrollable_v1', '%d %b %Y')
                assert 'Date changes: 1' in a.texts()
                a.configure('date-display-pattern', 0)
                click('Date + time', 2)
                value(20261218, 93000)
                click('Date and time'); click('Launch day')
                value(20261105, 93000)
                click('Date + time', 2)
                assert 'cui_date_picker_actions_present_scrollable_v1(' in a.page.locator('#snippet').inner_text()
                a.target('05/11/2026', 1); absent('Include seconds')
                click('Date + time', 2); click('Date and time'); modal(1)
                a.route('Button'); modal(0)
                a.route('DatePicker'); modal(0)
                value(20261105, 93000)

                a.page.set_viewport_size({'width': a.page.viewport_size['width'], 'height': 490})
                a.page.wait_for_function('document.querySelector("canvas").clientHeight < 360')
                click('Date and time')
                modal(1)
                owner = a.target('Scrollable content', predicate=lambda s: s['f'][21] > 40)
                before = owner['f'][19]
                if touch:
                    a.scroll('DatePicker')
                    assert a.value(owner, 19) > before
                    for _ in range(5):
                        current = a.target('Scrollable content')
                        if current['f'][19] >= current['f'][21] - .1:
                            break
                        a.drag(current, 0, -56, .5, .7)
                else:
                    point = a.point(owner)
                    a.page.mouse.move(point['x'], point['y'])
                    a.page.mouse.wheel(0, 500)
                    a.page.wait_for_timeout(100)
                    assert a.value(owner, 19) > before
                body = a.target('Scrollable content')['f']
                review = a.target('Timed review', 1)['f']
                assert body[2] <= review[2] and review[2] + review[4] <= body[2] + body[4] + 1
                value(20261105, 93000)
                click('Timed review')
                value(20261218, 231500)
                modal(0)
                assert a.page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
                assert not a.errors, a.errors
                a.page.close()
                print(f'PASS: DateTime segments, confirmation, presets, short popup scrolling, localized patterns and copied C11 usage; touch={touch}', flush=True)
            browser.close()
    finally:
        if server:
            server.shutdown()
            server.server_close()


if __name__ == '__main__':
    main()
