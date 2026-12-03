#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Modal navigation, Root surfaces and responsive notifications in WASM."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading

from playwright.sync_api import expect, sync_playwright

from test_touch_components import Audit


def assert_modal_navigation(audit):
    page = audit.page
    mirror = page.locator('#accessible')
    audit.route('Dialog')
    opener = mirror.get_by_role('button', name='Edit preferences', exact=True)
    parent = mirror.get_by_role('dialog', name='Notification preferences', exact=True)
    child = mirror.get_by_role('dialog', name='Advanced preferences', exact=True)
    nested_opener = parent.get_by_role('button', name='Advanced preferences', exact=True)

    audit.tap(audit.target('Edit preferences', 1))
    expect(parent).to_have_attribute('aria-modal', 'true')
    expect(opener).to_have_count(0)
    audit.tap(audit.target('Advanced preferences', 1))
    expect(child).to_have_attribute('aria-modal', 'true')
    expect(parent).to_have_count(0)
    assert page.locator('#accessible > [role=dialog]').count() == 1
    snapshot = mirror.aria_snapshot()
    assert 'checkbox "Preview releases"' in snapshot
    assert 'Notification preferences' not in snapshot
    assert 'Edit preferences' not in snapshot

    visited = set()
    for _ in range(4):
        frame = page.evaluate('cuiGallery.frame')
        page.keyboard.press('Tab')
        page.wait_for_function('(frame)=>cuiGallery.frame>frame', arg=frame)
        focused = [node['name'] for node in audit.snapshot() if node['f'][7]]
        assert len(focused) == 1
        visited.update(focused)
    assert visited == {'Close', 'Preview releases'}
    page.keyboard.press('Escape')
    expect(child).to_have_count(0)
    expect(parent).to_have_attribute('aria-modal', 'true')
    expect(nested_opener).to_have_count(1)
    assert audit.target('Advanced preferences', 1)['f'][7]
    page.keyboard.press('Escape')
    expect(opener).to_have_count(1)
    assert audit.target('Edit preferences', 1)['f'][7]

    audit.route('AlertDialog')
    audit.tap(audit.target('Delete workspace', 1))
    alert = mirror.get_by_role('alertdialog', name='Delete workspace?', exact=True)
    expect(alert).to_have_attribute('aria-modal', 'true')
    expect(alert.get_by_role('button', name='Keep workspace')).to_have_count(1)
    expect(mirror.get_by_role('button', name='Delete workspace', exact=True)).to_have_count(0)
    audit.tap(audit.target('Keep workspace', 1))
    expect(alert).to_have_count(0)
    assert audit.target('Delete workspace', 1)['f'][7]


def assert_notice_geometry(audit):
    canvas = audit.page.locator('canvas').bounding_box()
    close = audit.target('Close', 1)
    action = audit.target('Review', 1)
    for target in (close, action):
        x, y, width, height = target['f'][1:5]
        assert width > 0 and height > 0, target
        assert x >= 0 and y >= 0, target
        assert x + width <= canvas['width'] + 1, (target, canvas)
        assert y + height <= canvas['height'] + 1, (target, canvas)
    x, y, width, height = close['f'][1:5]
    action_x, action_y, action_width, action_height = action['f'][1:5]
    assert (
        x + width <= action_x or action_x + action_width <= x
        or y + height <= action_y or action_y + action_height <= y
    ), (close, action)
    text = ' '.join(' '.join(audit.texts()).split())
    assert 'with your team.' in text, text
    return close, action


def assert_scoped_notification(audit):
    audit.route('Notification')
    page = audit.page
    page.locator('#notification-autohide').uncheck()
    audit.tap(audit.target('Add notification', 1))
    stats = 'cuiGallery.exports.gallery_notification_stats'
    page.wait_for_function(f'{stats}(0)===1')
    assert_notice_geometry(audit)
    audit.configure('notification-typography', True)
    styled = page.evaluate('''() => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        const styled = [];
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (e.gallery_command(i, 0) !== 2) continue;
            styled.push([decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), e.gallery_command_length(i))),
                e.gallery_command(i, 11), e.gallery_command_family(i)]);
        }
        return styled;
    }''')
    copy = ' '.join(' '.join(text for text, size, face in styled
                             if (size, face) == (20, 2)).split())
    assert copy.startswith('Workspace update 1 Your workspace tasks'), styled
    close, action = assert_notice_geometry(audit)
    audit.tap(action)
    page.wait_for_function(f'{stats}(2)===1')
    audit.tap(close)
    page.wait_for_function(f'{stats}(0)===0')


