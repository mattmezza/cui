#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Gallery text input acceptance, IME, caret and keyboard behavior in Chromium."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit

TEXTS = '''()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from(
 {length:e.gallery_count()},(_,i)=>d.decode(new Uint8Array(e.memory.buffer,
 e.gallery_command_text(i),e.gallery_command_length(i))));}'''

CARET = """(field)=>{const e=cuiGallery.exports,
 [x,y,w,h]=[1,2,3,4].map(f=>e.gallery_semantic(field,f));
 for(let i=0;i<e.gallery_count();i++){
  const [type,cx,cy,cw,ch]=[0,1,2,3,4].map(f=>e.gallery_command(i,f));
  if(type===0 && cw===1 && ch>1 && e.gallery_command(i,8)>0 &&
     cx>=x && cx+cw<=x+w && cy>=y && cy+ch<=y+h) return true;
 }
 return false;
}"""


def check_caret(audit, name, *, readonly=None):
    page = audit.page
    field = audit.target(name, 6)
    assert not page.evaluate(CARET, field['i'])
    point = audit.point(field, .25, .1 if field['f'][29] else .5)
    page.emulate_media(reduced_motion='no-preference')
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.activeElement.id === "cui-ime-input"')
    assert page.evaluate(CARET, field['i']), f'{name}: missing caret on focus'
    page.wait_for_function(f'i=>!({CARET})(i)', arg=field['i'])
    page.keyboard.press('Home')
    page.wait_for_function(CARET, arg=field['i'], timeout=400)
    page.emulate_media(reduced_motion='reduce')
    page.wait_for_function('cuiGallery.renderedReducedMotion')
    page.wait_for_timeout(650)
    assert page.evaluate(CARET, field['i']), f'{name}: reduced motion hid the caret'

    page.locator('#density').focus()
    page.wait_for_function('i=>cuiGallery.exports.gallery_semantic(i,7)===0', arg=field['i'])
    assert not page.evaluate(CARET, field['i']), f'{name}: caret persisted after blur'

    if readonly:
        audit.configure(*readonly)
        page.mouse.click(point['x'], point['y'])
        page.wait_for_function('''i=>{const e=cuiGallery.exports;
            return e.gallery_semantic(i,7)===1 && e.gallery_semantic(i,26)===1;}''', arg=field['i'])
        assert not page.evaluate(CARET, field['i']), f'{name}: read-only field drew a caret'
    else:
        page.mouse.click(point['x'], point['y'])
        page.wait_for_function(CARET, arg=field['i'])
        audit.configure('disabled', True)
        assert audit.value(field, 5) == 1
        assert not page.evaluate(CARET, field['i']), f'{name}: disabled field drew a caret'

def check_otp_caret(audit):
    page = audit.page
    audit.route('OtpInput')
    field = audit.target('Verification code', 6)
    visible = 'cuiGallery.exports.gallery_otp_cursor() === 1'
    assert not page.evaluate(visible)
    page.emulate_media(reduced_motion='no-preference')
    point = audit.point(field, .1)
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function(visible)
    page.wait_for_function(f'!({visible})')
    page.emulate_media(reduced_motion='reduce')
    page.wait_for_function(f'cuiGallery.renderedReducedMotion && ({visible})')
    assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
    page.wait_for_timeout(650)
    assert page.evaluate(visible)
    page.locator('#density').focus()
    page.wait_for_function(f'!({visible})')

