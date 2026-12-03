#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Chromium IME composition, Input resize and Textarea soft-wrap navigation."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import expect, sync_playwright

from test_questionnaire_progress_gallery import compile_usage


def check_caret_schedule(page, url):
    page.emulate_media(reduced_motion='no-preference')
    page.clock.install()
    page.goto(url + '#Input')
    page.wait_for_function('window.cuiGallery?.renderedComponent === "Input"')
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    box = canvas.bounding_box()
    point = page.evaluate("""() => {
        const e = cuiGallery.exports;
        for (let i = 0; i < e.gallery_semantic_count(); ++i)
            if (e.gallery_semantic(i, 0) === 6)
                return [e.gallery_semantic(i, 1) + 8,
                        e.gallery_semantic(i, 2) + e.gallery_semantic(i, 4) / 2];
    }""")
    assert point
    page.clock.pause_at(page.evaluate('new Date(Date.now() + 100).toISOString()'))
    page.mouse.click(box['x'] + point[0], box['y'] + point[1])

    def snapshot():
        return page.evaluate("""() => {
            const g = cuiGallery, e = g.exports;
            const [x, y, w, h] = [0, 1, 2, 3].map(n => e.gallery_ime_rect(n));
            const caret = [x, y + h * .075, w, h * .85];
            const visible = w === 1 &&
                Array.from({length: e.gallery_count()}, (_, i) => i).some(i =>
                    e.gallery_command(i, 0) === 0 &&
                    caret.every((v, j) => Math.abs(e.gallery_command(i, j + 1) - v) < .05));
            return {frame: g.frame, visible, redraw: e.gallery_redraw(),
                    delay: Math.ceil(e.gallery_next_wake() * 1000 - performance.now()),
                    length: e.gallery_input_selection(2)};
        }""")

    def transition(previous, visible):
        assert 140 < previous['delay'] <= 500 and not previous['redraw'], previous
        page.clock.run_for(previous['delay'] - 80)
        assert snapshot()['frame'] == previous['frame']
        page.clock.run_for(130)
        current = snapshot()
        assert current['frame'] == previous['frame'] + 1, (previous, current)
        assert current['visible'] is visible, current
        return current

    page.clock.run_for(70)
    initial = snapshot()
    assert page.evaluate('document.activeElement.id === "cui-ime-input"') and initial['visible'], initial
    first_hidden = transition(initial, False)
    visible = transition(first_hidden, True)
    hidden = transition(visible, False)

    page.keyboard.insert_text('Z')
    page.clock.run_for(70)
    edited = snapshot()
    assert hidden['frame'] < edited['frame'] <= hidden['frame'] + 2, (hidden, edited)
    assert edited['visible'] and edited['length'] == hidden['length'] + 1, (hidden, edited)
    transition(edited, False)
    # Let Chromium deliver its media query change and paint the new preference
    # before measuring the subsequent idle interval with the controlled clock.
    page.clock.resume()
    page.emulate_media(reduced_motion='reduce')
    page.wait_for_function('cuiGallery.renderedReducedMotion')
    page.clock.pause_at(page.evaluate('new Date(Date.now() + 100).toISOString()'))
    steady = snapshot()
    assert steady['visible'] and steady['delay'] < 0 and not steady['redraw'], steady
    page.clock.run_for(600)
    assert snapshot()['frame'] == steady['frame']


def check_input_resize(page, session):
    page.keyboard.press('Control+a')
    session.send('Input.insertText', {'text': 'W' * 120})
    page.wait_for_function('cuiGallery.exports.gallery_input_selection(1) === 120')

    def sample_resizes(text_length):
        return page.evaluate("""(textLength) => {
            const canvas = document.querySelector('canvas');
            const previousWidth = canvas.style.width;
            const gallery = cuiGallery, e = gallery.exports;
            try {
                return [320, 224, 360, 230, 308].map(width => {
                    canvas.style.width = width + 'px';
                    const before = gallery.frame;
                    gallery.render();
                    const clips = [];
                    let textX;
                    for (let i = 0; i < e.gallery_count(); i++) {
                        const type = e.gallery_command(i, 0);
                        if (type === 3)
                            clips.push([e.gallery_command(i, 1), e.gallery_command(i, 3)]);
                        if (type === 2 && e.gallery_command_length(i) === textLength)
                            textX = e.gallery_command(i, 1);
                    }
                    return {width, frameCount: gallery.frame - before, clips,
                            caret: [e.gallery_ime_rect(0), e.gallery_ime_rect(2)], textX};
                });
            } finally {
                canvas.style.width = previousWidth;
                gallery.render();
            }
        }""", text_length)

    for preedit in (False, True):
        if preedit:
            session.send('Input.imeSetComposition', {'text': 'WWWW', 'selectionStart': 4,
                                                     'selectionEnd': 4})
            page.wait_for_function("""() => {
                const e = cuiGallery.exports;
                return Array.from({length: e.gallery_count()}, (_, i) =>
                    e.gallery_command_length(i)).includes(124);
            }""")
        samples = sample_resizes(124 if preedit else 120)
        caret_offset = samples[0]['caret'][0] - samples[0]['textX']
        for observed in samples:
            assert observed['frameCount'] == 1 and len(observed['clips']) >= 2, observed
            assert observed['clips'][0][1] == min(280, observed['width'] - 48), observed
            x, width = observed['clips'][1]
            caret_x, caret_width = observed['caret']
            assert width > 0 and caret_width == 1, observed
            assert x - .02 <= caret_x and caret_x + caret_width <= x + width + .02, observed
            assert abs(caret_x - observed['textX'] - caret_offset) < .02, observed
            if not preedit:
                assert abs((caret_x + caret_width) - (x + width)) < .02, observed
    session.send('Input.imeSetComposition', {'text': '', 'selectionStart': 0, 'selectionEnd': 0})
    assert page.evaluate('cuiGallery.exports.gallery_input_selection(2)') == 120


