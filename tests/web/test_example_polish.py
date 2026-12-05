#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Exercise component layout, window actions, Toolbar Find and localized keyboard input."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    args = parser.parse_args()

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(**({'executable_path': args.chromium} if args.chromium else {}))
            page = browser.new_page(viewport={'width': 1280, 'height': 900})
            page.goto(f'http://127.0.0.1:{server.server_port}/#HoverCard')

            def story(name):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>window.cuiGallery?.renderedComponent===name', arg=name)

            def semantics():
                return page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_semantic_count()},(_,i)=>({i,
                        name:d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i))).trim(),
                        role:e.gallery_semantic(i,0),disabled:e.gallery_semantic(i,5),
                        b:[1,2,3,4].map(f=>e.gallery_semantic(i,f))}));}''')

            def semantic(name):
                return next(s for s in semantics() if s['name'] == name)

            def click(name, button='left'):
                b = semantic(name)['b']
                canvas = page.locator('canvas').bounding_box()
                page.mouse.click(canvas['x'] + b[0] + b[2]/2, canvas['y'] + b[1] + b[3]/2,
                                 button=button)

            def text():
                return page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===2)
                    .map(i=>d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))).join(String.fromCharCode(10));}''')

            def wait_text(value):
                page.wait_for_function('''(value)=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===2)
                    .some(i=>d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))).includes(value));}''', arg=value)

            def wait_disabled(name, disabled):
                page.wait_for_function('''({name,disabled})=>{const e=cuiGallery.exports,d=new TextDecoder();
                    for(let i=0;i<e.gallery_semantic_count();i++)if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name)
                        return Boolean(e.gallery_semantic(i,5))===disabled;return false;}''', arg={'name': name, 'disabled': disabled})

            def wait_focused(name):
                page.wait_for_function("""(name)=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(i=>
                        e.gallery_semantic(i,7)===1 &&
                        d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),
                            e.gallery_semantic_length(i)))===name);}""", arg=name)

            def wait_chrome_type(label):
                page.wait_for_function('''name => {
                    const e = cuiGallery.exports, d = new TextDecoder();
                    for (let i = 0; i < e.gallery_count(); i++) {
                        if (e.gallery_command(i,0) !== 2 || e.gallery_command(i,11) !== 20 ||
                            e.gallery_command_family(i) !== 2 || e.gallery_command(i,22) !== 2)
                            continue;
                        const bytes = new Uint8Array(e.memory.buffer, e.gallery_command_text(i),
                                                     e.gallery_command_length(i));
                        if (d.decode(bytes) === name) return true;
                    }
                    return false;
                }''', arg=label)

            story('Label')
            filename = 'Workspace release notes and team review checklist.md'
            summary = ('Review workspace settings, verify shared access, and ask the team '
                       'to approve the release notes.')
            visible_paragraph = '''source => {
                const e=cuiGallery.exports, d=new TextDecoder();
                const read=(address,length)=>d.decode(new Uint8Array(e.memory.buffer,address,length));
                return Array.from({length:e.gallery_count()},(_,i)=>i)
                    .filter(i=>e.gallery_command(i,0)===2 &&
                        read(e.gallery_command_paragraph(i),e.gallery_command_paragraph_length(i))===source)
                    .map(i=>read(e.gallery_command_text(i),e.gallery_command_length(i))).join('');
            }'''
            full_paragraph = f"source => ({visible_paragraph})(source) === source"
            rtl_preview = '123\u2028مراجعة المستند'
            rtl_alignment = '''([x,y,w,h])=>{
                const e=cuiGallery.exports,d=new TextDecoder(),runs=[];
                for(let i=0;i<e.gallery_count();i++){
                    if(e.gallery_command(i,0)!==2)continue;
                    const top=e.gallery_command(i,2);
                    if(top<y||top>=y+h)continue;
                    runs.push({value:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                        e.gallery_command_length(i))),x:e.gallery_command(i,1),w:e.gallery_command(i,3)});
                }
                const digits=runs.find(run=>run.value==='123'),marker=runs.find(run=>run.value==='…');
                return digits&&marker&&Math.abs(digits.x+digits.w-x-w)<.1
                    && Math.abs(marker.x+marker.w-digits.x)<.1;
            }'''
            wait_text(filename)
            page.wait_for_function(full_paragraph, arg=summary)
            assert page.evaluate(rtl_alignment, semantic(rtl_preview)['b'])
            assert semantic(summary)['b'][3] == 48
            assert semantic(filename)['b'][3] == 24
            snippet = page.locator('#snippet').text_content()
            assert 'cui_text_ellipsis_v2' in snippet and 'cui_text_clamp' in snippet
            wide = page.viewport_size
            page.set_viewport_size({'width': 390, 'height': wide['height']})
            page.wait_for_function('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                return Array.from({length:e.gallery_count()},(_,i)=>i)
                    .filter(i=>e.gallery_command(i,0)===2)
                    .filter(i=>d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                        e.gallery_command_length(i)))==='…').length===3;}''')
            visible = page.evaluate(visible_paragraph, summary)
            assert 0 < len(visible) < len(summary) and summary.startswith(visible), visible
            assert semantic(summary)['b'][3] == 48
            assert filename not in text()
            assert semantic(filename)['b'][3] == 24
            assert page.evaluate(rtl_alignment, semantic(rtl_preview)['b'])
            page.set_viewport_size(wide)
            wait_text(filename)
            page.wait_for_function(full_paragraph, arg=summary)

            story('HoverCard')
            click('Hover or focus here')
            page.wait_for_function('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                for(let i=0;i<e.gallery_semantic_count();i++)if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==='Profile details')return e.gallery_semantic(i,4)>30&&e.gallery_semantic(i,4)<100;return false;}''')
            painted = ' '.join(text().split())
            assert 'Alex Morgan' in painted and 'A composable floating card.' in painted, painted
            assert 30 < semantic('Profile details')['b'][3] < 100

            story('Dock')
            initial = semantic('Panel 1')['b']
            page.locator('#chrome-typography').check()
            wait_chrome_type('Panel 1')
            assert semantic('Panel 1')['b'][2] > initial[2]
            assert semantic('Panel 1')['b'][3] == initial[3]
            page.locator('#dock-title-mode').check()
            click('Toggle Explorer')
            wait_chrome_type('Explorer')
            assert semantic('Explorer')['b'][3] == 30
            assert '.panel_style = CUI_DOCK_PANEL_AUTO' in page.locator('#snippet').text_content()
            click('Panel 2')
            wait_text('Active panel: 2')

            story('StatusBar')
            base_status = semantic('Editor status')['b'][3]
            page.locator('#chrome-typography').check()
            status = 'Syncing pending workspace changes'
            wait_chrome_type(status)
            assert semantic('Editor status')['b'][3] > base_status
            center = semantic(status)
            assert '.line_height = 28' in page.locator('#snippet').text_content()
            wide = page.viewport_size
            page.set_viewport_size({'width': 390, 'height': wide['height']})
            page.wait_for_function('i => cuiGallery.exports.gallery_semantic(i,4) > 28',
                                   arg=center['i'])
            center = semantic(status)['b']
            right = semantic('Ln 42, Col 8')['b']
            assert center[0] + center[2] <= right[0]
            page.set_viewport_size(wide)
            wait_chrome_type(status)

            story('TitleBar')
            page.locator('#title-decoration').select_option('3')
            page.wait_for_function('document.querySelectorAll("#accessible [role=button]").length===3')
            assert 'Browser simulation of OS traffic lights' in text()
            assert len([s for s in semantics() if s['name'].startswith('Simulated ')]) == 3
            assert page.evaluate('''()=>{const e=cuiGallery.exports,c=document.querySelector('canvas'),ctx=c.getContext('2d');
                const colors=[[255,95,87],[254,188,46],[40,200,64]];
                return colors.every(color=>{for(let i=0;i<e.gallery_count();i++)if(e.gallery_command(i,0)===0&&
                    color.every((v,j)=>e.gallery_command(i,j+5)===v)&&e.gallery_command(i,3)===12){
                    const x=(e.gallery_command(i,1)+6)*c.width/c.clientWidth,y=(e.gallery_command(i,2)+6)*c.height/c.clientHeight;
                    const pixel=ctx.getImageData(Math.floor(x),Math.floor(y),1,1).data;
                    return color.every((v,j)=>Math.abs(pixel[j]-v)<=1);}return false;});}''')
            controls = [semantic(name)['b'] for name in
                        ('Simulated close', 'Simulated minimize', 'Simulated maximize')]
            page.locator('#chrome-typography').check()
            wait_chrome_type('CUI workspace')
            assert semantic('Window title bar')['b'][3] == 34
            assert [semantic(name)['b'] for name in
                    ('Simulated close', 'Simulated minimize', 'Simulated maximize')] == controls
            before = page.evaluate('cuiGallery.exports.gallery_title_action(1)')
            click('Simulated minimize')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(1)===n+1', arg=before)
            click('Simulated maximize')
            page.wait_for_function('cuiGallery.exports.gallery_title_action(2)>0')
            assert 'Preview: maximized' in text()
            wait_disabled('Simulated restore', False)
            click('Simulated restore')
            page.wait_for_function('cuiGallery.exports.gallery_title_action(3)>0')
            assert 'Preview: normal' in text()
            before = page.evaluate('cuiGallery.exports.gallery_title_action(4)')
            click('Simulated close')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(4)===n+1', arg=before)
            page.locator('#title-close').check()
            before = page.evaluate('cuiGallery.exports.gallery_title_action(7)')
            click('Simulated close')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(7)===n+1', arg=before)
            page.locator('#disabled').check()
            wait_disabled('Simulated minimize', True)
            before = page.evaluate('cuiGallery.exports.gallery_title_action(1)')
            assert semantic('Simulated minimize')['disabled']
            click('Simulated minimize')
            assert page.evaluate('cuiGallery.exports.gallery_title_action(1)') == before
            page.locator('#disabled').uncheck()
            wait_disabled('Simulated minimize', False)
            page.locator('#title-fullscreen').check()
            page.wait_for_function('document.querySelectorAll("#accessible [role=button]").length===0')
            assert 'native controls hidden in fullscreen' in text()

            story('Toolbar')
            assert 'Find: 2 matching lines' in text()
            base_bar = semantic('Editing toolbar')['b']
            base_save = semantic('Save')['b']
            save_type = '''() => {
                const e = cuiGallery.exports, decoder = new TextDecoder();
                for (let i = 0; i < e.gallery_count(); i++) {
                    const length = e.gallery_command_length(i);
                    if (length !== 4) continue;
                    const bytes = new Uint8Array(e.memory.buffer, e.gallery_command_text(i), length);
                    if (decoder.decode(bytes) === 'Save')
                        return [e.gallery_command(i, 11), e.gallery_command_family(i)];
                }
                return null;
            }'''
            base_type = page.evaluate(save_type)
            assert base_type[1] == 0
            page.locator('#toolbar-serif').check()
            page.wait_for_function(f'() => ({save_type})()?.[1] === 2')
            assert page.evaluate(save_type) == [base_type[0], 2]
            bar, save, find = (semantic(name)['b'] for name in ('Editing toolbar', 'Save', 'Find'))
            assert bar[3] > base_bar[3] and save[3] > base_save[3]
            assert abs((bar[1] + bar[3] / 2) - (save[1] + save[3] / 2)) < .5
            assert abs((bar[1] + bar[3] / 2) - (find[1] + find[3] / 2)) < .5
            assert 'draw_editing_toolbar' in page.locator('#snippet').text_content()
            page.locator('canvas').focus()
            page.keyboard.press('Control+f')
            page.wait_for_function('''()=>{const e=cuiGallery.exports,d=new TextDecoder();for(let i=0;i<e.gallery_semantic_count();i++)
                if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==='Find')return e.gallery_semantic(i,7)===1;return false;}''')
            before = page.evaluate('cuiGallery.exports.gallery_toolbar_activations(4)')
            page.keyboard.press('Control+a')
            page.keyboard.type('draft')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_toolbar_activations(4)>n', arg=before)
            wait_text('Find: 1 matching line')
            assert 'Find: 1 matching line' in text()
            assert 'Match: Save your draft before sharing it.' in text()
            page.keyboard.press('Control+a')
            page.keyboard.type('absent')
            wait_text('No results in this document.')
            assert 'No results in this document.' in text()
            page.keyboard.press('Control+a')
            page.keyboard.press('Backspace')
            wait_text('Find: enter a search term')
            assert 'Find: enter a search term' in text()
            page.locator('#disabled').check()
            wait_disabled('Find', True)
            before = page.evaluate('cuiGallery.exports.gallery_toolbar_activations(4)')
            click('Find')
            page.keyboard.type('find')
            assert page.evaluate('cuiGallery.exports.gallery_toolbar_activations(4)') == before
            assert 'Find: enter a search term' in text()
            page.locator('#disabled').uncheck()
            page.locator('#toolbar-serif').uncheck()
            page.wait_for_function(f'() => ({save_type})()?.[1] === 0')
            assert semantic('Editing toolbar')['b'][3] == base_bar[3]
            story('Settings')
            wait_text('Email alerts')
            description_label = 'Receive updates by email in your inbox.'
            description = page.get_by_role('group', name=description_label)
            description.wait_for(state='attached')
            recipe = Path(__file__).resolve().parents[2] / 'examples/settings_recipes/alert_description.h'
            assert page.locator('#snippet').text_content() == recipe.read_text()

            def verify_description():
                left, top, width, height = semantic(description_label)['b']
                assert width > 0 and height > 0
                assert semantic('Email alerts')['b'][1] >= top + height - 0.1
                commands = page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===2)
                        .map(i=>({
                            text:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))),
                            box:[1,2,3,4].map(f=>e.gallery_command(i,f)),
                            weight:e.gallery_command(i,22), mono:e.gallery_command(i,24)
                        }));}''')
                [emphasis] = [c for c in commands if c['text'] == 'email']
                [code] = [c for c in commands if c['text'] == 'inbox']
                assert emphasis['weight'] == 3 and code['mono'] == 1
                for command in (emphasis, code):
                    x, y, w, _ = command['box']
                    assert left - 0.1 <= x <= x + w <= left + width + 0.1
                    assert top - 0.1 <= y <= top + height + 0.1
                return width

            desktop_width = verify_description()
            page.set_viewport_size({'width': 390, 'height': 900})
            page.wait_for_function('''([name,width])=>{const e=cuiGallery.exports,d=new TextDecoder();
                for(let i=0;i<e.gallery_semantic_count();i++)if(
                    d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i))).trim()===name)
                    return e.gallery_semantic(i,3)>0 && e.gallery_semantic(i,3)<width;return false;}''',
                                   arg=[description_label, desktop_width])
            assert verify_description() < desktop_width
            page.set_viewport_size({'width': 1280, 'height': 900})
            page.wait_for_function('document.querySelector("canvas").clientWidth>600')
            checkbox = page.get_by_role('checkbox', name='Email alerts')
            initial_value = checkbox.get_attribute('aria-checked')
            page.locator('canvas').scroll_into_view_if_needed()
            click('Email alerts')
            page.wait_for_function('''(old)=>document.querySelector(
                '#accessible [role=checkbox][aria-label="Email alerts"]')?.getAttribute('aria-checked')===old;''',
                                   arg='false' if initial_value == 'true' else 'true')
            click('Search settings')
            wait_focused('Search settings')
            page.keyboard.insert_text('BÜRO')
            page.wait_for_function('''()=>document.querySelector('#accessible [aria-label="Desktop alerts"]')
                && !document.querySelector('#accessible [aria-label="Email alerts"]')''')
            assert 'Desktop alerts' in text()
            assert 'Email alerts' not in text()
            description.wait_for(state='detached')
            page.keyboard.press('Control+a')
            page.keyboard.insert_text('receive updates by email')
            description.wait_for(state='attached')
            assert 'Desktop alerts' not in text()
            page.keyboard.press('Control+a')
            page.keyboard.press('Backspace')
            wait_text('Email alerts')
            story('Combobox')
            click('Find a fruit')
            wait_focused('Find a fruit')
            page.keyboard.insert_text('ÊCHE')
            wait_text('1 matching options')
            assert semantic('Pêche blanche')['role'] == 14
            assert not any(option['name'] == 'Apple' for option in semantics())
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            wait_focused('Find a fruit')
            click('Find a fruit')
            page.wait_for_function("""()=>{const e=cuiGallery.exports,d=new TextDecoder();
                return Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(i=>
                    e.gallery_semantic(i,0)===14 && e.gallery_semantic(i,11)===1 &&
                    d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),
                        e.gallery_semantic_length(i)))==='Pêche blanche');}""")
            page.keyboard.press('Escape')
            cdp = page.context.new_cdp_session(page)

            def press_character(key):
                cdp.send('Input.dispatchKeyEvent', {'type': 'keyDown', 'key': key, 'text': key})
                cdp.send('Input.dispatchKeyEvent', {'type': 'keyUp', 'key': key})

            story('Tree')
            wait_text('C source')
            assert page.locator('#accessible [role="img"]').count() == 0
            assert page.evaluate('''()=>{const e=cuiGallery.exports;
                return Array.from({length:e.gallery_count()},(_,i)=>e.gallery_command(i,0))
                    .filter(type=>type===5).length===8;}''')
            click('docs')
            wait_focused('docs')
            page.keyboard.press('ArrowRight')
            draft = page.locator('#accessible').get_by_role('treeitem', name='Ébauche.md')
            draft.wait_for(state='attached')
            assert draft.get_attribute('aria-selected') == 'false'
            wait_text('Markdown')
            press_character('é')
            wait_focused('Ébauche.md')
            page.wait_for_function("""()=>document.querySelector(
                '#accessible [role="treeitem"][aria-label="Ébauche.md"]'
            )?.getAttribute('aria-selected')==='true'""")

            click('core.c', 'right')
            wait_focused('Inspect entry')
            assert draft.get_attribute('aria-selected') == 'true'
            page.keyboard.press('Enter')
            wait_text('Inspected: core.c')
            wait_focused('Ébauche.md')
            page.keyboard.press('Shift+F10')
            wait_focused('Inspect entry')
            page.keyboard.press('Enter')
            wait_text('Inspected: Ébauche.md')
            wait_focused('Ébauche.md')
            page.keyboard.press('ContextMenu')
            wait_focused('Inspect entry')
            page.keyboard.press('Escape')
            wait_focused('Ébauche.md')

            story('Menu')
            click('Actions')
            wait_focused('Standard')
            page.keyboard.press('e')
            wait_focused('Export')
            page.keyboard.press('ArrowRight')
            wait_focused('JSON')
            press_character('é')
            wait_focused('Édition PDF')
            wait_text('Actions invoked: 0')
            page.keyboard.press('Enter')
            wait_text('Actions invoked: 1')
            wait_focused('Actions')
            browser.close()
            print('PASS: Label ellipsis, Dock and chrome typography, HoverCard, window actions, Toolbar Find, and Settings, Combobox, Tree and Menu input')
    finally:
        server.shutdown()
        server.server_close()


if __name__ == '__main__':
    main()