def assert_notification_resize(audit):
    page = audit.page
    page.emulate_media(reduced_motion='no-preference')
    page.wait_for_function('!cuiGallery.renderedReducedMotion')
    audit.tap(audit.target('Add notification', 1))
    page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===1')
    page.wait_for_function('cuiGallery.exports.gallery_next_wake()===0')
    for width in (245, 330, 260):
        x, card_width, canvas_width = page.evaluate('''(width) => {
            const canvas = document.querySelector('canvas'), e = cuiGallery.exports;
            canvas.style.width = `${width}px`;
            cuiGallery.render();
            return [e.gallery_notification_entry(0, 2),
                    e.gallery_notification_entry(0, 4), canvas.clientWidth];
        }''', width)
        assert canvas_width == width, (width, canvas_width)
        assert abs(card_width - (width - 32)) < 1, (width, card_width)
        assert 0 <= x and x + card_width <= width + 1, (width, x, card_width)
        assert_notice_geometry(audit)
    page.evaluate('''() => {
        document.querySelector('canvas').style.removeProperty('width');
        cuiGallery.render();
    }''')
    close, _ = assert_notice_geometry(audit)
    audit.tap(close)
    page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===0')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_):
            pass

    handler = partial(Handler, directory=str(args.directory.resolve()))
    server = ThreadingHTTPServer(('127.0.0.1', 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True, executable_path=args.chromium)
            for width in (1280, 390):
                audit = Audit(browser, f'http://127.0.0.1:{server.server_port}')
                page = audit.page
                page.set_viewport_size({'width': width, 'height': 900})
                audit.route('Root View')
                assert page.evaluate('cuiGallery.exports.gallery_root_stats(0)') == 1
                assert all(
                    page.evaluate('(f)=>cuiGallery.exports.gallery_root_stats(f)', f) > 0
                    for f in (1, 2, 3, 4)
                )
                mirror = page.locator('#accessible')
                open_dialog = mirror.get_by_role('button', name='Open root dialog', exact=True)
                notify = mirror.get_by_role('button', name='Notify workspace', exact=True)
                old_opener = open_dialog.element_handle()
                audit.tap(audit.target('Open root dialog', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(8)===1')
                expect(mirror.get_by_role('dialog', name='Root dialog')).to_have_attribute(
                    'aria-modal', 'true')
                expect(open_dialog).to_have_count(0)
                expect(notify).to_have_count(0)
                assert not old_opener.evaluate('(element)=>element.isConnected')
                assert page.evaluate('cuiGallery.exports.gallery_root_stats(5)') > 0
                applied = audit.target('Apply root dialog', 1)
                option = audit.target('Enable plugin option')
                assert applied['f'][2] > option['f'][2], (applied, option)
                canvas = page.locator('canvas').bounding_box()
                panel_width = page.evaluate('cuiGallery.exports.gallery_root_stats(12)')
                assert 0 < panel_width <= min(420, canvas['width'] - 31), (panel_width, canvas)
                audit.tap(option)
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(11)===1')
                audit.tap(audit.target('Apply root dialog', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(8)===0')
                expect(open_dialog).to_have_count(1)
                expect(notify).to_have_count(1)
                assert 'cui_root_dialog_open_composed_v1' in page.locator('#snippet').text_content()
                # CDP touch never introduces mouse hover: Close must already exist.
                audit.tap(audit.target('Notify workspace', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(7)===1')
                assert_notice_geometry(audit)
                # The host must consume returned deadlines until entrance motion settles.
                page.wait_for_function('cuiGallery.exports.gallery_next_wake()===0')
                _, action = assert_notice_geometry(audit)
                audit.tap(action)
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(10)===1')
                # A nonmodal Sheet keeps the notice and the workspace interactive.
                audit.tap(audit.target('Open root sheet', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(9)===1')
                assert 'cui_root_sheet_open_composed_v2' in page.locator('#snippet').text_content()
                panel = audit.target('Root sheet')
                assert page.get_by_role('dialog', name='Root sheet', exact=True).get_attribute(
                    'aria-modal') == 'false'
                expect(notify).to_have_count(1)
                guides = audit.target('Show layout guides')
                footer = audit.target('Close root sheet', 1)
                assert guides['f'][2] + guides['f'][4] <= footer['f'][2]
                action = audit.target('Review', 1)
                assert action['f'][2] + action['f'][4] <= panel['f'][2], (action, panel)
                audit.tap(guides)
                page.wait_for_function(
                    '''document.querySelector('#accessible [aria-label="Show layout guides"]')
                    ?.getAttribute('aria-checked')==='true' ''')
                audit.tap(action)
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(10)===2')
                audit.tap(audit.target('Open activity sheet', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(13)===1')
                assert page.get_by_role('dialog', name='Root sheet', exact=True).count() == 0
                activity = audit.target('Activity sheet')
                assert page.get_by_role('dialog', name='Activity sheet', exact=True).get_attribute(
                    'aria-modal') == 'false'
                assert activity['f'][2] > panel['f'][2]
                action = audit.target('Review', 1)
                assert action['f'][2] + action['f'][4] <= activity['f'][2], (action, activity)
                audit.tap(audit.target('Show activity details'))
                page.wait_for_function(
                    """document.querySelector('#accessible [aria-label="Show activity details"]')
                    ?.getAttribute('aria-checked')==='true' """)
                audit.tap(audit.target('Return to workspace', 1))
                page.wait_for_function(
                    'cuiGallery.exports.gallery_root_stats(13)===0&&'
                    'cuiGallery.exports.gallery_root_stats(9)===1')
                assert audit.target('Show layout guides')['f'][6] == 1
                audit.tap(audit.target('Close root sheet', 1))
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(9)===0')
                assert audit.target('Open root sheet', 1)['f'][7] == 1
                assert 'Layout guides on' in audit.texts()
                assert 'cui_root_sheet_replace_composed_v2' in page.locator('#snippet').text_content()

                close, _ = assert_notice_geometry(audit)
                audit.tap(close)
                page.wait_for_function('cuiGallery.exports.gallery_root_stats(7)===0')
                assert 'Workspace update reviewed' in audit.texts()
                assert 'cui_root_render_with_options' in page.locator('#snippet').text_content()
                assert_scoped_notification(audit)
                if width == 1280:
                    assert_notification_resize(audit)
                    assert_modal_navigation(audit)
                assert not audit.errors, audit.errors
                page.close()
                print(f'PASS: Root surfaces and scoped Notification touch at {width}px', flush=True)
            browser.close()
    finally:
        server.shutdown()


if __name__ == '__main__':
    main()
