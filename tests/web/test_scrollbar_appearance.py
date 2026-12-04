#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual WASM bar paint, hidden wheel/touch and bounded auto-hide checks."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit


def check_controls(a):
    expected = any(s['f'][17] and (s['f'][20] > 0 or s['f'][21] > 0) for s in a.snapshot())
    for control in ('scrollbar-policy', 'scrollbar-width', 'scrollbar-radius', 'scrollbar-track-control'):
        assert a.page.locator('#' + control).is_visible() == expected, f'{control}: visibility must follow actual scrollable overflow'


def bars(a):
    return [s for s in a.snapshot() if s['name'] in ('Vertical scroll', 'Horizontal scroll', 'Tab scrollbar')]


def check_fitted_width(a):
    a.route('Scrollable')
    wide = a.target('Scrollable content', 9)['f'][3]
    viewport = a.page.viewport_size
    a.page.set_viewport_size({'width': 390, 'height': viewport['height']})
    a.page.wait_for_function('''wide => {
        const e = cuiGallery.exports, width = document.querySelector('#preview').clientWidth - 48;
        if (width >= wide) return false;
        let owner, bar;
        for (let i = 0; i < e.gallery_semantic_count(); ++i) {
            const field = n => e.gallery_semantic(i, n);
            if (field(0) === 9 && field(17)) owner = [field(1), field(3)];
            if (field(0) === 32 && field(4) > field(3)) bar = [field(1), field(3)];
        }
        return owner && bar && Math.abs(owner[1] - width) < .1 &&
            Math.abs(bar[0] + bar[1] - owner[0] - owner[1]) < .1;
    }''', arg=wide)
    a.page.set_viewport_size(viewport)


def check_accessible_scrollbar(a):
    a.route('Scrollable')
    a.configure('scrollbar-policy', 1)
    bar = a.page.locator('#accessible [role=scrollbar][aria-label="Vertical scroll"]')
    assert bar.get_attribute('aria-valuemin') == '0'
    maximum = bar.get_attribute('aria-valuemax')
    assert float(maximum) > 0
    bar.press('End')
    a.page.wait_for_function('''max => document.querySelector(
        '#accessible [role=scrollbar][aria-label="Vertical scroll"]'
    )?.getAttribute('aria-valuenow') === max''', arg=maximum)
    assert a.value(a.target('Scrollable content', 9), 19) == float(maximum)
    bar.press('Home')
    a.page.wait_for_function('''() => document.querySelector(
        '#accessible [role=scrollbar][aria-label="Vertical scroll"]'
    )?.getAttribute('aria-valuenow') === '0' ''')


