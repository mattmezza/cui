#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Exercise per-family guides, bitmap effects and composed app in real Chromium."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright


def text_view_typography(page):
    page.evaluate('location.hash="TextView"')
    page.wait_for_function('cuiGallery.renderedComponent==="TextView"')
    matches_type = '''([fragment, family, size, mono]) => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        for (let i = 0; i < e.gallery_count(); ++i) {
            const length = e.gallery_command_length(i);
            if (!length) continue;
            const text = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), length));
            if (text.startsWith(fragment) && e.gallery_command_family(i) === family &&
                (size === null || e.gallery_command(i, 11) === size) &&
                e.gallery_command(i, 24) === mono) return true;
        }
        return false;
    }'''
    toggle = page.locator('#text-view-reading-type')
    page.wait_for_function(matches_type, arg=['Project notes', 0, None, 0])
    page.wait_for_function(matches_type, arg=['cui_text_view(', 0, None, 1])
    toggle.check()
    page.wait_for_function(matches_type, arg=['Project notes', 2, 36, 0])
    page.wait_for_function(matches_type, arg=['A ', 2, 18, 0])
    page.wait_for_function(matches_type, arg=['cui_text_view(', 5, None, 1])
    page.wait_for_function(matches_type, arg=['inline code', 5, None, 1])
    assert page.evaluate('''() => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        const ctx = document.createElement('canvas').getContext('2d');
        const baselines = new Map();
        for (let i = 0; i < e.gallery_count(); ++i) {
            const length = e.gallery_command_length(i);
            if (!length || e.gallery_command(i, 0) !== 2) continue;
            const text = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), length)).trim();
            if (!['and', 'inline code', '1.', 'First task'].includes(text)) continue;
            const size = e.gallery_command(i, 11);
            const family = e.gallery_command_family(i);
            ctx.font = family === 5 ? `${size}px "Geist Mono"`
                                    : `${size}px Georgia, "Times New Roman", serif`;
            const {fontBoundingBoxAscent: ascent, fontBoundingBoxDescent: descent} =
                ctx.measureText('');
            baselines.set(text, e.gallery_command(i, 2) + (1.25 * size - ascent - descent) / 2 + ascent);
        }
        return baselines.size === 4 &&
            Math.abs(baselines.get('and') - baselines.get('inline code')) < .05 &&
            Math.abs(baselines.get('1.') - baselines.get('First task')) < .05;
    }''')
    assert page.evaluate("""() => [...document.fonts].some(
        face => face.family.replaceAll('"', '') === 'Geist Mono' && face.status === 'loaded')
    """)
    snippet = page.locator('#snippet').inner_text()
    assert 'void reading_pane(' in snippet and 'cui_set_text_defaults_v2' in snippet
    assert 'cui_text_view_with_code_family_v1' in snippet and 'uint32_t code_family' in snippet
    page.locator('#copy-snippet').click()
    page.wait_for_function('async (text) => (await navigator.clipboard.readText()) === text',
                           arg=snippet)
    heading_bounds = '''() => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        for (let i = 0; i < e.gallery_count(); ++i) {
            const ptr = e.gallery_command_text(i), length = e.gallery_command_length(i);
            if (!length) continue;
            if (decode.decode(new Uint8Array(e.memory.buffer, ptr, length)) === 'Project notes')
                return [1, 2, 3, 4].map(field => e.gallery_command(i, field));
        }
        return null;
    }'''
    x, y, w, h = page.evaluate(heading_bounds)
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    viewport = canvas.bounding_box()
    page.mouse.dblclick(viewport['x'] + x + w * .18, viewport['y'] + y + h * .5)
    page.wait_for_function('''() => {
        const e = cuiGallery.exports;
        return Math.min(e.gallery_text_view_stats(2), e.gallery_text_view_stats(3)) === 0 &&
            Math.max(e.gallery_text_view_stats(2), e.gallery_text_view_stats(3)) === 7;
    }''')
    assert page.evaluate(heading_bounds) == [x, y, w, h]
    page.evaluate('''() => {
        const canvas = document.querySelector('#preview');
        const runs = () => {
            const e = cuiGallery.exports, decoder = new TextDecoder(), result = new Map();
            for (let i = 0; i < e.gallery_count(); ++i) {
                const length = e.gallery_command_length(i);
                if (!length) continue;
                const text = decoder.decode(new Uint8Array(e.memory.buffer,
                    e.gallery_command_text(i), length));
                result.set(text, [1, 2, 3].map(field => e.gallery_command(i, field)));
            }
            return result;
        };
        const wide = runs();
        const prefix = wide.get('Review the re'), strong = wide.get('structure');
        if (!prefix || !strong || prefix[1] !== strong[1])
            throw Error('Expected the styled word to fit on the wide line');
        return new Promise((resolve, reject) => {
            const observer = new MutationObserver(() => {
                observer.disconnect();
                clearTimeout(timeout);
                const narrow = runs(), first = narrow.get('Review the ');
                const wordStart = narrow.get('re'), wordBody = narrow.get('structure');
                const end = narrow.get('d plan.');
                if (!first || !wordStart || !wordBody || !end ||
                    first[1] >= wordStart[1] || wordStart[1] !== wordBody[1] ||
                    wordStart[1] !== end[1] || first[0] !== wordStart[0])
                    reject(Error('Expected the complete styled word to move on the first resized frame: ' +
                                 JSON.stringify([...narrow.keys()])));
                else resolve();
            });
            const timeout = setTimeout(() => {
                observer.disconnect();
                reject(Error('TextView canvas did not repaint after resize'));
            }, 5000);
            observer.observe(canvas, {attributes: true, attributeFilter: ['width']});
            canvas.style.width = `${48 + Math.ceil(prefix[2] + strong[2] / 2)}px`;
        });
    }''')
    assert sorted(page.evaluate('''() => [2, 3].map(i => cuiGallery.exports.gallery_text_view_stats(i))''')) == [0, 7]
    canvas.evaluate("el => el.style.removeProperty('width')")
    toggle.uncheck()
    page.wait_for_function(matches_type, arg=['Project notes', 0, None, 0])
    page.wait_for_function(matches_type, arg=['cui_text_view(', 0, None, 1])