def check_input_group_typography(page):
    page.evaluate('(story) => location.hash = story', 'Input Group')
    page.wait_for_function('cuiGallery.renderedComponent === "Input Group"')
    page.locator('#group-mode').select_option('5')
    page.wait_for_function('document.querySelector("#snippet").textContent.includes("cui_set_text_defaults_v2")')
    compile_usage(page.locator('#snippet').text_content())
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    observed = page.evaluate("""() => {
        const canvas = document.querySelector('canvas'), originalWidth = canvas.style.width;
        const g = cuiGallery, e = g.exports, decoder = new TextDecoder();
        const decode = (offset, length) =>
            decoder.decode(new Uint8Array(e.memory.buffer, offset, length));
        const bounds = i => Array.from({length: 4}, (_, j) => e.gallery_semantic(i, j + 1));
        function snapshot() {
            const text = {};
            for (let i = 0; i < e.gallery_count(); i++) {
                if (e.gallery_command(i, 0) !== 2) continue;
                const label = decode(e.gallery_command_text(i), e.gallery_command_length(i));
                text[label] = [e.gallery_command_family(i), e.gallery_command(i, 11),
                               e.gallery_command(i, 22), e.gallery_command(i, 4)];
            }
            let field, action;
            for (let i = 0; i < e.gallery_semantic_count(); i++) {
                const name = decode(e.gallery_semantic_name(i), e.gallery_semantic_length(i));
                if (e.gallery_semantic(i, 0) === 6 && name === 'Workspace address')
                    field = bounds(i);
                if (e.gallery_semantic(i, 0) === 1 && name === 'Open')
                    action = bounds(i);
            }
            return {error: e.gallery_error(), text, field, action};
        }
        let samples;
        try {
            samples = [410, 236, 365].map(width => {
                canvas.style.width = width + 'px';
                g.render();
                return snapshot();
            });
        } finally {
            canvas.style.width = originalWidth;
            g.render();
        }
        return {samples, action: snapshot().action};
    }""")
    samples = observed['samples']
    for sample in samples:
        assert not sample['error'] and 'field' in sample and 'action' in sample, sample
        for label in ('https://', 'cui', '.example.com', 'Open'):
            assert sample['text'].get(label) == [2, 20, 2, 30], (label, sample)
        fx, fy, fw, fh = sample['field']
        ax, ay, aw, ah = sample['action']
        assert fw > 0 and aw > 0 and fx + fw <= ax + .05, sample
        assert abs(fy + fh / 2 - ay - ah / 2) < .05, sample
    assert samples[1]['field'][2] < samples[0]['field'][2], samples
    ax, ay, aw, ah = observed['action']
    box = canvas.bounding_box()
    def action_fill():
        return canvas.evaluate("""(canvas, [x, y]) => {
            const rect = canvas.getBoundingClientRect();
            const pixel = canvas.getContext('2d').getImageData(
                Math.floor(x * canvas.width / rect.width),
                Math.floor(y * canvas.height / rect.height), 1, 1);
            return Array.from(pixel.data);
        }""", [ax + aw / 2, ay + 5])

    def paint_after(pointer_event):
        frame = page.evaluate('cuiGallery.frame')
        pointer_event()
        page.wait_for_function('frame => cuiGallery.frame > frame', arg=frame)
        return action_fill()

    before = page.evaluate('cuiGallery.exports.gallery_group_actions()')
    idle = paint_after(lambda: page.mouse.move(box['x'] + 4, box['y'] + 4))
    hovered = paint_after(lambda: page.mouse.move(box['x'] + ax + aw / 2,
                                                  box['y'] + ay + ah / 2))
    pressed = paint_after(page.mouse.down)
    assert len({tuple(idle), tuple(hovered), tuple(pressed)}) == 3, (idle, hovered, pressed)
    assert page.evaluate('cuiGallery.exports.gallery_group_actions()') == before
    page.mouse.up()
    page.wait_for_function('before => cuiGallery.exports.gallery_group_actions() === before + 1',
                           arg=before)
    assert action_fill() == hovered