def check_numeric_keys(audit):
    audit.route('NumberInput')
    page = audit.page
    field = audit.target('Quantity', 6)
    point = audit.point(field)
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function(
        'i=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=field['i'])
    page.keyboard.press('Control+a')
    audit.session.send('Input.insertText', {'text': '12.5'})
    controlled = f'value=>({TEXTS})().includes("Controlled value: " + value)'
    page.wait_for_function(controlled, arg='12.50')
    page.keyboard.press('End')
    page.keyboard.press('Control+ArrowLeft')
    page.keyboard.press('Control+Shift+ArrowRight')
    audit.session.send('Input.insertText', {'text': '7'})
    page.wait_for_function(controlled, arg='7.00')
    page.keyboard.press('ArrowUp')
    page.wait_for_function(controlled, arg='8.00')

def check_multiline_keys(audit, label, stat, cursor, anchor, length):
    page = audit.page
    field = audit.target(label, 6)
    point = audit.point(field, .25, .1)
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.activeElement.id === "cui-ime-input"')
    selection = f'''([anchor, cursor])=>{{
        const read = cuiGallery.exports.{stat};
        return read({anchor})===anchor && read({cursor})===cursor;
    }}'''
    size = page.evaluate(f'cuiGallery.exports.{stat}({length})')
    page.keyboard.press('Meta+a')
    page.wait_for_function(selection, arg=[0, size])
    audit.session.send('Input.insertText', {'text': 'alpha beta'})
    page.wait_for_function(selection, arg=[10, 10])
    page.keyboard.press('Enter')
    page.wait_for_function(selection, arg=[11, 11])
    audit.session.send('Input.insertText', {'text': 'one two'})
    page.wait_for_function(selection, arg=[18, 18])
    page.keyboard.press('Meta+ArrowUp')
    page.wait_for_function(selection, arg=[0, 0])
    page.keyboard.press('ArrowRight')
    page.wait_for_function(selection, arg=[1, 1])
    page.keyboard.press('Meta+Shift+ArrowRight')
    page.wait_for_function(selection, arg=[1, 10])
    page.keyboard.press('Meta+ArrowLeft')
    page.wait_for_function(selection, arg=[0, 0])
    page.keyboard.press('Meta+Shift+ArrowDown')
    page.wait_for_function(selection, arg=[0, 18])
    page.locator('#density').focus()
    page.wait_for_function('i=>cuiGallery.exports.gallery_semantic(i,7)===0', arg=field['i'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1',0), partial(Handler,directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever,daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(headless=True, **({'executable_path':args.chromium} if args.chromium else {}))
            audit = Audit(browser, f'http://127.0.0.1:{server.server_port}')
            audit.route('Input')
            audit.configure('input-mode',3)
            field = audit.target('Display name',6)
            point = audit.point(field,.25,.5)
            audit.page.mouse.click(point['x'],point['y'])
            audit.page.wait_for_function('document.activeElement.id === "cui-ime-input"')
            audit.page.keyboard.press('Control+a')
            audit.session.send('Input.insertText',{'text':'Ada'})
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===3')
            audit.session.send('Input.insertText',{'text':'7'})
            audit.page.wait_for_function('('+TEXTS+ ')().includes("Number rejected; your name is unchanged.")')
            assert audit.page.evaluate('cuiGallery.exports.gallery_input_selection(2)') == 3
            assert 'Ada' in audit.texts()
            audit.session.send('Input.insertText',{'text':'é'})
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===5')
            assert 'Adaé' in audit.texts()
            assert 'Names can contain Unicode text, but no digits.' in audit.texts()
            # Native browser provisional text is validated without changing the committed document.
            audit.session.send('Input.imeSetComposition',{'text':'9','selectionStart':1,'selectionEnd':1})
            audit.page.wait_for_function('('+TEXTS+ ')().includes("Number rejected; your name is unchanged.")')
            assert audit.page.evaluate('cuiGallery.exports.gallery_input_selection(2)') == 5
            audit.session.send('Input.imeSetComposition',{'text':'','selectionStart':0,'selectionEnd':0})
            audit.session.send('Input.insertText',{'text':'X'})
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===6')
            assert 'AdaéX' in audit.texts()
            # Legacy editable mode removes the example predicate and accepts the same digit.
            audit.configure('input-mode',0)
            audit.page.wait_for_function('!('+TEXTS+ ')().some(text => text.startsWith("Names can") || text.startsWith("Number rejected"))')
            field = audit.target('Display name',6)
            point = audit.point(field,.9,.5)
            audit.page.mouse.click(point['x'],point['y'])
            audit.page.wait_for_function('document.activeElement.id === "cui-ime-input"')
            audit.page.keyboard.press('End')
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===cuiGallery.exports.gallery_input_selection(2)')
            audit.session.send('Input.insertText',{'text':'7'})
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===7')
            assert 'AdaéX7' in audit.texts()
            audit.page.keyboard.press('Meta+ArrowLeft')
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===0')
            audit.page.keyboard.press('Meta+Shift+ArrowRight')
            audit.page.wait_for_function('''()=>{const e=cuiGallery.exports;
                return e.gallery_input_selection(0)===0 && e.gallery_input_selection(1)===7;}''')
            before_mobile = audit.page.evaluate('cuiGallery.frame')
            audit.page.set_viewport_size({'width':390,'height':900})
            audit.page.wait_for_function('(frame)=>cuiGallery.frame>frame',arg=before_mobile)
            audit.configure('input-mode',3)
            field = audit.target('Display name',6)
            point = audit.point(field,.5,.5)
            audit.page.mouse.click(point['x'],point['y'])
            audit.page.wait_for_function('document.activeElement.id === "cui-ime-input"')
            audit.page.keyboard.press('Control+a')
            audit.session.send('Input.insertText',{'text':'Ada'})
            audit.page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===3')
            audit.session.send('Input.insertText',{'text':'7'})
            audit.page.wait_for_function('('+TEXTS+ ')().join(" ").includes("Number rejected;")')
            assert audit.page.evaluate('cuiGallery.exports.gallery_input_selection(2)') == 3
            width = audit.page.locator('canvas').bounding_box()['width']
            painted = audit.page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>({type:e.gallery_command(i,0),x:e.gallery_command(i,1),w:e.gallery_command(i,3)})).filter(c=>c.type===2);}''')
            assert all(c['x']>=0 and c['x']+c['w']<=width+.5 for c in painted),(width,painted)
            guides = audit.page.locator('#component-guides a').all_text_contents()
            assert any('acceptance' in g.lower() for g in guides),guides
            assert any('normalization' in g.lower() for g in guides),guides
            audit.route('Button')
            audit.route('Input')
            check_caret(audit, 'Display name', readonly=('input-mode', 1))
            audit.page.set_viewport_size({'width':1280,'height':900})
            audit.route('Textarea')
            check_multiline_keys(audit, 'Project notes', 'gallery_textarea_stats', 2, 3, 0)
            check_caret(audit, 'Project notes', readonly=('textarea-readonly', True))
            audit.route('Editor')
            check_multiline_keys(audit, 'C code editor', 'gallery_editor_stat', 0, 1, 2)
            check_caret(audit, 'C code editor')
            check_numeric_keys(audit)
            check_otp_caret(audit)
            assert not audit.errors,audit.errors
            assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
            browser.close()
    finally:
        server.shutdown()
    print('Gallery input acceptance, IME, caret and text keyboard checks PASS')

if __name__ == '__main__':
    main()