def text_view_unicode_lines(page):
    format_control = page.locator('#text-view-format')
    format_control.select_option('2')
    page.wait_for_function('''() => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        const names = ['First task', 'Second task', 'Final task'];
        const rows = new Map();
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (e.gallery_command(i, 0) !== 2) continue;
            const text = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), e.gallery_command_length(i)));
            if (names.includes(text)) rows.set(text, [1, 2].map(n => e.gallery_command(i, n)));
        }
        if (rows.size !== names.length) return false;
        const [first, second, final] = names.map(name => rows.get(name));
        return first[0] === second[0] && second[0] === final[0] &&
               first[1] < second[1] && second[1] - first[1] === final[1] - second[1];
    }''')
    format_control.select_option('0')
    page.locator('#accessible [role="link"][aria-label="CUI guide"]').wait_for(state='attached')


def text_view_link_events(page):
    page.evaluate('location.hash="TextView"')
    page.wait_for_function('cuiGallery.renderedComponent==="TextView"')
    link = page.locator('#accessible [role="link"][aria-label="CUI guide"]')
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    rect = canvas.bounding_box()
    point = page.evaluate('''() => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        for (let i = 0; i < e.gallery_semantic_count(); ++i) {
            if (e.gallery_semantic(i, 0) !== 36) continue;
            const name = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (name === "CUI guide") return [e.gallery_semantic(i, 1) + e.gallery_semantic(i, 3)/2,
                                             e.gallery_semantic(i, 2) + e.gallery_semantic(i, 4)/2];
        }
        throw Error("Guide link missing");
    }''')
    x, y = rect['x'] + point[0], rect['y'] + point[1]
    for name, perform in [
        ('Link activated by pointer', lambda: page.mouse.click(x, y)),
        ('Link activated by keyboard', lambda: page.keyboard.press('Enter')),
        ('Secondary link activated', lambda: page.mouse.click(x, y, button='right')),
        ('Link activated by accessibility', lambda: link.evaluate('(node) => node.click()')),
    ]:
        before = page.evaluate('cuiGallery.exports.gallery_text_view_stats(4)')
        perform()
        page.wait_for_function('(count) => cuiGallery.exports.gallery_text_view_stats(4) === count',
                               arg=before + 1)
        page.locator(f'#accessible [role="status"][aria-label="{name}"]').wait_for(state='attached')

    mixed = page.locator('#accessible [role="link"][aria-label="Preview the lake reference"]')
    assert mixed.count() == 1
    image_point = page.evaluate('''() => {
        const e = cuiGallery.exports;
        for (let i = 0; i < e.gallery_count(); ++i)
            if (e.gallery_command(i, 0) === 5 && e.gallery_command(i, 3) === 56 &&
                e.gallery_command(i, 4) === 32)
                return [e.gallery_command(i, 1) + 28, e.gallery_command(i, 2) + 16];
        throw Error('Linked image missing from the draw list');
    }''')
    before = page.evaluate('cuiGallery.exports.gallery_text_view_stats(4)')
    page.mouse.click(rect['x'] + image_point[0], rect['y'] + image_point[1])
    page.wait_for_function('(count) => cuiGallery.exports.gallery_text_view_stats(4) === count',
                           arg=before + 1)
    page.locator('#accessible [role="status"][aria-label="Link activated by pointer"]').wait_for(
        state='attached')


def text_view_bilingual(page):
    page.locator('#text-view-format').select_option('3')
    page.locator('#accessible [role="group"][aria-label^="Studio handoff"]').wait_for(state='attached')
    assert page.locator('#text-tracking').is_hidden()
    assert page.locator('#accessible [role="link"][aria-label="handoff guide"]').count() == 1
    page.locator('#text-view-format').select_option('0')
    page.locator('#accessible [role="group"][aria-label^="Project notes"]').wait_for(state='attached')