def check_textarea_word_movement(page, session):
    length = 120
    stats = 'cuiGallery.exports.gallery_textarea_stats'
    page.keyboard.press('Control+a')
    session.send('Input.insertText', {'text': 'W' * length})
    page.wait_for_function(f'(length) => {stats}(0) === length && {stats}(1) > 2',
                           arg=length, timeout=3000)
    page.keyboard.press('Control+Home')
    page.wait_for_function(f'{stats}(2) === 0', timeout=3000)
    page.keyboard.press('End')
    page.wait_for_function(f'(length) => {stats}(2) > 0 && {stats}(2) < length',
                           arg=length, timeout=3000)
    wrap_byte = page.evaluate(f'{stats}(2)')
    page.keyboard.press('Alt+Shift+ArrowRight')
    page.wait_for_function(
        f'([length, wrap]) => {stats}(2) === length && {stats}(3) === wrap',
        arg=[length, wrap_byte], timeout=3000,
    )

    page.keyboard.press('Control+Home')
    page.wait_for_function(f'{stats}(2) === 0 && {stats}(4) === 0', timeout=3000)
    page.keyboard.press('End')
    page.wait_for_function(f'(wrap) => {stats}(2) === wrap', arg=wrap_byte, timeout=3000)
    first_row_y = page.evaluate('cuiGallery.exports.gallery_ime_rect(1)')
    assert first_row_y >= 0
    page.keyboard.press('ArrowRight')
    page.wait_for_function(
        f'([wrap, rowY]) => {stats}(2) === wrap && cuiGallery.exports.gallery_ime_rect(1) > rowY',
        arg=[wrap_byte, first_row_y], timeout=3000,
    )
    page.keyboard.press('Alt+ArrowLeft')
    page.wait_for_function(f'{stats}(2) === 0 && {stats}(3) === 0', timeout=3000)


def check_textarea_resize(page):
    page.keyboard.press('Control+End')
    page.wait_for_function("""() => {
        const stat = cuiGallery.exports.gallery_textarea_stats;
        return stat(2) === stat(0) && stat(0) > 100;
    }""")
    sample_resizes = """(noWrap) => {
        const canvas = document.querySelector('canvas');
        const previousWidth = canvas.style.width;
        const gallery = cuiGallery, e = gallery.exports;
        const wrapOption = document.querySelector('#textarea-nowrap');
        const growOption = document.querySelector('#textarea-grow');
        wrapOption.checked = noWrap;
        growOption.checked = true;
        try {
            return [381, 248, 381, 248].map(width => {
                canvas.style.width = width + 'px';
                const before = gallery.frame;
                gallery.render();
                const clips = [];
                for (let i = 0; i < e.gallery_count(); i++) {
                    if (e.gallery_command(i, 0) === 3) {
                        const x = e.gallery_command(i, 1), width = e.gallery_command(i, 3);
                        if (!clips.some(([clipX, clipWidth]) => clipX === x && clipWidth === width))
                            clips.push([x, width]);
                    }
                }
                return {width, frames: gallery.frame - before, clips,
                        caret: [e.gallery_ime_rect(0), e.gallery_ime_rect(1),
                                e.gallery_ime_rect(2)],
                        rows: e.gallery_textarea_stats(1), height: e.gallery_textarea_stats(5)};
            });
        } finally {
            canvas.style.width = previousWidth;
            wrapOption.checked = false;
            growOption.checked = false;
            gallery.render();
        }
    }"""
    for no_wrap in (False, True):
        samples = page.evaluate(sample_resizes, no_wrap)
        for sample in samples:
            assert sample['frames'] == 1 and len(sample['clips']) == 2, sample
            (field_x, field_width), (viewport_x, viewport_width) = sample['clips']
            inset = viewport_x - field_x
            assert field_width == sample['width'] - 48 and inset > 0, sample
            assert abs(viewport_width + 2 * inset - field_width) < .02, sample
            caret_x, caret_y, caret_width = sample['caret']
            assert caret_y >= 0 and caret_width == 1, sample
            assert viewport_x <= caret_x and caret_x + caret_width <= viewport_x + viewport_width + .02, sample
            if no_wrap:
                assert sample['rows'] == 1, sample
        if not no_wrap:
            wide, narrow, wide_again, narrow_again = samples
            assert wide['rows'] < narrow['rows'] and wide['height'] < narrow['height'], samples
            assert (wide['rows'], wide['height']) == (wide_again['rows'], wide_again['height']), samples
            assert (narrow['rows'], narrow['height']) == (narrow_again['rows'], narrow_again['height']), samples


def check_textarea_pointer_resize(page):
    page.keyboard.press('Control+Home')
    page.wait_for_function('cuiGallery.exports.gallery_textarea_stats(2) === 0')
    before, after = page.evaluate("""() => {
        const canvas = document.querySelector('canvas');
        const previousWidth = canvas.style.width;
        const gallery = cuiGallery, e = gallery.exports;
        try {
            canvas.style.width = '381px';
            gallery.render();
            const clips = [];
            for (let i = 0; i < e.gallery_count(); i++) {
                if (e.gallery_command(i, 0) === 3)
                    clips.push([1, 2, 3].map(field => e.gallery_command(i, field)));
            }
            const [x, y, w] = clips[1];
            function select(width) {
                e.gallery_event(1, x + .7 * w, y + 10, 0, 0, 0, 0, 1);
                e.gallery_event(0, x + .8 * w, y + 10, 0, 0, 0, 0, 0);
                e.gallery_event(2, x + .8 * w, y + 10, 0, 0, 0, 0, 1);
                canvas.style.width = width + 'px';
                const previousFrame = gallery.frame;
                gallery.render();
                return {frameCount: gallery.frame - previousFrame,
                        rows: e.gallery_textarea_stats(1),
                        cursor: e.gallery_textarea_stats(2), anchor: e.gallery_textarea_stats(3),
                        caretY: e.gallery_ime_rect(1), error: e.gallery_error()};
            }
            return [select(381), select(248)];
        } finally {
            canvas.style.width = previousWidth;
            gallery.render();
        }
    }""")
    assert before['error'] == after['error'] == 0 and before['frameCount'] == after['frameCount'] == 1
    assert 0 < before['anchor'] < before['cursor'], before
    assert (before['anchor'], before['cursor']) == (after['anchor'], after['cursor']), (before, after)
    assert after['rows'] > before['rows'] and after['caretY'] > before['caretY'], (before, after)


