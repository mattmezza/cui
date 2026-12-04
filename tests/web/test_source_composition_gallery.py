#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""WASM Label wrapping and privacy, plus composed Empty typography and actions."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit


def wrapping_rows(commands, caption):
    clip_push, clip_pop = 3, 4
    caption_index = next(i for i, (_, text, _, _) in enumerate(commands) if text == caption)
    depth = 0
    rows = []
    kind, _, clip_top, clip_height = commands[caption_index + 1]
    assert kind == clip_push and clip_height > 0, commands
    for kind, text, y, height in commands[caption_index + 1:]:
        if kind == clip_push:
            depth += 1
        elif kind == clip_pop:
            depth -= 1
            if depth == 0:
                return rows
        elif text:
            assert y >= clip_top and y + height <= clip_top + clip_height + 1, commands
            rows.append(text)
    raise AssertionError(f'Unclosed wrapping example: {caption}')


def assert_empty_text_fits(a):
    bounds = a.page.evaluate("""()=>{
        const e=cuiGallery.exports, canvas=document.querySelector('canvas');
        const decoder=new TextDecoder();
        const text=Array.from({length:e.gallery_count()},(_,i)=>i)
            .filter(i=>e.gallery_command(i,0)===2 && e.gallery_command(i,8)>0)
            .map(i=>({text:decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i),e.gallery_command_length(i))),
                x:e.gallery_command(i,1),y:e.gallery_command(i,2),
                width:e.gallery_command(i,3),height:e.gallery_command(i,4),
                font:e.gallery_command(i,11)}));
        return {width:canvas.clientWidth,height:canvas.clientHeight,text};
    }""")
    assert bounds['text'], bounds
    assert any(t['text'].startswith('Projects created:') for t in bounds['text']), bounds
    for text in bounds['text']:
        assert text['x'] >= 0 and text['y'] >= 0, text
        assert text['x'] + text['width'] <= bounds['width'] + 1, (text, bounds)
        assert text['y'] + text['height'] <= bounds['height'] + 1, (text, bounds)
    return bounds

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            for width in (1280, 390):
                a = Audit(browser, f'http://127.0.0.1:{server.server_port}')
                a.page.set_viewport_size({'width': width, 'height': 900})
                a.route('Label')
                commands = a.page.evaluate("""() => {
                    const e=cuiGallery.exports, d=new TextDecoder();
                    return Array.from({length:e.gallery_count()}, (_,i) => [
                        e.gallery_command(i,0),
                        d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                            e.gallery_command_length(i))),
                        e.gallery_command(i,2),e.gallery_command(i,4)]);
                }""")
                rows = [text for _, text, _, _ in commands if text]
                text = ''.join(rows)
                word_rows = wrapping_rows(commands, 'Word wrapping')
                anywhere_rows = wrapping_rows(commands, 'Break anywhere')
                assert ''.join(word_rows) == ''.join(anywhere_rows) == 'Sync workspace now', rows
                assert word_rows[0] == 'Sync ' and anywhere_rows[0].startswith('Sync w'), rows
                names = [s['name'] for s in a.snapshot()]
                assert 'Workspace Ready to collaborate' in text
                assert 'CAFÉ and café' in text
                assert 'Private workspace' not in text and 'Private workspace' not in names
                assert any(name and set(name) == {'•'} for name in names), names
                assert a.page.locator('#scrollbar-policy').is_hidden()
                snippet = a.page.locator('#snippet').text_content()
                assert 'cui_label_source' in snippet and 'CUI_TEXT_WRAP_ANYWHERE' in snippet
                a.route('Empty')
                assert 'No projects yet' in ''.join(a.texts())
                assert 'Projects created: 0' in ''.join(a.texts())
                assert_empty_text_fits(a)
                button = a.target('Create project', 1)
                assert button['f'][3] > 0 and button['f'][4] > 0
                a.tap(button)
                a.page.wait_for_function("()=>document.querySelector('#preview-note').textContent.length>0")
                assert 'Projects created: 1' in ''.join(a.texts())
                assert_empty_text_fits(a)
                a.page.keyboard.press('Enter')
                a.page.wait_for_timeout(80)
                assert 'Projects created: 2' in ''.join(a.texts())
                normal = assert_empty_text_fits(a)
                a.configure('status-large-type', True)
                large = assert_empty_text_fits(a)
                action = next(i for i, row in enumerate(large['text'])
                              if row['text'] == 'Create project')
                literal_rows = large['text'][:action]
                assert len(large['text']) > len(normal['text']), large
                assert literal_rows and all(row['font'] == 24 and row['height'] == 32
                                            for row in literal_rows), literal_rows
                assert all(abs(row['x'] + row['width'] / 2 - large['width'] / 2) <= 1
                           for row in literal_rows), literal_rows
                assert 'cui_set_text_defaults_v2' in a.page.locator('#snippet').text_content()
                a.tap(a.target('Create project', 1))
                assert 'Projects created: 3' in ''.join(a.texts())
                a.configure('disabled', True)
                a.tap(a.target('Create project', 1))
                a.page.keyboard.press('Enter')
                a.page.wait_for_timeout(80)
                assert 'Projects created: 3' in ''.join(a.texts())
                assert_empty_text_fits(a)
                assert 'cui_empty_ex' in a.page.locator('#snippet').text_content()
                assert a.page.locator('#scrollbar-policy').is_hidden()
                assert not a.errors, a.errors
                a.page.close()
                print(f'PASS: Label wrapping and privacy, Empty pointer/keyboard/disabled actions at {width}px', flush=True)
            browser.close()
    finally:
        server.shutdown()


if __name__ == '__main__':
    main()