def text_view_keyboard_scroll(page):
    page.reload()
    page.wait_for_function('window.cuiGallery?.renderedComponent==="TextView"')
    page.locator('#text-view-scroll').check()
    page.locator('#scrollbar-policy').select_option('2')
    group = page.locator('#accessible [role="group"][aria-label^="Project notes"]')
    semantic_id = group.get_attribute('id').removeprefix('cui-semantic-')
    semantic_flag = '''([id, field, expected]) => {
        const e = cuiGallery.exports;
        for (let i = 0; i < e.gallery_semantic_count(); ++i)
            if (String(e.gallery_semantic_id(i)) === id) return e.gallery_semantic(i, field) === expected;
        return false;
    }'''
    page.wait_for_function(semantic_flag, arg=[semantic_id, 37, 0])
    canvas = page.locator('#preview')
    append_id = page.locator('#accessible button[aria-label="Append update"]').get_attribute('id')
    canvas.focus()
    page.keyboard.press('Tab')
    page.wait_for_function(semantic_flag, arg=[append_id.removeprefix('cui-semantic-'), 7, 1])
    page.keyboard.press('Tab')
    page.wait_for_function(semantic_flag, arg=[semantic_id, 7, 1])
    stats = '() => [2, 3, 6].map(i => cuiGallery.exports.gallery_text_view_stats(i))'
    initial = page.evaluate(stats)
    assert initial[2] == 0
    page.keyboard.press('PageDown')
    page.wait_for_function(f'() => ({stats})()[2] > 0')
    assert page.evaluate(stats)[:2] == initial[:2]
    assert page.evaluate(semantic_flag, [semantic_id, 7, 1])
    page.keyboard.press('Control+Home')
    page.wait_for_function(f'() => ({stats})()[2] === 0')
    assert page.evaluate(stats) == initial

    page.keyboard.press('Control+End')
    page.wait_for_function(f'() => ({stats})()[2] > 0')
    bottom = page.evaluate(stats)[2]
    for wheel_first in (True, False):
        before = page.evaluate('''({id, wheelFirst}) => {
            const canvas = document.querySelector('#preview'), e = cuiGallery.exports;
            const index = Array.from({length: e.gallery_semantic_count()}, (_, i) => i)
                .find(i => String(e.gallery_semantic_id(i)) === id);
            const rect = canvas.getBoundingClientRect();
            const wheel = new WheelEvent('wheel', {clientX: rect.left + e.gallery_semantic(index, 1) + 10,
                clientY: rect.top + e.gallery_semantic(index, 2) + 10, deltaY: -12, cancelable: true});
            const end = new KeyboardEvent('keydown', {key: 'End', ctrlKey: true, cancelable: true});
            const frame = cuiGallery.frame;
            for (const input of wheelFirst ? [wheel, end] : [end, wheel]) {
                if (canvas.dispatchEvent(input)) throw new Error('Preview did not admit ' + input.type);
            }
            if (cuiGallery.frame !== frame) throw new Error('Scroll inputs were split');
            return frame;
        }''', {'id': semantic_id, 'wheelFirst': wheel_first})
        page.wait_for_function('before => cuiGallery.frame > before', arg=before)
        cursor, anchor, offset = page.evaluate(stats)
        assert [cursor, anchor] == initial[:2]
        assert (offset == bottom if wheel_first else 0 < offset < bottom), (offset, bottom)
        assert page.evaluate(semantic_flag, [semantic_id, 7, 1])
    page.keyboard.press('Control+Home')
    page.wait_for_function(f'() => ({stats})()[2] === 0')
    page.locator('#scrollbar-policy').select_option('0')
    page.locator('#text-view-scroll').uncheck()


def text_view_touch_selection(page):
    page.reload()
    page.wait_for_function('window.cuiGallery?.renderedComponent==="TextView"')
    page.locator('#text-view-scroll').check()
    canvas = page.locator('#preview')
    canvas.scroll_into_view_if_needed()
    rect = canvas.bounding_box()
    point = page.evaluate('''() => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (!e.gallery_command_length(i)) continue;
            const text = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), e.gallery_command_length(i)));
            if (text === 'Project notes')
                return [e.gallery_command(i, 1) + 8,
                        e.gallery_command(i, 2) + e.gallery_command(i, 4) * .8];
        }
        throw Error('TextView heading was not drawn');
    }''')
    x, y = rect['x'] + point[0], rect['y'] + point[1]
    stats = '() => [2, 3, 6].map(i => cuiGallery.exports.gallery_text_view_stats(i))'
    page.mouse.dblclick(x, y)
    page.wait_for_function(f'() => {{ const [a, b] = ({stats})(); return a !== b; }}')
    initial = page.evaluate(stats)
    session = page.context.new_cdp_session(page)

    def touch(kind, at_y=None):
        points = [{'x': x, 'y': at_y, 'id': 5}] if at_y is not None else []
        session.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': points})
        page.evaluate('() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)))')

    try:
        touch('touchStart', y)
        assert page.evaluate(stats) == initial
        touch('touchMove', y - 24)
        page.wait_for_function(f'(offset) => ({stats})()[2] > offset', arg=initial[2])
        touch('touchEnd')
        assert page.evaluate(stats)[:2] == initial[:2]

        touch('touchStart', y)
        assert page.evaluate(stats)[:2] == initial[:2]
        touch('touchEnd')
        page.wait_for_function(f'() => {{ const [a, b] = ({stats})(); return a === b; }}')
    finally:
        session.detach()