def check_textarea_details_layout(page):
    page.keyboard.press('Control+End')
    page.wait_for_function("""() => {
        const stat = cuiGallery.exports.gallery_textarea_stats;
        return stat(2) === stat(0) && stat(0) > 100;
    }""")
    page.locator('#textarea-layout').select_option('1')
    assert 'cui_textarea_reflow_v1' in page.locator('#snippet').text_content()
    samples = page.evaluate("""() => {
        const canvas = document.querySelector('canvas');
        const previousWidth = canvas.style.width;
        const autoGrow = document.querySelector('#textarea-grow');
        const gallery = cuiGallery, e = gallery.exports, decoder = new TextDecoder();
        autoGrow.checked = true;
        try {
            return [550, 430, 310, 550].map(width => {
                canvas.style.width = width + 'px';
                const before = gallery.frame;
                gallery.render();
                const clips = [];
                let details;
                for (let i = 0; i < e.gallery_count(); i++) {
                    const type = e.gallery_command(i, 0);
                    if (type === 3) {
                        const box = [1, 2, 3, 4].map(n => e.gallery_command(i, n));
                        if (!clips.some(c => c.every((value, n) => value === box[n])))
                            clips.push(box);
                    } else if (type === 2 && e.gallery_command_length(i) === 7) {
                        const text = decoder.decode(new Uint8Array(e.memory.buffer,
                            e.gallery_command_text(i), 7));
                        if (text === 'Details')
                            details = [1, 2].map(n => e.gallery_command(i, n));
                    }
                }
                return {frames: gallery.frame - before, clips, details,
                        rows: e.gallery_textarea_stats(1), height: e.gallery_textarea_stats(5),
                        caret: [0, 1, 2].map(n => e.gallery_ime_rect(n))};
            });
        } finally {
            canvas.style.width = previousWidth;
            autoGrow.checked = false;
        }
    }""")
    page.locator('#textarea-layout').select_option('0')
    for sample, width, side in zip(samples, (346, 226, 262, 346), (True, True, False, True)):
        assert sample['frames'] == 1 and len(sample['clips']) == 2, sample
        field, viewport = sample['clips']
        assert field[2] == width, sample
        detail_x, detail_y = sample['details']
        if side:
            assert detail_x == field[0] + width + 24 and detail_y < field[1] + field[3], sample
        else:
            assert detail_x == field[0] + 12 and detail_y >= field[1] + field[3] + 24, sample
        x, y, caret_width = sample['caret']
        assert viewport[0] <= x and x + caret_width <= viewport[0] + viewport[2] + .02, sample
        assert viewport[1] <= y < viewport[1] + viewport[3] and caret_width == 1, sample
    wide, narrow, _, wide_again = samples
    assert wide['rows'] < narrow['rows'] and wide['height'] < narrow['height'], samples
    assert (wide['rows'], wide['height']) == (wide_again['rows'], wide_again['height']), samples


def check_textarea_details_scrollbar(page, no_wrap=False):
    page.locator('#textarea-layout').select_option('1')
    samples = page.evaluate("""noWrap => {
        const canvas = document.querySelector('canvas');
        const controls = ['textarea-rows', 'scrollbar-policy', 'scrollbar-width']
            .map(id => document.getElementById(id));
        const wrapOption = document.querySelector('#textarea-nowrap');
        const previousWrap = wrapOption.checked;
        const previousWidth = canvas.style.width;
        const previousValues = controls.map(control => control.value);
        const gallery = cuiGallery, e = gallery.exports;
        const semantic = role => {
            for (let i = 0; i < e.gallery_semantic_count(); ++i)
                if (e.gallery_semantic(i, 0) === role)
                    return [1, 2, 3, 4, 8, 13, 18, 20].map(field => e.gallery_semantic(i, field));
            return null;
        };
        try {
            ['1', '1', '6'].forEach((value, i) => { controls[i].value = value; });
            wrapOption.checked = noWrap;
            return [550, 430, 550].map(width => {
                canvas.style.width = width + 'px';
                const before = gallery.frame;
                gallery.render();
                const aria = document.querySelector('#accessible [role=scrollbar]');
                return {frames: gallery.frame - before, error: e.gallery_error(),
                        field: semantic(6), bar: semantic(32), height: e.gallery_textarea_stats(5),
                        aria: aria?.getAttribute('aria-valuemax'),
                        orientation: aria?.getAttribute('aria-orientation'),
                        caretX: e.gallery_ime_rect(0)};
            });
        } finally {
            canvas.style.width = previousWidth;
            wrapOption.checked = previousWrap;
            previousValues.forEach((value, i) => { controls[i].value = value; });
            gallery.render();
        }
    }""", no_wrap)
    page.locator('#textarea-layout').select_option('0')
    for sample in samples:
        assert sample['frames'] == 1 and not sample['error'], sample
        assert sample['bar'], samples
        x, y, width, height, value, maximum, _, _ = sample['bar']
        field_x, field_y, field_width, _, _, _, scroll_x, max_x = sample['field']
        assert field_x < x and x + width < field_x + field_width and field_y < y, sample
        assert 0 <= value <= maximum and float(sample['aria']) == maximum, sample
        if no_wrap:
            assert height == 6 and sample['orientation'] == 'horizontal', sample
            assert maximum == max_x == scroll_x and maximum > 0, sample
            assert abs(sample['caretX'] + 1 - (x + width)) < .02, sample
        else:
            assert width == 6 and height == sample['height'] and maximum > 0, sample
    wide, narrow, wide_again = (sample['bar'] for sample in samples)
    assert wide[2 if no_wrap else 0] - narrow[2 if no_wrap else 0] == 120, samples
    assert wide[5] < narrow[5], samples
    assert wide[0:4] == wide_again[0:4] and wide[5] == wide_again[5], samples


