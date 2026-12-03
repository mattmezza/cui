#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Drive Chromium shortcut and direct clipboard actions against the WASM gallery."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit


def focus_field(audit, name=None, readonly=False):
    field = audit.target(name, 6)
    point = audit.point(field, .25, .2)
    audit.page.mouse.click(point['x'], point['y'])
    audit.page.wait_for_function(
        'i=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=field['i'])
    target = 'cui-readonly-input' if readonly else 'cui-ime-input'
    audit.page.wait_for_function('id=>document.activeElement.id===id', arg=target)
    assert audit.page.locator(f'#{target}').evaluate('field=>field.readOnly') == readonly


def read_clipboard(page):
    return page.evaluate('navigator.clipboard.readText()')


def write_clipboard(page, value):
    page.evaluate('value=>navigator.clipboard.writeText(value)', value)


def expect_length(page, stat, expected):
    page.wait_for_function(f'n=>cuiGallery.exports.{stat}===n', arg=len(expected.encode()))


def browser_paste(audit):
    # Blink dispatches a trusted browser editing command without a Ctrl/Meta+V.
    audit.session.send('Input.dispatchKeyEvent', {
        'type': 'rawKeyDown', 'key': 'Unidentified', 'commands': ['Paste'],
    })


def check_direct_clipboard(audit):
    page = audit.page
    stat = 'gallery_input_selection(2)'
    audit.route('Input')
    focus_field(audit, 'Display name')
    proxy = page.locator('#cui-ime-input')
    page.keyboard.press('Control+a')
    phrase = 'A e\u0301👩‍💻 Z'
    selection = 'e\u0301👩‍💻'
    write_clipboard(page, phrase)
    browser_paste(audit)
    expect_length(page, stat, phrase)
    assert proxy.input_value() == phrase
    write_clipboard(page, 'clipboard sentinel')
    proxy.evaluate("""(field, selection) => {
        const start = field.value.indexOf(selection);
        field.setSelectionRange(start, start + selection.length, 'backward');
        document.execCommand('copy');
    }""", selection)
    assert read_clipboard(page) == selection and proxy.input_value() == phrase
    proxy.evaluate("""(field) => field.dispatchEvent(new ClipboardEvent('cut', {
        bubbles: true, cancelable: true, clipboardData: new DataTransfer()
    }))""")
    assert proxy.input_value() == phrase
    write_clipboard(page, 'clipboard sentinel')
    proxy.evaluate("() => document.execCommand('cut')")
    expect_length(page, stat, 'A  Z')
    assert proxy.input_value() == 'A  Z' and read_clipboard(page) == selection
    page.keyboard.press('Control+z')
    expect_length(page, stat, phrase)
    assert proxy.input_value() == phrase

    page.keyboard.press('Control+a')
    write_clipboard(page, '')
    browser_paste(audit)
    assert proxy.input_value() == phrase

    audit.configure('input-mode', 1)
    focus_field(audit, 'Display name', readonly=True)
    page.keyboard.press('Control+a')
    write_clipboard(page, 'readonly clipboard sentinel')
    page.evaluate("document.execCommand('copy')")
    assert read_clipboard(page) == phrase
    page.evaluate("document.execCommand('cut')")
    assert page.locator('#cui-readonly-input').input_value() == phrase

    audit.configure('input-mode', 4)
    focus_field(audit)
    write_clipboard(page, 'private text')
    page.keyboard.press('Control+a')
    page.keyboard.press('Control+v')
    expect_length(page, stat, 'private text')
    write_clipboard(page, 'protected clipboard sentinel')
    page.evaluate("document.execCommand('cut')")
    assert read_clipboard(page) == 'protected clipboard sentinel'
    expect_length(page, stat, 'private text')

    audit.route('Textarea')
    focus_field(audit)
    page.keyboard.press('Control+a')
    value = 'first\ncafé\n😀 last'
    write_clipboard(page, value)
    browser_paste(audit)
    expect_length(page, 'gallery_textarea_stats(0)', value)
    write_clipboard(page, 'new\n')
    proxy.evaluate("(field) => field.setSelectionRange(6, 11, 'backward')")
    browser_paste(audit)
    expect_length(page, 'gallery_textarea_stats(0)', 'first\nnew\n😀 last')
    assert proxy.input_value() == 'first\nnew\n😀 last'


def round_trip(audit, component, name, stat, value):
    audit.route(component)
    focus_field(audit, name)
    page = audit.page
    press = page.keyboard.press
    write_clipboard(page, value)
    press('Control+a')
    press('Control+v')
    expect_length(page, stat, value)
    assert page.locator('#cui-ime-input').input_value() == value, component
    write_clipboard(page, 'clipboard sentinel')
    press('Control+a')
    press('Control+c')
    assert read_clipboard(page) == value
    expect_length(page, stat, value)
    write_clipboard(page, 'clipboard sentinel')
    press('Control+x')
    expect_length(page, stat, '')
    assert read_clipboard(page) == value
    press('Control+z')
    expect_length(page, stat, value)
    return value


def check_input(audit):
    stat = 'gallery_input_selection(2)'
    value = round_trip(audit, 'Input', 'Display name', stat, 'é😀 alpha')
    page = audit.page
    press = page.keyboard.press
    selection = """([anchor,caret])=>{
        const get=cuiGallery.exports.gallery_input_selection;
        return get(0)===anchor&&get(1)===caret;
    }"""
    press('Home')
    page.wait_for_function(selection, arg=[0, 0])
    press('End')
    page.wait_for_function(selection, arg=[12, 12])
    press('Control+ArrowLeft')
    page.wait_for_function(selection, arg=[7, 7])
    press('Control+Shift+ArrowRight')
    page.wait_for_function(selection, arg=[7, 12])
    press('Control+c')
    assert read_clipboard(page) == 'alpha'
    for refused in ('', 'é' * 40_000, 'b' * 2048):
        write_clipboard(page, refused)
        press('Control+a')
        press('Control+v')
        expect_length(page, stat, value)
        assert value in audit.texts()
    audit.configure('input-mode', 1)
    focus_field(audit, 'Display name', readonly=True)
    write_clipboard(page, 'clipboard sentinel')
    press('Control+a')
    press('Control+c')
    assert read_clipboard(page) == value
    press('Control+x')
    press('Control+v')
    expect_length(page, stat, value)
    assert value in audit.texts()

    audit.configure('input-mode', 4)
    focus_field(audit)
    press('Control+a')
    write_clipboard(page, 'masked é😀')
    press('Control+v')
    expect_length(page, stat, 'masked é😀')
    press('Control+a')
    write_clipboard(page, 'clipboard sentinel')
    press('Control+c')
    press('Control+x')
    expect_length(page, stat, 'masked é😀')
    assert read_clipboard(page) == 'clipboard sentinel'
    assert page.locator('#cui-ime-input').input_value() == ''


def check_editor_ranges(audit):
    stat = 'gallery_editor_stat(2)'
    value = 'one\ntwo\nend'
    page = audit.page
    press = page.keyboard.press
    press('Control+a')
    write_clipboard(page, value)
    press('Control+v')
    expect_length(page, stat, value)
    press('Control+Home')
    for count in (2, 3):
        press('Control+Alt+ArrowDown')
        page.wait_for_function('n=>cuiGallery.exports.gallery_editor_stat(13)===n', arg=count)
    press('Shift+End')
    write_clipboard(page, 'clipboard sentinel')
    press('Control+x')
    expect_length(page, stat, '\n\n')
    assert read_clipboard(page) == value
    restored = 'red\nfox\nsky'
    write_clipboard(page, restored)
    press('Control+v')
    expect_length(page, stat, restored)
    press('Escape')
    press('Control+a')
    write_clipboard(page, 'clipboard sentinel')
    press('Control+c')
    assert read_clipboard(page) == restored


def check_compound_fields(audit):
    page = audit.page
    for component, field, value, paint in (
        ('Input Group', None, 'clipboard-address', 'clipboard-address'),
        ('Form', 'Name', 'Clipboard name', 'Clipboard name'),
        ('Form', 'Work email', 'ada@example.com', 'ada@example.com'),
        ('Toolbar', None, 'Find clipboard', 'Find clipboard'),
        ('Command', None, 'switch', 'Switch workspace'),
        ('Combobox', None, 'Ban', 'Banana'),
    ):
        audit.route(component)
        focus_field(audit, field)
        write_clipboard(page, value)
        page.keyboard.press('Control+a')
        page.keyboard.press('Control+v')
        assert paint in audit.texts(), (component, audit.texts())
        if component == 'Command':
            proxy = page.locator('#cui-ime-input')
            assert proxy.input_value() == value
            proxy.evaluate("(field) => field.setSelectionRange(1, 3, 'backward')")
            page.wait_for_function("""() => {
                const e = cuiGallery.exports, address = e.gallery_text_value();
                if (!address) return false;
                const value = new Uint32Array(e.memory.buffer, address, 4);
                return value[1] === 6 && value[2] === 3 && value[3] === 1;
            }""")
        write_clipboard(page, 'clipboard sentinel')
        page.keyboard.press('Control+a')
        page.keyboard.press('Control+c')
        assert read_clipboard(page) == value, component


def check_number(audit):
    page = audit.page
    audit.route('NumberInput')
    focus_field(audit, 'Quantity')
    press = page.keyboard.press
    write_clipboard(page, '12.50')
    press('Control+a')
    press('Control+v')
    assert 'Controlled value: 12.50' in audit.texts()
    assert '12.50' in audit.texts()
    press('Control+a')
    write_clipboard(page, '12x')
    press('Control+v')
    assert '12.50' in audit.texts()
    write_clipboard(page, 'invalid direct paste')
    browser_paste(audit)
    assert page.locator('#cui-ime-input').input_value() == '12.50'
    press('Control+x')
    assert read_clipboard(page) == '12.50'
    assert '12.50' not in audit.texts()
    assert 'Controlled value: 12.50' in audit.texts()

    proxy = page.locator('#cui-ime-input')
    proxy.evaluate('field=>window.lastQuantityField=field')

    def replace(value):
        frame = page.evaluate('cuiGallery.frame')
        proxy.evaluate('(field,value)=>{field.value=value;'
                       'field.dispatchEvent(new Event("input",{bubbles:true,composed:true}));}',
                       value)
        page.wait_for_function('previous=>cuiGallery.frame>previous', arg=frame)

    replace('１５.７５')
    assert proxy.input_value() == '15.75'
    assert 'Controlled value: 15.75' in audit.texts()
    proxy.evaluate("field=>field.setSelectionRange(1, 4, 'backward')")
    page.wait_for_function('''() => {
        const e = cuiGallery.exports, address = e.gallery_text_value();
        if (!address) return false;
        const value = new Uint32Array(e.memory.buffer, address, 4);
        return value[1] === 5 && value[2] === 4 && value[3] === 1;
    }''')
    replace('1e2')
    assert proxy.input_value() == '15.75'
    assert proxy.evaluate('field => [field.selectionStart,field.selectionEnd,field.selectionDirection]') == [1, 4, 'backward']
    replace('102')
    assert 'Controlled value: 102.00' in audit.texts()
    press('Enter')
    page.wait_for_function("document.activeElement.value === '100'")
    assert 'Controlled value: 100.00' in audit.texts()
    audit.configure('disabled', True)
    page.wait_for_function('!document.querySelector("#cui-ime-input")')
    page.evaluate('''() => {
        lastQuantityField.value = '55';
        lastQuantityField.dispatchEvent(new Event('input',{bubbles:true}));
    }''')
    assert 'Controlled value: 100.00' in audit.texts()


def check_dom_input(page):
    # A normal HTML field still gets the browser's ordinary clipboard behavior.
    page.evaluate("""() => {
        const input = document.createElement('input');
        input.id = 'clipboard-test';
        document.body.append(input);
        input.focus({preventScroll:true});
    }""")
    write_clipboard(page, 'ordinary DOM input')
    page.keyboard.press('Control+v')
    assert page.locator('#clipboard-test').input_value() == 'ordinary DOM input'
    page.keyboard.press('Control+a')
    page.keyboard.press('Control+x')
    assert page.locator('#clipboard-test').input_value() == ''
    assert read_clipboard(page) == 'ordinary DOM input'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

    with ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=args.directory.resolve())) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            with sync_playwright() as playwright:
                launch = {'executable_path': args.chromium} if args.chromium else {}
                browser = playwright.chromium.launch(headless=True, **launch)
                audit = Audit(browser, f'http://127.0.0.1:{server.server_port}')
                audit.page.context.grant_permissions(['clipboard-read', 'clipboard-write'])
                check_direct_clipboard(audit)
                check_input(audit)
                round_trip(audit, 'Textarea', None, 'gallery_textarea_stats(0)', 'café\n😀 row')
                round_trip(audit, 'Editor', 'C code editor', 'gallery_editor_stat(2)', 'éclair\n😀 code')
                check_editor_ranges(audit)
                check_compound_fields(audit)
                check_number(audit)
                check_dom_input(audit.page)
                assert not audit.errors, audit.errors
                browser.close()
        finally:
            server.shutdown()
    print('WASM gallery shortcut and direct clipboard, readonly and masked input, and ordinary DOM editing: PASS')


if __name__ == '__main__':
    main()