def text_view_scroll_anchor(page):
    page.locator('#text-view-scroll').check()
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    rect = canvas.bounding_box()
    page.mouse.move(rect['x'] + 100, rect['y'] + 160)
    page.mouse.wheel(0, 100)
    stats = 'i => cuiGallery.exports.gallery_text_view_stats(i)'
    page.wait_for_function(f'() => ({stats})(6) > 0')
    initial = page.evaluate(stats, 6)
    wide = page.viewport_size
    wide_canvas = canvas.evaluate('el => el.width')
    page.set_viewport_size({'width': 410, 'height': wide['height']})
    page.wait_for_function(
        f'width => document.querySelector("#preview").width < width && ({stats})(8) >= 0',
        arg=wide_canvas)
    byte = page.evaluate(stats, 8)
    page.set_viewport_size(wide)
    page.wait_for_function(f'([offset, byte]) => ({stats})(6) === offset && ({stats})(8) === byte',
                           arg=[initial, byte])
    assert canvas.evaluate('el => el.width') == wide_canvas
    typography = page.locator('#text-view-reading-type')
    typography.check()
    page.wait_for_function(f'([offset, byte]) => ({stats})(6) > offset && ({stats})(8) === byte',
                           arg=[initial, byte])
    assert canvas.evaluate('el => el.width') == wide_canvas
    typography.uncheck()
    page.wait_for_function(f'([offset, byte]) => ({stats})(6) === offset && ({stats})(8) === byte',
                           arg=[initial, byte])
    page.locator('#text-view-scroll').uncheck()


def dialog_typography(page):
    measure = '''({title, footer, width}) => {
        if (width) {
            document.querySelector('canvas').style.width = width;
            cuiGallery.render();
        }
        const e = cuiGallery.exports, decoder = new TextDecoder();
        const decode = (pointer, size) => decoder.decode(new Uint8Array(e.memory.buffer, pointer, size));
        function bounds(name, role) {
            for (let i = 0; i < e.gallery_semantic_count(); ++i)
                if (e.gallery_semantic(i, 0) === role &&
                    decode(e.gallery_semantic_name(i), e.gallery_semantic_length(i)) === name)
                    return Array.from({length: 4}, (_, n) => e.gallery_semantic(i, n + 1));
            return null;
        }
        const titleBox = bounds(title, 7), close = bounds('Close', 1);
        const action = bounds(footer, 1), choice = bounds('Product updates', 2);
        const lines = [], choiceLines = [];
        let actionText = null;
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (e.gallery_command(i, 0) !== 2) continue;
            const x = e.gallery_command(i, 1), y = e.gallery_command(i, 2);
            const text = decode(e.gallery_command_text(i), e.gallery_command_length(i)).trim();
            const family = e.gallery_command_family(i), size = e.gallery_command(i, 11);
            if (action && text === footer) {
                actionText = {family, size, x, y, w: e.gallery_command(i, 3),
                              h: e.gallery_command(i, 4)};
            }
            if (choice && y >= choice[1] - .5 && y < choice[1] + choice[3] &&
                x >= choice[0] && x < choice[0] + choice[2]) {
                choiceLines.push({text, family, size, height: e.gallery_command(i, 4)});
            }
            if (!titleBox || y < titleBox[1] - .5 || y >= titleBox[1] + titleBox[3]) continue;
            lines.push({text, family, size, right: x + e.gallery_command(i, 3)});
        }
        return {titleBox, close, action, actionText, lines, choiceLines};
    }'''
    canvas = page.locator('canvas')
    for story, trigger, title, footer in [
        ('Dialog', 'Edit preferences', 'Notification preferences', 'Save changes'),
        ('AlertDialog', 'Delete workspace', 'Delete workspace?', 'Keep workspace'),
    ]:
        page.evaluate('(story) => location.hash = story', story)
        page.wait_for_function('(story) => cuiGallery.renderedComponent === story', arg=story)
        page.locator('#dialog-large-type').check()
        page.locator('#snippet').filter(has_text='cui_set_text_defaults_v2').wait_for(state='attached')
        page.locator('#accessible').get_by_role('button', name=trigger, exact=True).evaluate('(node) => node.click()')
        page.wait_for_function('cuiGallery.exports.gallery_modal() === 1')
        args = {'title': title, 'footer': footer}
        try:
            wide = page.evaluate(measure, args)
            resized = page.evaluate(measure, {**args, 'width': '280px' if story == 'Dialog' else '340px'})
            for sample in (wide, resized):
                assert ' '.join(line['text'] for line in sample['lines']) == title, sample
                assert all(line['family'] == 2 and line['size'] == 21 for line in sample['lines']), sample
                box = sample['titleBox']
                assert sample['action'][1] >= box[1] + box[3], sample
                label = sample['actionText']
                assert label and label['family'] == 2 and label['size'] == 21, sample
                x, y, w, h = sample['action']
                assert label['x'] >= x and label['x'] + label['w'] <= x + w + .5, sample
                # Clay reports the authored line height. The draw origin is centered
                # with the Canvas host's natural advance from measure_styled.
                assert label['h'] == 29, sample
                assert abs(label['y'] + label['size'] * 1.25 / 2 - y - h / 2) < .75, sample
                if sample['close']:
                    assert all(line['right'] <= sample['close'][0] - 7.8 for line in sample['lines']), sample
            if story == 'Dialog':
                assert wide['close'] and resized['close'], resized
                assert len(resized['lines']) > len(wide['lines']), resized
                for sample in (wide, resized):
                    lines = sample['choiceLines']
                    assert ' '.join(line['text'] for line in lines) == 'Product updates', sample
                    assert all(line['family'] == 2 and line['size'] == 21 and line['height'] == 29
                               for line in lines), sample
            else:
                assert wide['close'] is None and resized['close'] is None, resized
            name = 'Close' if story == 'Dialog' else footer
            page.locator('#accessible').get_by_role('button', name=name, exact=True).evaluate('(node) => node.click()')
            page.wait_for_function('cuiGallery.exports.gallery_modal() === 0')
        finally:
            canvas.evaluate('(canvas) => {canvas.style.width=""; cuiGallery.render()}')
            page.locator('#dialog-large-type').uncheck()