def check_wheel_batch_at_boundary(a):
    a.route('Scrollable')
    a.configure('scrollbar-policy', 2)
    owner = a.target('Scrollable content', 9)
    maximum = owner['f'][21]
    assert maximum > 50 and owner['f'][19] == 0
    point = a.point(owner)

    for deltas, offset in [([maximum - 20], maximum - 20), ([30, 10, -25], maximum - 25)]:
        before = a.page.evaluate('''({point, deltas}) => {
            const canvas = document.querySelector('#preview');
            const before = cuiGallery.frame;
            for (const deltaY of deltas) {
                const event = new WheelEvent('wheel', {clientX: point.x, clientY: point.y,
                    deltaY, deltaMode: WheelEvent.DOM_DELTA_PIXEL, cancelable: true});
                if (canvas.dispatchEvent(event)) throw new Error('Preview did not admit wheel');
            }
            if (cuiGallery.frame !== before) throw new Error('Wheel batch was split');
            return before;
        }''', {'point': point, 'deltas': deltas})
        a.page.wait_for_function('before => cuiGallery.frame > before', arg=before)
        assert a.value(owner, 19) == offset
    a.configure('scrollbar-policy', 0)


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
        with sync_playwright() as playwright:
            options = {'headless': True}
            if args.chromium:
                options['executable_path'] = args.chromium
            browser = playwright.chromium.launch(**options)
            a = Audit(browser, f'http://127.0.0.1:{server.server_port}')
            check_fitted_width(a)
            check_accessible_scrollbar(a)
            check_wheel_batch_at_boundary(a)
            for family in ('Button', 'Checkbox', 'Avatar', 'Alert', 'Pagination', 'Message', 'Toolbar'):
                a.route(family)
                check_controls(a)
                assert not a.page.locator('#scrollbar-policy').is_visible(), family
            families = a.page.evaluate("async()=> (await (await fetch('catalog.json')).json()).components.map(c=>c.name)")
            assert len(families) == 78
            for family in families:
                a.route(family)
                check_controls(a)
            print('PASS: all 78 demos expose controls only for actual scrollable overflow', flush=True)
            a.configure('scrollbar-policy', 1)
            a.configure('scrollbar-width', 16)
            a.configure('scrollbar-radius', 6)
            a.configure('scrollbar-track', False)
            for family in ('Scrollable', 'VirtualList', 'DataTable', 'MessageScroller', 'Sidebar', 'Attachment'):
                a.route(family)
                a.page.wait_for_timeout(120)
                check_controls(a)
                visible = bars(a)
                assert visible, f'{family}: missing visible overflow bar'
                assert any(abs(min(s['f'][3], s['f'][4])-16) < .1 for s in visible), f'{family}: width ignored'
                a.configure('scrollbar-policy', 2)
                assert not bars(a), f'{family}: hidden bar remains interactive'
                check_controls(a)
                owners = [s for s in a.snapshot() if s['f'][17] and (s['f'][20] > 0 or s['f'][21] > 0)]
                assert owners, f'{family}: hiding lost scroll owner'
                a.configure('scrollbar-policy', 1)
                print(f'PASS: {family}: visible width + hidden semantics/owner', flush=True)
            a.route('Menu')
            assert not bars(a), 'Closed menu exposed a scrollbar'
            a.tap(a.target('Actions', 1))
            menu = a.target('Actions', 15)
            bar = a.target('Vertical scroll')
            check_controls(a)
            start = a.point(bar, .5, .05)
            end = a.point(bar, .5, .985)
            a.page.mouse.move(start['x'], start['y'])
            a.page.mouse.down()
            a.page.mouse.move(end['x'], end['y'])
            a.page.mouse.up()
            a.page.wait_for_function('''()=>{const bar=document.querySelector('#accessible [role=scrollbar]');
                return bar && Number(bar.getAttribute('aria-valuemax'))>0
                    && bar.getAttribute('aria-valuenow')===bar.getAttribute('aria-valuemax');}''')
            a.target('Compact', 25)
            maximum = a.value(menu, 21)
            assert a.value(menu, 19) == maximum == a.value(bar, 8)
            mirror = a.page.locator('#accessible [role=scrollbar]')
            assert float(mirror.get_attribute('aria-valuenow')) == maximum
            assert float(mirror.get_attribute('aria-valuemax')) == maximum
            assert 'Actions invoked: 0' in a.texts()
            a.configure('scrollbar-policy', 2)
            assert not bars(a), 'Hidden menu scrollbar remains interactive'
            a.target('Compact', 25)
            check_controls(a)
            a.page.keyboard.press('Escape')
            a.configure('scrollbar-policy', 1)
            print('PASS: Menu thumb reaches the final command without invoking it', flush=True)
            for family in ('Textarea', 'Editor'):
                a.route(family)
                if family == 'Textarea':
                    a.configure('textarea-rows', 3)
                target = a.target('Project notes' if family == 'Textarea' else 'C code editor', 6)
                a.tap(target)
                a.page.keyboard.press('Control+A')
                a.page.keyboard.insert_text('\n'.join(f'Actual editable fixture line {i}' for i in range(20)))
                a.page.wait_for_timeout(120)
                assert bars(a), f'{family}: no overlay after actual text input'
                check_controls(a)
                a.configure('scrollbar-policy', 2)
                assert not bars(a), f'{family}: hidden editor bar remains'
                a.configure('scrollbar-policy', 1)
                print(f'PASS: {family}: real editable overflow + hidden overlay', flush=True)
            a.route('Tabs')
            check_controls(a)
            assert not a.page.locator('#scrollbar-policy').is_visible()
            for axis in (1, 2):
                a.configure('tabs-mode', axis)
                panel = a.target('Tab viewport')['f']
                bar = a.target('Tab scrollbar')['f']
                if axis == 1:
                    assert abs(bar[1] - panel[1]) < .1 and abs(bar[3] - panel[3]) < .1
                    assert abs(bar[2] + bar[4] - panel[2] - panel[4]) < .1
                else:
                    assert abs(bar[2] - panel[2]) < .1 and abs(bar[4] - panel[4]) < .1
                    assert abs(bar[1] + bar[3] - panel[1] - panel[3]) < .1
                check_controls(a)
                a.configure('scrollbar-policy', 2)
                assert not bars(a), 'Tabs: hidden bar remains'
                a.configure('scrollbar-policy', 1)
            a.route('Carousel')
            a.configure('carousel-loop', False)
            assert bars(a), 'Finite carousel: missing bar'
            a.configure('carousel-loop', True)
            assert not bars(a), 'Infinite carousel: fabricated finite bar'
            check_controls(a)
            a.route('TextView')
            check_controls(a)
            a.configure('text-view-scroll', True)
            check_controls(a)
            assert bars(a), 'TextView: missing body bar'
            a.configure('scrollbar-policy', 2)
            assert not bars(a), 'TextView: hidden bar remains'
            a.configure('scrollbar-policy', 1)
            for theme in (0, 1):
                a.configure('theme', theme)
                a.route('Scrollable')
                assert bars(a), 'Light/dark policy lost bars'
            a.route('Scrollable')
            a.configure('scrollbar-policy', 2)
            owner = next(s for s in a.snapshot() if s['f'][17] and s['f'][21] > 0)
            assert not bars(a)
            a.page.locator('#preview').focus()
            semantic_flag = '''([id, field, minimum]) => {
                const e = cuiGallery.exports;
                for (let i = 0; i < e.gallery_semantic_count(); ++i)
                    if (String(e.gallery_semantic_id(i)) === id)
                        return e.gallery_semantic(i, field) >= minimum;
                return false;
            }'''
            a.page.keyboard.press('Tab')
            a.page.wait_for_function(semantic_flag, arg=[owner['id'], 7, 1])
            a.page.keyboard.press('Home')
            a.page.wait_for_function('''id => {
                const e = cuiGallery.exports;
                for (let i = 0; i < e.gallery_semantic_count(); ++i)
                    if (String(e.gallery_semantic_id(i)) === id)
                        return e.gallery_semantic(i, 19) === 0;
                return false;
            }''', arg=owner['id'])
            a.page.keyboard.press('PageDown')
            a.page.wait_for_function(semantic_flag, arg=[owner['id'], 19, owner['f'][4]])
            assert a.value(owner, 7) and not bars(a)
            point = a.point(owner, .3, .3)
            before = a.value(owner, 19)
            a.page.mouse.move(point['x'], point['y'])
            a.page.mouse.wheel(0, 70)
            a.page.wait_for_timeout(100)
            assert a.value(owner, 19) > before, 'Hidden bars prevented wheel scrolling'
            before = a.value(owner, 19)
            a.dispatch('touchStart', [point])
            a.dispatch('touchMove', [{**point, 'y': point['y']-35}])
            a.dispatch('touchEnd', [])
            assert a.value(owner, 19) > before, 'Hidden bars prevented touch panning'
            a.configure('scrollbar-policy', 3)
            assert bars(a), 'Auto-hide lost a keyboard-focused pane'
            a.page.locator('#scrollbar-policy').focus()
            a.page.mouse.move(0, 0)
            a.page.wait_for_timeout(1300)
            assert not bars(a), 'Auto-hide retained interactive bars after idle'
            assert not a.page.evaluate('cuiGallery.exports.gallery_redraw()'), 'Auto-hide requests frames forever'
            a.configure('scrollbar-policy', 1)
            scrollbar = a.page.locator('#accessible [role=scrollbar][aria-label="Vertical scroll"]')
            scrollbar.press('Home')
            a.page.wait_for_function('''() => document.querySelector(
                '#accessible [role=scrollbar][aria-label="Vertical scroll"]'
            )?.getAttribute('aria-valuenow') === '0' ''')
            target = a.target('Vertical scroll')
            point = a.point(target, .5, 4 / target['f'][4])
            a.page.mouse.move(point['x'], point['y'])
            a.page.mouse.down()
            a.configure('scrollbar-policy', 3)
            a.page.wait_for_timeout(1300)
            assert bars(a), 'Captured bar disappeared'
            a.page.mouse.move(point['x'], point['y'] + 48)
            a.page.wait_for_function(semantic_flag, arg=[owner['id'], 19, 1])
            a.page.mouse.up()
            a.page.mouse.move(0, 0)
            assert bars(a), 'Released scrollbar lost its focus visibility'
            a.page.locator('#scrollbar-policy').focus()
            a.page.wait_for_timeout(1300)
            assert not bars(a), 'Scrollbar never hid after release and blur'
            assert not a.errors, a.errors
            browser.close()
    finally:
        server.shutdown()
    print('PASS: hidden wheel/touch and bounded idle/capture behavior')


if __name__ == '__main__':
    main()