def check_public_value_selection(page, session, multiline):
    proxy = page.locator('#cui-ime-input')
    before = proxy.input_value()
    page.keyboard.press('Control+a')
    page.wait_for_function('''() => {
        const field = document.activeElement;
        return field.selectionStart === 0 && field.selectionEnd === field.value.length;
    }''')
    # Seed CRLF through CUI so the multiline DOM projection must normalize it.
    value = 'A\r\n😀B' if multiline else '\ufeffA😀B'
    page.evaluate('''text => {
        const e = cuiGallery.exports, bytes = new TextEncoder().encode(text);
        const start = e.malloc(bytes.length);
        new Uint8Array(e.memory.buffer, start, bytes.length).set(bytes);
        e.gallery_text(start, bytes.length);
        e.free(start);
        cuiGallery.render();
    }''', value)
    prefix = 'A\n' if multiline else '\ufeffA'
    assert proxy.input_value() == prefix + '😀B'
    raw_start = len(value[:-2].encode('utf-8'))
    assert page.evaluate('''value => {
        const e = cuiGallery.exports;
        const f = n => e.gallery_text_config(n) >>> 0;
        const send = (text, generation) => {
            const bytes = new TextEncoder().encode(text), p = e.malloc(bytes.length);
            try {
                new Uint8Array(e.memory.buffer, p, bytes.length).set(bytes);
                return e.gallery_owned_selection(p, bytes.length, 0, 0, f(1), f(2), generation, f(4));
            } finally { e.free(p); }
        };
        return !send(value.replace('A', 'Z'), f(3)) && !send(value, f(3) ^ 1);
    }''', value)
    wait_for_offsets = '''([anchor,cursor]) => {
        const e = cuiGallery.exports;
        const p = e.gallery_text_value();
        if (!p) return false;
        const fields = new Uint32Array(e.memory.buffer, p, 4);
        return fields[2] === anchor && fields[3] === cursor;
    }'''
    proxy.evaluate('(field, offset) => field.setSelectionRange(offset, offset)', len(prefix))
    page.wait_for_function(wait_for_offsets, arg=[raw_start, raw_start], timeout=2500)
    # A UTF-16 position within the surrogate pair cannot become a CUI caret.
    proxy.evaluate('(field, offset) => field.setSelectionRange(offset, offset)', len(prefix) + 1)
    page.wait_for_function('offset => document.activeElement.selectionStart === offset',
                           arg=len(prefix), timeout=2500)
    assert page.evaluate(wait_for_offsets, [raw_start, raw_start])
    # Change the browser selection and deliver beforeinput in one task. The
    # selectionchange task is still queued, so beforeinput must order it first.
    proxy.evaluate('''(field, offset) => {
        const data = 'é', init = {data, inputType:'insertText', bubbles:true, cancelable:true};
        field.setSelectionRange(offset, offset + 2, 'backward');
        if (!field.dispatchEvent(new InputEvent('beforeinput', init))) throw Error('Rejected input');
        field.setRangeText(data, offset, offset + 2, 'end');
        field.dispatchEvent(new InputEvent('input', init));
    }''', len(prefix))
    page.wait_for_function('value => document.activeElement.value === value', arg=prefix + 'éB')
    page.keyboard.press('Control+z')
    page.wait_for_function('value => document.activeElement.value === value', arg=prefix + '😀B')
    proxy.evaluate('''(field, offset) => field.setSelectionRange(offset, offset + 2, 'backward')''',
                   len(prefix))
    page.wait_for_function(wait_for_offsets, arg=[raw_start + 4, raw_start], timeout=2500)
    assert proxy.evaluate('(field) => field.selectionDirection') == 'backward'
    # Keep the normal CUI keyboard path and its DOM projection in the same proof.
    page.keyboard.press('End')
    page.keyboard.press('ArrowLeft')
    page.keyboard.press('Shift+ArrowLeft')
    page.wait_for_function('''start => {
        const field = document.activeElement;
        return field.selectionStart === start && field.selectionEnd === start + 2
            && field.selectionDirection === 'backward';
    }''', arg=len(prefix))
    session.send('Input.imeSetComposition', {'text': 'é', 'selectionStart': 1, 'selectionEnd': 1})
    session.send('Input.insertText', {'text': 'é'})
    page.wait_for_function('value => document.activeElement.value === value', arg=prefix + 'éB')
    page.keyboard.press('Control+z')
    page.wait_for_function('value => document.activeElement.value === value', arg=prefix + '😀B')
    page.keyboard.press('Control+z')
    page.wait_for_function('value => document.activeElement.value === value', arg=before)