def sheet_typography(page):
    page.evaluate('location.hash = "Sheet"')
    page.wait_for_function('cuiGallery.renderedComponent === "Sheet"')
    page.emulate_media(reduced_motion='reduce')
    page.locator('#sheet-large-type').check()
    page.locator('#snippet').filter(has_text='cui_set_text_defaults_v2').wait_for(state='attached')
    measure = '''width => {
        document.querySelector('canvas').style.width = width;
        cuiGallery.render();
        const e = cuiGallery.exports, decoder = new TextDecoder();
        const decode = (pointer, size) => decoder.decode(new Uint8Array(e.memory.buffer, pointer, size));
        function bounds(role, name) {
            for (let i = 0; i < e.gallery_semantic_count(); ++i) {
                const label = decode(e.gallery_semantic_name(i), e.gallery_semantic_length(i));
                if (role === e.gallery_semantic(i, 0) && (!name || name === label))
                    return Array.from({length: 4}, (_, n) => e.gallery_semantic(i, n + 1));
            }
            return null;
        }
        const title = bounds(7, 'Workspace settings'), close = bounds(1, 'Close');
        const preference = bounds(2), footer = bounds(1, 'Apply changes');
        const panel = bounds(17, 'Workspace settings');
        const heading = [], description = [];
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (e.gallery_command(i, 0) !== 2 || e.gallery_command_family(i) !== 2) continue;
            const box = Array.from({length: 4}, (_, n) => e.gallery_command(i, n + 1));
            const text = decode(e.gallery_command_text(i), e.gallery_command_length(i)).trim();
            const size = e.gallery_command(i, 11);
            if (Math.abs(size - 22) < .01 && box[1] < title[1] + title[3])
                heading.push({text, box});
            if (size === 20 && box[1] >= title[1] + title[3] && box[1] < preference[1])
                description.push({text, box});
        }
        return {title, close, preference, footer, panel, heading, description};
    }'''
    canvas = page.locator('canvas')
    open_sheet = page.locator('#accessible').get_by_role('button', name='Open settings sheet', exact=True)
    open_sheet.evaluate('(node) => node.click()')
    page.wait_for_function('cuiGallery.exports.gallery_surface_open(2) === 1')
    try:
        wide = page.evaluate(measure, '680px')
        narrow = page.evaluate(measure, '226px')
        for sample in (wide, narrow):
            assert ' '.join(line['text'] for line in sample['heading']) == 'Workspace settings', sample
            assert ' '.join(line['text'] for line in sample['description']) == 'Review notification channels.', sample
            assert all(line['box'][0] + line['box'][2] <= sample['close'][0] - 7.8 and
                       line['box'][3] == 29 for line in sample['heading']), sample
            assert sample['footer'][1] > sample['preference'][1], sample
            with_padding = sample['footer'][1] + sample['footer'][3] + 10
            assert abs(with_padding - sample['panel'][1] - sample['panel'][3]) < .1, sample
        assert len(narrow['heading']) > len(wide['heading']), narrow
        assert len(narrow['description']) > len(wide['description']), narrow
        assert abs(narrow['footer'][1] - wide['footer'][1]) < .1, (wide, narrow)
        page.locator('#accessible').get_by_role('button', name='Close', exact=True).evaluate('(node) => node.click()')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2) === 0')
    finally:
        canvas.evaluate('(canvas) => {canvas.style.width=""; cuiGallery.render()}')
        page.locator('#sheet-large-type').uncheck()
        page.emulate_media(reduced_motion='no-preference')


