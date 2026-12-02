#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual DatePicker month menu, neighboring dates and localized date and range entry."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_calendar_presentation_gallery import calendar_day_type
from test_questionnaire_progress_gallery import compile_usage
from test_touch_components import Audit


def wait_semantic(audit, target, field):
    audit.page.wait_for_function("""([id, field]) => {
        const e = cuiGallery.exports;
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (String(e.gallery_semantic_id(i)) === id)
                return e.gallery_semantic(i, field) > 0;
        }
        return false;
    }""", arg=[target['id'], field])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--url', help='Optional published gallery base URL')
    parser.add_argument('--chromium')
    args = parser.parse_args()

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
            for mobile in (False, True):
                a = Audit(browser, url)
                if mobile:
                    a.page.set_viewport_size({'width': 390, 'height': 844})
                a.route('DatePicker')
                a.configure('date-locale', 0)
                a.configure('design-size', 1)
                a.configure('date-appearance', 1)
                trigger = a.target('10/12/2026', 1)
                assert trigger['f'][4] == 20
                usage = a.page.locator('#snippet').inner_text()
                assert 'cui_date_picker_present_scrollable_v1(' in usage
                assert '.design_size = CUI_DESIGN_XS' in usage and '.minimal = true' in usage
                compile_usage(usage)

                def click(name, role=1, predicate=None):
                    target = a.target(name, role, predicate)
                    if mobile:
                        a.tap(target)
                    else:
                        point = a.point(target)
                        a.page.mouse.click(point['x'], point['y'])
                        a.page.wait_for_timeout(80)

                click('10/12/2026')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                a.assert_shows_text('Calendar opened')
                a.configure('date-typography', True)
                assert calendar_day_type(a.page, '12', 2)['weight'] == 2
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                compile_usage(a.page.locator('#snippet').inner_text())
                a.configure('date-typography', False)
                calendar_day_type(a.page, '12', 0)
                click('Choose month')
                click('February')
                assert a.page.evaluate('cuiGallery.exports.gallery_date_value()') == 20261012
                a.configure('design-size', 5)
                assert a.target('10/12/2026', 1)['f'][4] == 40
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                # Trailing dates are real targets, including the next month's first day.
                click('03/01/2026')
                a.page.wait_for_function('cuiGallery.exports.gallery_date_value()===20260301')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                assert '03/01/2026' in a.texts()
                a.assert_shows_text('Calendar closed after date confirmation')
                trigger_id = a.target('03/01/2026', 1)['id']
                click('03/01/2026')
                click('03/01/2026', predicate=lambda target: target['id'] != trigger_id)
                assert a.page.evaluate('cuiGallery.exports.gallery_date_value()') == 20260301
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                a.assert_shows_text('Calendar closed after date confirmation')
                click('03/01/2026')
                click('Choose month')
                a.target('February', 1)
                frame = a.page.evaluate("""() => {
                    const frame = cuiGallery.frame;
                    for (const flags of [{repeat: true}, {isComposing: true}])
                        document.querySelector('canvas').dispatchEvent(new KeyboardEvent('keydown', {
                            key: 'Escape', code: 'Escape', bubbles: true, cancelable: true, ...flags
                        }));
                    return frame;
                }""")
                a.page.wait_for_function("frame => cuiGallery.frame > frame", arg=frame)
                a.target('February', 1)
                month_toggle = a.target('Choose month', 1)
                a.page.keyboard.press('Escape')
                wait_semantic(a, month_toggle, 7)
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                a.page.keyboard.press('Escape')
                a.page.wait_for_function('cuiGallery.exports.gallery_modal() === 0')
                a.assert_shows_text('Calendar dismissed with Escape')
                a.page.locator('#disabled').check()
                click('03/01/2026')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0

                a.page.locator('#disabled').uncheck()
                a.configure('date-locale', 4)
                click('Type a date', 2)
                a.page.wait_for_function('cuiGallery.exports.gallery_control_stats(24)===1')
                assert 'cui_date_entry(' in a.page.locator('#snippet').inner_text()
                large_height = a.target('Date text', 6)['f'][4]
                a.configure('design-size', 1)
                assert 0 < a.target('Date text', 6)['f'][4] < large_height
                assert a.page.locator('#snippet').inner_text().count('CUI_DESIGN_XS') == 2
                compile_usage(a.page.locator('#snippet').inner_text())
                click('Date text', 6)

                def type_date(value):
                    a.page.keyboard.press('Control+a')
                    a.page.keyboard.insert_text(value)
                    a.page.keyboard.press('Enter')
                    a.page.wait_for_timeout(80)

                type_date('30.02.1980')
                assert a.target('Date text', 6)['f'][28] == 1
                assert a.page.evaluate('cuiGallery.exports.gallery_date_value()') == 20260301
                type_date('29.02.1980')
                a.page.wait_for_function('cuiGallery.exports.gallery_date_value()===19800229')
                assert a.target('Date text', 6)['f'][28] == 0
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                click('29.02.1980')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                click('28.02.1980')
                a.page.wait_for_function('cuiGallery.exports.gallery_date_value()===19800228')
                def wait_entry_value(name, value):
                    a.page.wait_for_function('''([expectedName, value]) => {
                        const e=cuiGallery.exports, d=new TextDecoder();
                        for(let i=0;i<e.gallery_semantic_count();i++){
                            if(e.gallery_semantic(i,0)!==6)continue;
                            const name=d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)));
                            if(name===expectedName)return value===d.decode(new Uint8Array(e.memory.buffer,
                                e.gallery_semantic_text_value(i),e.gallery_semantic_text_value_length(i)));
                        }
                        return false;
                    }''', arg=[name, value])

                def wait_range(start, end):
                    a.page.wait_for_function('''([start, end]) => {
                        const e=cuiGallery.exports;
                        return e.gallery_control_stats(26)===start && e.gallery_control_stats(27)===end;
                    }''', arg=[start, end])

                wait_entry_value('Date text', '28.02.1980')
                click('Date range', 2)
                a.page.wait_for_function('cuiGallery.exports.gallery_control_stats(25)===1')
                wait_range(20261012, 20261018)
                wait_entry_value('Date range text', '12.10.2026 .. 18.10.2026')
                usage = a.page.locator('#snippet').inner_text()
                assert 'cui_date_range_entry(' in usage and '.range = true' in usage
                compile_usage(usage)
                click('Date range text', 6)
                type_date('29.02.1980 .. 18.02.1980')
                assert a.target('Date range text', 6)['f'][28] == 1
                wait_range(20261012, 20261018)
                type_date('18.02.1980 .. 29.02.1980')
                wait_range(19800218, 19800229)
                assert a.target('Date range text', 6)['f'][28] == 0

                click('18.02.1980 / 29.02.1980')
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 1
                click('21.02.1980')
                wait_range(19800221, 0)
                wait_entry_value('Date range text', '21.02.1980')
                click('25.02.1980')
                wait_range(19800221, 19800225)
                assert a.page.evaluate('cuiGallery.exports.gallery_modal()') == 0
                wait_entry_value('Date range text', '21.02.1980 .. 25.02.1980')
                click('Date range', 2)
                a.page.wait_for_function('cuiGallery.exports.gallery_control_stats(25)===0')
                wait_entry_value('Date text', '28.02.1980')
                a.page.set_viewport_size({'width': a.page.viewport_size['width'], 'height': 410})
                a.page.wait_for_function('document.querySelector("canvas").clientHeight < 260')
                click('28.02.1980')
                viewport = a.target('Scrollable content', predicate=lambda s: s['f'][21] > 40)
                # Wait for the reveal that follows the first layout of the popup.
                wait_semantic(a, viewport, 19)
                if mobile:
                    for _ in range(6):
                        body = a.target('Scrollable content')
                        if body['f'][19] < .1:
                            break
                        a.drag(body, 0, 52, .5, .25)
                else:
                    point = a.point(viewport)
                    a.page.mouse.move(point['x'], point['y'])
                    a.page.mouse.wheel(0, -500)
                    a.page.wait_for_timeout(100)
                assert a.value(viewport, 19) == 0
                click('02.02.1980')
                a.page.wait_for_function('cuiGallery.exports.gallery_date_value()===19800202')
                wait_entry_value('Date text', '02.02.1980')
                a.configure('date-typography', True)
                click('Date-only actions', 2)
                a.page.wait_for_function('cuiGallery.exports.gallery_control_stats(7)===1')
                usage = a.page.locator('#snippet').inner_text()
                assert 'cui_set_text_defaults_v2' in usage and 'render_date_actions' in usage
                compile_usage(usage)
                click('Date + time', 2)
                a.page.wait_for_function('cuiGallery.exports.gallery_control_stats(9)===1')
                usage = a.page.locator('#snippet').inner_text()
                assert 'cui_set_text_defaults_v2' in usage and 'render_date_time' in usage
                compile_usage(usage)
                assert a.page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
                assert not a.errors, a.errors
                a.page.close()
                print(f'PASS: DatePicker month/day selection, dismissal, typed dates/ranges, short-window scrolling and Calendar sync; touch={mobile}', flush=True)
            browser.close()
    finally:
        if server:
            server.shutdown()
            server.server_close()


if __name__ == '__main__':
    main()