def check_readonly_text_projection(page, session, name, expected, multiline=False):
    mirror = page.locator(f'#accessible [role="textbox"][aria-label="{name}"]')
    # Wait for Core to publish the new read-only state before requesting focus.
    expect(mirror).to_have_attribute('aria-readonly', 'true')
    mirror.evaluate('''field => {
        const active = document.activeElement;
        if (active.id !== 'cui-readonly-input' || active.dataset.cuiSemanticId !== field.id)
            field.focus();
    }''')
    page.wait_for_function('''() => document.activeElement.id === 'cui-readonly-input' &&
        cuiGallery.exports.gallery_text_config(0) === 0 &&
        cuiGallery.exports.gallery_text_value() === 0''')
    proxy = page.locator('#cui-readonly-input')
    assert proxy.evaluate('(field) => field.readOnly')
    assert proxy.evaluate('(field) => field.localName') == ('textarea' if multiline else 'input')
    assert proxy.input_value() == expected
    assert mirror.get_attribute('aria-hidden') == 'true'

    nodes = session.send('Accessibility.getFullAXTree')['nodes']
    fields = [node for node in nodes if node.get('role', {}).get('value') == 'textbox'
              and node.get('name', {}).get('value') == name]
    assert len(fields) == 1, fields
    assert fields[0].get('value', {}).get('value') == expected
    properties = {prop['name']: prop['value']['value'] for prop in fields[0]['properties']}
    assert properties['focused'] and properties['readonly']

    page.keyboard.press('Control+a')
    page.wait_for_function('''() => document.activeElement.selectionStart === 0 &&
        document.activeElement.selectionEnd === document.activeElement.value.length''')
    assert page.evaluate('''() => {
        const e = cuiGallery.exports, p = e.gallery_readonly_text_value();
        const [,length,anchor,cursor] = new Uint32Array(e.memory.buffer, p, 4);
        return length > 0 && anchor === 0 && cursor === length;
    }''')
    proxy.evaluate('''field => {
        field.value = 'synthetic edit';
        field.dispatchEvent(new InputEvent('input', {data:'synthetic edit', bubbles:true}));
        field.dispatchEvent(new CompositionEvent('compositionstart', {bubbles:true}));
        field.dispatchEvent(new CompositionEvent('compositionend', {data:'late', bubbles:true}));
    }''')
    page.keyboard.type('ignored')
    page.wait_for_function('value => document.activeElement.value === value', arg=expected)