def form_typography(page):
    page.evaluate('location.hash = "Form"')
    page.wait_for_function('cuiGallery.renderedComponent === "Form"')
    mode = page.locator('#form-mode')
    mode.select_option('1')
    page.locator('#form-large-type').check()
    page.locator('#snippet').filter(has_text='cui_responsive_fits').wait_for(state='attached')
    assert '.width = -1' in page.locator('#snippet').inner_text()
    measure = '''width => {
        document.querySelector('canvas').style.width = width;
        cuiGallery.render();
        const e = cuiGallery.exports, decoder = new TextDecoder();
        const decode = (pointer, size) => decoder.decode(new Uint8Array(e.memory.buffer, pointer, size));
        let email, labelId, label;
        for (let i = 0; i < e.gallery_semantic_count(); ++i) {
            if (e.gallery_semantic(i, 0) === 6 &&
                decode(e.gallery_semantic_name(i), e.gallery_semantic_length(i)) === 'Work email') {
                email = Array.from({length: 4}, (_, n) => e.gallery_semantic(i, n + 1));
                labelId = e.gallery_semantic_labelled_by(i);
            }
        }
        for (let i = 0; i < e.gallery_semantic_count(); ++i)
            if (e.gallery_semantic_id(i) === labelId)
                label = Array.from({length: 4}, (_, n) => e.gallery_semantic(i, n + 1));
        const error = [], markers = [];
        for (let i = 0; i < e.gallery_count(); ++i) {
            if (e.gallery_command(i, 0) !== 2 || e.gallery_command_family(i) !== 2) continue;
            const text = decode(e.gallery_command_text(i), e.gallery_command_length(i)).trim();
            const cmd = Array.from({length: 4}, (_, n) => e.gallery_command(i, n + 1));
            if (text === '*') markers.push(cmd);
            if (cmd[1] >= email[1] + email[3] && e.gallery_command(i, 11) === 18)
                error.push({text, box: cmd});
        }
        return {email, label, error, markers};
    }'''
    canvas = page.locator('canvas')
    try:
        wide = page.evaluate(measure, '720px')
        narrow = page.evaluate(measure, '258px')
        for sample in (wide, narrow):
            email, label = sample['email'], sample['label']
            assert all(abs(line['box'][0] - email[0]) < .1 for line in sample['error']), sample
            assert ' '.join(line['text'] for line in sample['error']) == 'Enter an address containing @ and a dot.', sample
            assert len(sample['markers']) == 2, sample
            marker = sample['markers'][1]
            assert marker[0] >= label[0] and marker[0] + marker[2] <= label[0] + label[2] + .1, sample
        assert wide['email'][0] > wide['label'][0] + wide['label'][2], wide
        assert narrow['email'][0] == narrow['label'][0] and narrow['email'][1] > narrow['label'][1], narrow
        assert len(narrow['error']) > len(wide['error']), narrow
        email = page.locator('#accessible [role=textbox][aria-label="Work email"]')
        assert email.get_attribute('aria-required') == 'true' and email.get_attribute('aria-invalid') == 'true'
        assert 'containing @' in email.get_attribute('aria-description')
    finally:
        canvas.evaluate('(canvas) => {canvas.style.width=""; cuiGallery.render()}')
        mode.select_option('0')
        page.locator('#form-large-type').uncheck()