def check_readonly_textarea(page, session):
    page.keyboard.press('Control+a')
    page.evaluate('''text => {
        const e = cuiGallery.exports, bytes = new TextEncoder().encode(text);
        const p = e.malloc(bytes.length);
        new Uint8Array(e.memory.buffer, p, bytes.length).set(bytes);
        e.gallery_text(p, bytes.length);
        e.free(p);
        cuiGallery.render();
    }''', 'A\r\n😀B')
    page.wait_for_function('value => document.activeElement.value === value', arg='A\n😀B')
    page.locator('#textarea-readonly').check()
    check_readonly_text_projection(page, session, 'Project notes', 'A\n😀B', multiline=True)
    retired = page.locator('#cui-readonly-input').element_handle()
    page.evaluate('location.hash = "home"')
    page.wait_for_function('document.body.classList.contains("home-route")')
    assert retired.evaluate('field => !field.isConnected && field.value === ""')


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
        with sync_playwright() as p:
            options = {'headless': True}
            if args.chromium:
                options['executable_path'] = args.chromium
            browser = p.chromium.launch(**options)
            page = browser.new_page(viewport={'width':1280,'height':900})
            errors=[]
            page.on('pageerror',lambda e:errors.append(str(e)))
            page.goto(f'http://127.0.0.1:{server.server_port}/#Input')
            session=page.context.new_cdp_session(page)
            for story in ['Input','Textarea','Editor','Questionnaire']:
                page.evaluate('(story)=>location.hash=story',story)
                page.wait_for_function('(story)=>window.cuiGallery?.renderedComponent===story',arg=story)
                page.wait_for_timeout(100)
                if story=='Questionnaire':
                    choice=page.evaluate("""()=>{const e=cuiGallery.exports,r=document.querySelector('canvas').getBoundingClientRect();
                        for(let i=0;i<e.gallery_semantic_count();i++)if(e.gallery_semantic(i,0)===4)
                            return {x:r.left+e.gallery_semantic(i,1)+8,y:r.top+e.gallery_semantic(i,2)+8};}""")
                    page.mouse.click(choice['x'],choice['y'])
                    page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===1')
                    page.wait_for_timeout(150)
                box=page.evaluate('''()=>{const e=cuiGallery.exports;
                    for(let i=0;i<e.gallery_semantic_count();i++)if(e.gallery_semantic(i,0)===6&&!e.gallery_semantic(i,5)){
                        const r=document.querySelector('canvas').getBoundingClientRect();
                        return {x:r.left+e.gallery_semantic(i,1)+8,y:r.top+e.gallery_semantic(i,2)+8};}}
                ''')
                assert box, story
                page.mouse.click(box['x'],box['y'])
                page.wait_for_function('document.activeElement.id==="cui-ime-input"')
                mirror = page.locator('#accessible [role="textbox"]').first
                name = mirror.get_attribute('aria-label')
                assert name and name != 'Canvas text input', story
                if story in ('Input', 'Textarea'):
                    assert name == {'Input': 'Display name', 'Textarea': 'Project notes'}[story]
                focused = []
                named = []
                for node in session.send('Accessibility.getFullAXTree')['nodes']:
                    if node.get('role', {}).get('value') != 'textbox':
                        continue
                    label = node.get('name', {}).get('value')
                    if any(p['name'] == 'focused' and p['value']['value']
                           for p in node.get('properties', [])):
                        focused.append(label)
                    if label == name:
                        named.append(node)
                assert focused == [name] and len(named) == 1, (story, focused, named)
                assert mirror.get_attribute('aria-hidden') == 'true', story
                assert page.locator('#cui-ime-input').evaluate(
                    '(e, id) => e.previousElementSibling?.id === id', mirror.get_attribute('id'))
                page.keyboard.press('Control+a')
                length=lambda:page.evaluate('''()=>{const e=cuiGallery.exports;for(let i=0;i<e.gallery_semantic_count();i++)
                    if(e.gallery_semantic(i,0)===6&&e.gallery_semantic(i,7))return e.gallery_semantic(i,8);}''')
                before=length()
                session.send('Input.imeSetComposition',{'text':'😀é','selectionStart':2,'selectionEnd':3})
                page.wait_for_timeout(80)
                assert length()==before,(story,'preedit mutated document',before,length())
                rendered=page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>
                    new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))));}''')
                assert '😀é' in ''.join(rendered),(story,rendered,page.evaluate('({error:cuiGallery.exports.gallery_error(),editor:[0,1,2].map(i=>cuiGallery.exports.gallery_editor_stat(i)),active:document.activeElement.id})'))
                session.send('Input.insertText',{'text':'😀é'})
                page.wait_for_timeout(80)
                assert length()==6,(story,'commit duplicated',length())
                if story in ('Input', 'Textarea'):
                    active = page.locator('#cui-ime-input')
                    assert active.input_value() == '😀é', (story, active.input_value())
                    assert active.evaluate('(node) => [node.selectionStart, node.selectionEnd]') == [3, 3]
                    ax_value = next(node.get('value', {}).get('value')
                                    for node in session.send('Accessibility.getFullAXTree')['nodes']
                                    if node.get('role', {}).get('value') == 'textbox'
                                    and any(p['name'] == 'focused' and p['value']['value']
                                            for p in node.get('properties', [])))
                    assert ax_value == '😀é', (story, ax_value)
                page.keyboard.press('Control+z')
                page.wait_for_timeout(80)
                assert length()==before,(story,'undo did not restore',length(),before)
                session.send('Input.imeSetComposition',{'text':'取消','selectionStart':2,'selectionEnd':2})
                page.wait_for_timeout(50)
                session.send('Input.imeSetComposition',{'text':'','selectionStart':0,'selectionEnd':0})
                page.wait_for_timeout(50)
                assert length()==before,(story,'cancel mutated document')
                if story in ('Input', 'Textarea'):
                    check_public_value_selection(page, session, multiline=story == 'Textarea')
                if story == 'Input':
                    check_input_resize(page, session)
                elif story == 'Textarea':
                    check_textarea_word_movement(page, session)
                    check_textarea_resize(page)
                    check_textarea_pointer_resize(page)
                    check_textarea_details_layout(page)
                    check_textarea_details_scrollbar(page)
                    check_textarea_details_scrollbar(page, no_wrap=True)
                    check_readonly_textarea(page, session)
            check_input_group_typography(page)
            page.evaluate('location.hash="Form"')
            page.wait_for_function('cuiGallery.renderedComponent==="Form"')
            page.locator('#preview').scroll_into_view_if_needed()
            field = page.evaluate('''() => {
                const e = cuiGallery.exports, r = document.querySelector('canvas').getBoundingClientRect();
                for (let i=0; i<e.gallery_semantic_count(); i++)
                    if (e.gallery_semantic(i,0)===6)
                        return [r.left+e.gallery_semantic(i,1)+8, r.top+e.gallery_semantic(i,2)+8];
            }''')
            page.mouse.click(*field)
            page.wait_for_function('document.activeElement.id==="cui-ime-input" && document.activeElement.ariaLabel==="Name"')
            page.evaluate('window.previousFieldProxy = document.activeElement')
            page.keyboard.press('Tab')
            page.wait_for_function('document.activeElement.id==="cui-ime-input" && document.activeElement.ariaLabel==="Work email"')
            assert page.locator('#accessible [role="textbox"][aria-label="Name"]').get_attribute('aria-hidden') is None
            assert page.locator('#accessible [role="textbox"][aria-label="Work email"]').get_attribute('aria-hidden') == 'true'
            assert page.evaluate('''() => {
                const e = cuiGallery.exports;
                const lengths = () => Array.from({length: e.gallery_semantic_count()}, (_,i) => i)
                    .filter(i => e.gallery_semantic(i,0)===6).map(i => e.gallery_semantic(i,8));
                const before = lengths();
                const selection = () => {
                    const p = e.gallery_text_value();
                    return p ? Array.from(new Uint32Array(e.memory.buffer, p, 4).slice(2)) : [];
                };
                const rangeBefore = selection();
                const previous = window.previousFieldProxy;
                if (previous.isConnected) throw Error('Previous textbox proxy is still mounted');
                previous.dispatchEvent(new InputEvent('input', {data:'late'}));
                previous.dispatchEvent(new Event('selectionchange', {bubbles:true}));
                cuiGallery.render();
                return String(lengths()) === String(before) && String(selection()) === String(rangeBefore);
            }''')
            page.keyboard.press('Control+a')
            page.wait_for_function('document.activeElement.ariaLabel==="Work email"')
            session.send('Input.insertText', {'text': 'cui@example.com'})
            page.wait_for_function('''() => {
                const e = cuiGallery.exports;
                for (let i=0; i<e.gallery_semantic_count(); i++)
                    if (e.gallery_semantic(i,0)===6 && e.gallery_semantic(i,7))
                        return e.gallery_semantic(i,8)===15;
            }''')
            page.evaluate('location.hash="Input"')
            page.wait_for_function('cuiGallery.renderedComponent==="Input"')
            page.wait_for_timeout(100)
            box=page.evaluate("""()=>{const e=cuiGallery.exports,r=document.querySelector('canvas').getBoundingClientRect();
                for(let i=0;i<e.gallery_semantic_count();i++)if(e.gallery_semantic(i,0)===6)
                    return {x:r.left+e.gallery_semantic(i,1)+8,y:r.top+e.gallery_semantic(i,2)+8};}""")
            page.locator('#input-mode').select_option('2')
            page.wait_for_selector('#accessible [role="textbox"][aria-invalid="true"]', state='attached')
            page.mouse.click(box['x'],box['y'])
            page.wait_for_function('document.activeElement.id==="cui-ime-input"')
            proxy = page.locator('#cui-ime-input')
            assert proxy.get_attribute('aria-required') == 'true'
            assert proxy.get_attribute('aria-invalid') == 'true'
            committed = proxy.input_value()
            page.locator('#input-mode').select_option('1')
            check_readonly_text_projection(page, session, 'Display name', committed)
            assert page.locator('#cui-ime-input').count() == 0
            readonly_before=page.evaluate('cuiGallery.exports.gallery_input_selection(2)')
            # The finalized readonly configuration stops host text input. A late
            # host composition must still be rejected by the actual C reducer.
            page.evaluate("""()=>{const e=cuiGallery.exports,b=new TextEncoder().encode('読み'),p=e.malloc(b.length);
                new Uint8Array(e.memory.buffer,p,b.length).set(b);
                e.gallery_composition(0,0,0,0,0);e.gallery_composition(1,p,b.length,2,2);
                e.gallery_composition(2,p,b.length,2,2);e.free(p);}""")
            page.mouse.move(box['x']+1, box['y']+1)
            page.wait_for_timeout(80)
            assert page.evaluate('cuiGallery.exports.gallery_input_selection(2)')==readonly_before
            page.locator('#input-mode').select_option('0')
            page.wait_for_timeout(80)
            page.mouse.click(box['x'],box['y'])
            page.wait_for_function('document.activeElement.id==="cui-ime-input"')
            session.send('Input.imeSetComposition',{'text':'cancel on blur','selectionStart':3,'selectionEnd':3})
            page.wait_for_timeout(50)
            page.locator('#disabled').check()
            page.wait_for_timeout(80)
            assert page.evaluate('cuiGallery.exports.gallery_input_selection(2)')==readonly_before
            assert not errors,errors
            caret_page = browser.new_page(viewport={'width':1280,'height':900})
            caret_page.on('pageerror', lambda e: errors.append(str(e)))
            check_caret_schedule(caret_page, f'http://127.0.0.1:{server.server_port}/')
            assert not errors,errors
            browser.close()
    finally:
        server.shutdown()
    print('Native browser IME preedit/commit/cancel/undo passed for Input, Textarea, Editor and Questionnaire.')
    print('Chromium exposed the focused field once and retired the Form proxy on Tab.')
    print('Chromium exposed read-only Input and Textarea values and CUI keyboard selection.')
    print('Browser caret and backward selection reached CUI, including CRLF and same-task insertion.')
    print('Idle Input repainted at each blink edge and reset promptly after editing.')
    print('Growing Input caret and IME preedit stayed aligned on each of five resize frames.')
    print('Input Group shared scoped typography and rendered distinct hover and press fills.')
    print('Textarea soft-wrap caret placement and Alt+Arrow word selection passed.')
    print('Growing Textarea updated wrapped rows, auto-grow height and IME caret on each resize frame.')
    print('Textarea used the displayed rows for a drag queued before the resize frame.')
    print('Textarea reflowed on the first frame beside its details panel and across stacking.')

if __name__=='__main__':
    main()