def typography_weights(page):
    page.evaluate(r'''() => {
        const prototype = CanvasRenderingContext2D.prototype;
        const measure = prototype.measureText, paint = prototype.fillText;
        window.weightProbe = {
            measured: new Set(), painted: new Set(),
            restore: () => {prototype.measureText = measure; prototype.fillText = paint}
        };
        function weight(context) {
            const match = context.font.match(/(?:^|\s)([1-9]00)(?=\s)/);
            if (match) return Number(match[1]);
            return context.font.includes('bold') ? 700 : 400;
        }
        prototype.measureText = function(text) {
            if (text.includes('WiiW')) weightProbe.measured.add(weight(this));
            return measure.call(this, text);
        };
        prototype.fillText = function(text, ...args) {
            if (text.includes('WiiW')) weightProbe.painted.add(weight(this));
            return paint.call(this, text, ...args);
        };
    }''')
    try:
        page.evaluate('location.hash = "Theme"')
        page.wait_for_function('cuiGallery.renderedComponent === "Theme"')
        page.locator('#text-size').select_option('30')
        for value, css, name in [(4, 100, 'THIN'), (5, 200, 'EXTRA_LIGHT'), (6, 300, 'LIGHT'),
                                 (0, 400, 'NORMAL'), (1, 500, 'MEDIUM'), (2, 600, 'SEMIBOLD'),
                                 (3, 700, 'BOLD'), (7, 800, 'EXTRA_BOLD'), (8, 900, 'BLACK')]:
            page.locator('#text-weight').select_option(str(value))
            page.locator('#snippet').filter(has_text='CUI_TEXT_WEIGHT_' + name).wait_for(state='attached')
            command = page.evaluate('''() => {
                const e = cuiGallery.exports;
                const decoder = new TextDecoder();
                for (let i = 0; i < e.gallery_count(); ++i) {
                    if (e.gallery_command(i, 0) !== 2) continue;
                    const text = decoder.decode(new Uint8Array(e.memory.buffer, e.gallery_command_text(i),
                                                               e.gallery_command_length(i)));
                    if (text === 'WiiW: Build with CUI') return e.gallery_command(i, 22);
                }
                return -1;
            }''')
            assert command == value, (value, css, command)
            assert page.evaluate('(css) => weightProbe.measured.has(css) && weightProbe.painted.has(css)', css), (value, css)
    finally:
        page.evaluate('weightProbe.restore()')
        page.locator('#text-size').select_option('24')
        page.locator('#text-weight').select_option('0')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--chromium')
    parser.add_argument('--text-view-only', action='store_true')
    parser.add_argument('--dialog-only', action='store_true')
    parser.add_argument('--sheet-only', action='store_true')
    parser.add_argument('--form-only', action='store_true')
    parser.add_argument('--weights-only', action='store_true')
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def translate_path(self, path):
            return super().translate_path(path[4:] if path.startswith('/cui/') else path)
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            page = browser.new_page(viewport={'width':1280,'height':1000}, device_scale_factor=2, permissions=['clipboard-read', 'clipboard-write'])
            errors=[]
            page.on('pageerror', lambda error: errors.append(str(error)))
            page.goto(f'http://127.0.0.1:{server.server_port}/cui/')
            page.wait_for_function('window.cuiGallery?.catalog.components.length===78')
            if args.weights_only:
                typography_weights(page)
                assert not errors, errors
                print('PASS: nine gallery weights use matching Canvas measurement and paint')
                return
            if args.sheet_only:
                sheet_typography(page)
                assert not errors, errors
                print('PASS: Sheet typography, responsive pinned content and dismissal')
                return
            if args.form_only:
                form_typography(page)
                assert not errors, errors
                print('PASS: responsive Form layout, wrapping, markers and validation semantics')
                return
            if args.dialog_only:
                dialog_typography(page)
                assert not errors, errors
                print('PASS: composed Dialog and AlertDialog typography, resize and dismissal')
                return
            if args.text_view_only:
                text_view_typography(page)
                text_view_unicode_lines(page)
                text_view_link_events(page)
                text_view_scroll_anchor(page)
                text_view_touch_selection(page)
                text_view_keyboard_scroll(page)
                text_view_bilingual(page)
                assert not errors, errors
                print('PASS: TextView typography, line breaks, link activation, scroll anchoring, touch selection and keyboard scrolling')
                return
            page.locator('#home-page a[href="#docs/native-app-starter"]').first.click()
            page.wait_for_function('document.querySelector("#docs-title").textContent==="Build your first native CUI app"')
            content=page.locator('#docs-content').inner_text()
            for required in ['SDL3', 'Python 3', 'CMake', 'Ninja', '-std=c11', 'pkg-config --static --libs cui-sdl3', 'account menu', '--font']:
                assert required in content,required
            assert page.locator('#docs-content img').count()==3
            for image in page.locator('#docs-content img').all():
                image.scroll_into_view_if_needed()
                image.evaluate('(i)=>i.decode()')
                assert image.evaluate('(i)=>i.complete&&i.naturalWidth>0')
            compile_block=page.locator('#docs-content pre').filter(has_text='cc -std=c11')
            compile_block.locator('button.docs-copy').click()
            page.wait_for_function('Array.from(document.querySelectorAll("#docs-content button.docs-copy")).some(b=>b.textContent==="Copied")')
            assert 'pkg-config --static --libs cui-sdl3' in page.evaluate('navigator.clipboard.readText()')
            names=page.evaluate('cuiGallery.catalog.components.map(c=>c.name)')
            def story(name):
                page.evaluate('(name)=>location.hash=name',name)
                page.wait_for_function('(name)=>cuiGallery.renderedComponent===name',arg=name)
            def change(name,value):
                before=page.evaluate('([name,value])=>{const e=document.getElementById(name);e.value=String(value);e.dispatchEvent(new Event("change",{bubbles:true}));return cuiGallery.frame;}',[name,value])
                page.wait_for_function('(before)=>cuiGallery.frame>before',arg=before)
            for name in names:
                story(name)
                assert page.locator('#component-state').inner_text().strip(),name
                assert page.locator('#component-events').inner_text().strip(),name
                assert page.locator('#component-guides a').count()>0,name
            story('Theme')
            assert page.locator('#effect-blur').is_visible()
            assert page.evaluate('cuiGallery.exports.gallery_effect_pixel(50,20,0)')==235
            change('effect-blur',8)
            assert page.evaluate('cuiGallery.exports.gallery_effect_pixel(50,20,0)')<220
            change('effect-opacity',.5)
            assert page.evaluate('cuiGallery.exports.gallery_effect_pixel(50,20,3)')==128
            change('effect-blur',0)
            change('effect-angle',90)
            assert page.evaluate('cuiGallery.exports.gallery_effect_pixel(0,0,0)')==12
            dialog_typography(page)
            sheet_typography(page)
            form_typography(page)
            text_view_typography(page)
            text_view_unicode_lines(page)
            text_view_link_events(page)
            text_view_keyboard_scroll(page)
            text_view_bilingual(page)
            change('motion-duration',.7)
            change('motion-stagger',.08)
            change('motion-easing',1)
            stats=page.evaluate('Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_text_view_motion_stat(i))')
            assert abs(stats[0]-.7)<.001 and abs(stats[1]-.08)<.001 and stats[2]==1,stats
            page.locator('#text-view-fade').check()
            page.wait_for_timeout(60)
            def append_update():
                point=page.evaluate("""()=>{const e=cuiGallery.exports,d=new TextDecoder();for(let i=0;i<e.gallery_semantic_count();i++){if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==='Append update')return {x:e.gallery_semantic(i,1)+e.gallery_semantic(i,3)/2,y:e.gallery_semantic(i,2)+e.gallery_semantic(i,4)/2};}throw Error('append missing');}""")
                preview=page.locator('canvas');preview.scroll_into_view_if_needed();bounds=preview.bounding_box()
                before=page.evaluate('cuiGallery.exports.gallery_text_view_stats(0)')
                page.mouse.click(bounds['x']+point['x'],bounds['y']+point['y'])
                page.wait_for_function('(before)=>cuiGallery.exports.gallery_text_view_stats(0)>before',arg=before)
            append_update()
            opacity=page.evaluate('cuiGallery.exports.gallery_text_view_motion_stat(3)')
            assert 0<=opacity<1,opacity
            page.wait_for_function('cuiGallery.exports.gallery_text_view_motion_stat(3)===1')
            page.emulate_media(reduced_motion='reduce')
            append_update()
            assert page.evaluate('cuiGallery.exports.gallery_text_view_motion_stat(3)')==1
            page.emulate_media(reduced_motion='no-preference')
            typography_weights(page)
            widths=[]
            page.evaluate("""()=>{const option=document.createElement('option');option.value='4294967295';option.textContent='Unknown family fallback';document.getElementById('text-family').append(option);}""")
            for family in (0,1,2,3,4294967295):
                change('text-family',family)
                sample=page.evaluate("""()=>{const e=cuiGallery.exports;const d=new TextDecoder();for(let i=0;i<e.gallery_count();i++){if(e.gallery_command(i,0)===2&&d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='WiiW: Build with CUI')return {family:e.gallery_command_family(i)>>>0,width:e.gallery_command(i,3),size:e.gallery_command(i,11)};}return null;}""")
                assert sample and sample['family']==family and sample['size']==24,sample
                widths.append(round(sample['width'],2))
            assert len(set(widths))>=3 and widths[0]==widths[-1],widths
            change('text-family',3)
            change('text-weight',3)
            change('text-italic',0) # Checkbox has its own interaction below.
            page.locator('#text-italic').check()
            page.wait_for_timeout(60)
            change('text-size',128)
            assert page.evaluate("""()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command_family(i)===3&&e.gallery_command(i,11)===128&&e.gallery_command(i,22)===3&&e.gallery_command(i,23)===1);}""")
            page.evaluate('location.hash="examples/northstar"')
            page.wait_for_function('cuiGallery.renderedComponent==="Northstar workspace"')
            assert page.locator('#preview-card').is_visible()
            def click_id(identifier):
                if identifier==112 and page.evaluate('''()=>{const e=cuiGallery.exports;return !Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(i=>Number(e.gallery_semantic_id(i))===112);}'''):
                    click_id(100)
                canvas=page.locator('canvas')
                canvas.scroll_into_view_if_needed()
                bounds=canvas.bounding_box()
                lookup="""id=>{const e=cuiGallery.exports;const index=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>Number(e.gallery_semantic_id(i))===id);if(index===undefined)return null;return {x:e.gallery_semantic(index,1)+e.gallery_semantic(index,3)/2,y:e.gallery_semantic(index,2)+e.gallery_semantic(index,4)/2};}"""
                point=None
                for attempt in range(12):
                    point=page.evaluate(lookup,identifier)
                    if point and 0<point['y']<bounds['height']-8:
                        break
                    page.mouse.move(bounds['x']+bounds['width']*.7,bounds['y']+bounds['height']*.6)
                    page.mouse.wheel(0,200 if not point or point['y']>=bounds['height'] else -200)
                    page.wait_for_timeout(60)
                assert point and 0<point['y']<bounds['height'],(identifier,point,bounds)
                page.mouse.click(bounds['x']+point['x'],bounds['y']+point['y'])
                page.wait_for_timeout(40)
            click_id(120)
            page.wait_for_function('cuiGallery.exports.gallery_app_stat(0)===1')
            click_id(131)
            page.wait_for_function('cuiGallery.exports.gallery_app_stat(1)===1')
            click_id(101)
            click_id(102)
            page.wait_for_function('cuiGallery.exports.gallery_app_stat(2)===1')
            click_id(112)
            page.wait_for_function('cuiGallery.exports.gallery_app_stat(0)===2')
            click_id(140)
            page.keyboard.press('Control+a')
            page.keyboard.insert_text('Grace Hopper')
            click_id(143)
            page.wait_for_function('cuiGallery.exports.gallery_app_stat(3)===1')
            for theme in ('0','1','2'):
                change('theme',theme)
                assert page.evaluate('cuiGallery.exports.gallery_app_stat(3)')==1
            page.set_viewport_size({'width':390,'height':1000})
            page.wait_for_timeout(100)
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
            assert not errors,errors
            baseline = set(page.evaluate('cuiGallery.catalog.components.map(c => c.name)'))
            extensions = set(page.evaluate('(cuiGallery.catalog.extensions || []).map(c => c.name)'))
            assert len(baseline) == 78 and extensions == {'Video', 'VideoPlayer'} and not baseline & extensions
            assert set(page.evaluate('Object.keys(cuiGallery.stories)')) == baseline | extensions
            print('PASS:78 baseline usage guides plus Video extension, real gradient/blur/opacity pixels, font families/scales/styles, configurable/reduced motion, composed app CTA/account/edit/save/themes/mobile')
            browser.close()
    finally:
        server.shutdown()

if __name__=='__main__':
    main()
