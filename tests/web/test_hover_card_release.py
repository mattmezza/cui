#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual-WASM HoverCard policies through browser mouse, keyboard and touch input."""
import argparse
import re
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import expect, sync_playwright
from test_questionnaire_progress_gallery import compile_usage


SEMANTIC_BOUNDS = '''name=>{const e=cuiGallery.exports,d=new TextDecoder();
    for(let i=0;i<e.gallery_semantic_count();i++){
        if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),
                                  e.gallery_semantic_length(i)))===name)
            return [1,2,3,4].map(f=>e.gallery_semantic(i,f));
    }
    return null;
}'''
FOCUSED = '''name=>{const e=cuiGallery.exports,d=new TextDecoder();
    for(let i=0;i<e.gallery_semantic_count();i++){
        if(e.gallery_semantic(i,7)&&
           d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),
                                   e.gallery_semantic_length(i)))===name)
            return true;
    }
    return false;
}'''
DRAW_TEXT = '''value=>{const e=cuiGallery.exports,d=new TextDecoder();
    for(let i=0;i<e.gallery_count();i++)
        if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                 e.gallery_command_length(i)))===value)
            return true;
    return false;
}'''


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
            browser = p.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            page = browser.new_page(viewport={'width': 1280, 'height': 1000}, has_touch=True)
            errors = []
            page.on('pageerror', lambda error: errors.append(str(error)))
            page.goto(f'http://127.0.0.1:{server.server_port}/#HoverCard')
            page.wait_for_function('window.cuiGallery?.renderedComponent==="HoverCard"')
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('canvas').scroll_into_view_if_needed()
            cdp = page.context.new_cdp_session(page)
            trigger = page.locator('#accessible button[aria-label="Hover or focus here"]')
            card = page.locator('#accessible [role="group"][aria-label="Profile details"]')

            def wait_open(value):
                page.wait_for_function('(v)=>Boolean(cuiGallery.exports.gallery_hover_state(2))===v', arg=value)

            def bounds(name):
                return page.evaluate(SEMANTIC_BOUNDS, name)

            def point(name):
                b = bounds(name)
                assert b, name
                canvas = page.locator('canvas').bounding_box()
                return {'x': canvas['x']+b[0]+b[2]/2, 'y': canvas['y']+b[1]+b[3]/2}

            def outside():
                c = page.locator('canvas').bounding_box()
                return {'x': c['x']+c['width']-8, 'y': c['y']+c['height']-8}

            def click(name):
                page.mouse.click(**point(name))

            def policy(value):
                page.locator('#hover-policy').select_option(str(value))
                marker = (r'cui_begin_hover_card\(|CUI_HOVER_CARD_DESKTOP_HOVER',
                          r'CUI_HOVER_CARD_TAP_TOGGLE[\s\S]*CUI_HOVER_CARD_RELEASE_LEGACY',
                          'CUI_HOVER_CARD_RELEASE_RAW_PRIMARY')[value]
                expect(page.locator('#snippet')).to_contain_text(re.compile(marker))
                wait_open(False)

            def touch(kind, points):
                cdp.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': points})
                page.wait_for_timeout(60)

            page.mouse.move(**point('Hover or focus here'))
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Profile details")?.[3]>30''')
            assert trigger.get_attribute('aria-expanded') is None
            page.locator('canvas').focus()
            page.locator('header .brand').hover()
            page.locator('header .brand').focus()
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Profile details")''')

            # Switching the policy changes the closed trigger's semantic capability.
            mounted_trigger = trigger.element_handle()
            policy(1)
            expect(trigger).to_have_attribute('aria-expanded', 'false')
            assert trigger.get_attribute('aria-controls') is None
            policy(0)
            page.wait_for_function("e=>!e.hasAttribute('aria-expanded')", arg=mounted_trigger)
            assert trigger.evaluate('(current, before)=>current===before', mounted_trigger)
            assert trigger.get_attribute('aria-controls') is None and not card.count()
            mounted_trigger.dispose()

            # Strict tap keeps inside-down / far-outside-up; raw policy closes it.
            for mode in (1, 2):
                policy(mode)
                compile_usage(page.locator('#snippet').inner_text())
                click('Hover or focus here')
                wait_open(True)
                assert page.evaluate('cuiGallery.exports.gallery_hover_state(7)') == 1
                before = page.evaluate('cuiGallery.exports.gallery_hover_state(6)')
                page.mouse.move(**point('Profile details'))
                page.mouse.down()
                page.mouse.move(**outside(), steps=5)
                page.mouse.up()
                wait_open(mode == 1)
                assert page.evaluate('cuiGallery.exports.gallery_hover_state(6)') == before + (mode == 2)
                if mode == 1:
                    page.keyboard.press('Escape')
                    wait_open(False)

            # A DOM accessibility activation uses the normal C Button path.
            assert trigger.get_attribute('aria-expanded') == 'false'
            assert trigger.get_attribute('aria-controls') is None
            trigger.evaluate('button=>button.click()')
            wait_open(True)
            assert trigger.get_attribute('aria-expanded') == 'true'
            assert trigger.get_attribute('aria-haspopup') is None
            assert trigger.get_attribute('aria-controls') == card.get_attribute('id')
            trigger.evaluate('button=>button.click()')
            wait_open(False)
            assert trigger.get_attribute('aria-expanded') == 'false'
            assert trigger.get_attribute('aria-controls') is None

            # Accepted trigger toggles exactly once; inside release preserves content.
            click('Hover or focus here')
            wait_open(True)
            click('Profile details')
            wait_open(True)
            click('Hover or focus here')
            wait_open(False)
            page.keyboard.press('Enter')
            wait_open(True)
            page.keyboard.press('Escape')
            wait_open(False)

            # Real CDP touch activation and outside tap use the same raw C path.
            t = {'id': 1, **point('Hover or focus here')}
            touch('touchStart', [t])
            touch('touchEnd', [])
            wait_open(True)
            t = {'id': 2, **outside()}
            touch('touchStart', [t])
            touch('touchEnd', [])
            wait_open(False)

            def card_height(minimum, maximum):
                page.wait_for_function(f'''([lo, hi])=>{{
                    const card=({SEMANTIC_BOUNDS})('Profile details');
                    return card && card[3] > lo && card[3] < hi;
                }}''', arg=[minimum, maximum])
                return bounds('Profile details')[3]

            def wrapped_content_fits():
                x, y, w, h = bounds('Profile details')
                canvas = page.locator('canvas').bounding_box()
                assert x >= 0 and y >= 0 and x + w <= canvas['width'] + .1
                assert y + h <= canvas['height'] + .1
                lines = page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return Array.from({length:e.gallery_count()},(_,i)=>i)
                        .filter(i=>e.gallery_command(i,0)===2)
                        .map(i=>[d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                       e.gallery_command_length(i))),
                                 ...[1,2,3,4].map(f=>e.gallery_command(i,f))]);}''')
                profile = [line for line in lines if line[0] != 'Hover or focus here']
                assert len(profile) >= 3 and profile[0][0] == 'Alex Morgan', profile
                body = ' '.join(line[0] for line in profile[1:])
                assert body == ('Alex designs tools for teams and keeps a notebook full of '
                                'ideas from the people who use them.'), profile
                for _, tx, ty, tw, th in profile:
                    assert tx >= x and ty >= y and tx + tw <= x + w + .1
                    assert ty + th < y + h

            # Update the body while the same tap-open card is still visible.
            click('Hover or focus here')
            wait_open(True)
            compact = card_height(30, 100)
            compile_usage(page.locator('#snippet').inner_text())
            changes = page.evaluate('cuiGallery.exports.gallery_hover_state(6)')
            page.locator('#hover-preview').select_option('1')
            card_height(compact + 8, 180)
            wrapped_content_fits()
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#hover-preview').select_option('0')
            card_height(compact - .1, compact + .1)
            wait_open(True)
            assert page.evaluate('cuiGallery.exports.gallery_hover_state(6)') == changes

            # Style changes reflow the open card and keep the same lifecycle.
            def paint(expected):
                page.wait_for_function(f'''expected=>{{
                    const e=cuiGallery.exports;
                    const panel=({SEMANTIC_BOUNDS})('Profile details');
                    if(!panel)return false;
                    const out=[0,0,0,0,0];
                    const matches=value=>panel.every((v,j)=>Math.abs(value(j)-v)<.001);
                    for(let i=0;i<e.gallery_count();i++){{
                        const f=n=>e.gallery_command(i,n), type=f(0);
                        if(type===7||type===8){{
                            if(matches(j=>e.gallery_shadow_value(i,j)))
                                out[type===7?2:3]++;
                        }}else if(matches(j=>f(j+1))){{
                            if(type===0){{out[0]++;out[4]=f(12)?f(13):f(9);}}
                            if(type===1)out[1]++;
                        }}
                    }}
                    return expected.every((v,i)=>v===null||out[i]===v);
                }}''', arg=expected)
            page.locator('#hover-appearance').select_option('2')
            bare = card_height(15, compact)
            paint([0, 0, 0, 0, 0])
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#hover-appearance').select_option('1')
            card_height(bare + 23.9, bare + 24.1)
            paint([1, 0, 3, 0, None])
            page.locator('#hover-appearance').select_option('3')
            card_height(bare + 35.9, bare + 36.1)
            paint([1, 1, 1, 1, 14])
            compile_usage(page.locator('#snippet').inner_text())
            assert page.evaluate('cuiGallery.exports.gallery_hover_state(6)') == changes
            page.locator('#hover-appearance').select_option('0')
            card_height(compact - .1, compact + .1)

            def anchored(value):
                page.locator('#hover-anchor').select_option(str(value))
                page.wait_for_function(f'''value=>{{
                    const bounds={SEMANTIC_BOUNDS};
                    const trigger=bounds('Hover or focus here'), card=bounds('Profile details');
                    if(!trigger || !card || !document.querySelector('#snippet').textContent.includes('.anchored = true'))
                        return false;
                    const [tx,ty,tw,th]=trigger, [x,y,w,h]=card;
                    const canvas=document.querySelector('canvas');
                    const gap=8, margin=8;
                    let left=tx, top=ty;
                    if(value<=6){{
                        left+=(tw-w)*((value-1)%3)/2;
                        top+=value<=3?th+gap:-h-gap;
                    }}else{{
                        left+=value===7?tw+gap:-w-gap;
                        top+=(th-h)/2;
                    }}
                    left=Math.max(margin,Math.min(left,canvas.clientWidth-margin-w));
                    top=Math.max(margin,Math.min(top,canvas.clientHeight-margin-h));
                    return Math.abs(x-left)<.1 && Math.abs(y-top)<.1;
                }}''', arg=value)

            for value in range(1, 9):
                anchored(value)
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#hover-preview').select_option('1')
            card_height(compact + 8, 180)
            anchored(8)
            wrapped_content_fits()
            assert page.evaluate('cuiGallery.exports.gallery_hover_state(6)') == changes
            page.locator('#hover-anchor').select_option('0')

            # At a narrow width, touching a low trigger must reveal the whole
            # bio above it. Leaving that route must discard the open card.
            page.set_viewport_size({'width': 390, 'height': 844})
            page.locator('#hover-preview').select_option('2')
            wait_open(False)
            page.locator('canvas').scroll_into_view_if_needed()
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})('Hover or focus here')?.[1]>130''')
            t = {'id': 3, **point('Hover or focus here')}
            touch('touchStart', [t])
            touch('touchEnd', [])
            wait_open(True)
            page.wait_for_function(f'''()=>{{
                const bounds={SEMANTIC_BOUNDS};
                const card=bounds('Profile details'), trigger=bounds('Hover or focus here');
                return card && trigger && card[1]+card[3] <= trigger[1];
            }}''')
            wrapped_content_fits()
            compile_usage(page.locator('#snippet').inner_text())
            anchored(2)
            wrapped_content_fits()
            compile_usage(page.locator('#snippet').inner_text())
            page.set_viewport_size({'width': 1280, 'height': 1000})
            page.evaluate('location.hash="Tooltip"')
            page.wait_for_function('cuiGallery.renderedComponent==="Tooltip"')
            assert 'cui_tooltip_group_state_v1' in page.locator('#component-state').inner_text()
            header = page.locator('#component-extension-headers a', has_text='cui_hover_events.h')
            assert header.get_attribute('href') == './headers/cui_hover_events.h'
            page.wait_for_function('document.querySelector("#component-declarations").textContent'
                                   '.includes("cui_tooltip_group_v1(")')
            canvas = page.locator('canvas')
            canvas.scroll_into_view_if_needed()
            page.mouse.move(**point('Hover or focus here'))
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("A real CUI floating tooltip")?.[3]>15''')
            plain = bounds('A real CUI floating tooltip')
            assert plain[3] < 50
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#tooltip-preview').select_option('1')
            page.wait_for_function(f'''w=>({SEMANTIC_BOUNDS})("A real CUI floating tooltip")?.[2]>w''',
                                   arg=plain[2])
            page.wait_for_function('''()=>{
                const e=cuiGallery.exports, d=new TextDecoder(), text={};
                for(let i=0;i<e.gallery_count();i++){
                    if(e.gallery_command(i,0)!==2)continue;
                    const s=d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                   e.gallery_command_length(i)));
                    text[s]=[1,2,3,4].map(k=>e.gallery_command(i,k));
                }
                const body=text["A real CUI floating tooltip"], hint=text["Ctrl+K"];
                return body&&hint&&hint[0]>=body[0]+body[2]&&
                    Math.abs(body[1]+body[3]/2-hint[1]-hint[3]/2)<1;
            }''')
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#tooltip-preview').select_option('4')
            page.wait_for_function(f'''()=>{{
                const e=cuiGallery.exports, d=new TextDecoder();
                const panel=({SEMANTIC_BOUNDS})("A real CUI floating tooltip");
                if(!panel || panel[3] < 46) return false;
                const body=[], hints=[];
                for(let i=0;i<e.gallery_count();i++){{
                    if(e.gallery_command(i,0)!==2 || e.gallery_command_family(i)!==2) continue;
                    const text=d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                      e.gallery_command_length(i)));
                    const rect=[1,2,3,4].map(k=>e.gallery_command(i,k));
                    if(e.gallery_command(i,11)===21) body.push(rect);
                    if(e.gallery_command(i,11)===18 && text==='Ctrl+K') hints.push(rect);
                }}
                return body.length>0 && hints.length===1 && body.concat(hints).every(([x,y,w,h])=>
                    x>=panel[0] && x+w<=panel[0]+panel[2]+.1 &&
                    y>=panel[1] && y+h<=panel[1]+panel[3]+.1);
            }}''')
            assert 'CUI_TEXT_DEFAULT_LINE_HEIGHT' in page.locator('#snippet').inner_text()
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#tooltip-preview').select_option('5')
            page.wait_for_function(f'''()=>{{
                const e=cuiGallery.exports;
                const panel=({SEMANTIC_BOUNDS})("A real CUI floating tooltip");
                if(!panel || panel[2]>200 || panel[3]<60) return false;
                const rows=[];
                for(let i=0;i<e.gallery_count();i++){{
                    if(e.gallery_command(i,0)===2 && e.gallery_command_family(i)===2 &&
                       e.gallery_command(i,11)===24) rows.push([1,2,3,4].map(k=>e.gallery_command(i,k)));
                }}
                return rows.length>1 && rows.every(([x,y,w,h])=> x>=panel[0] &&
                    x+w<=panel[0]+panel[2] && Math.abs(x+w/2-panel[0]-panel[2]/2)<.1);
            }}''')
            assert 'cui_tooltip(' in page.locator('#snippet').inner_text()
            compile_usage(page.locator('#snippet').inner_text())
            page.locator('#tooltip-preview').select_option('2')
            page.wait_for_function(f'''h=>({SEMANTIC_BOUNDS})("Keyboard help for this workspace")?.[3]>h''',
                                   arg=plain[3])
            target = page.get_by_role('button', name='Hover or focus here')
            assert target.get_attribute('aria-description') == 'Keyboard help for this workspace'
            assert page.locator('#accessible [aria-label="Keyboard help"]').count() == 0
            compile_usage(page.locator('#snippet').inner_text())
            canvas.focus()
            page.keyboard.press('Escape')
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Keyboard help for this workspace")''')
            assert target.get_attribute('aria-description') is None

            # One managed panel, with a scheduled dwell and immediate handoff.
            page.mouse.move(**outside())
            page.locator('#tooltip-preview').select_option('3')
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Files")''')
            compile_usage(page.locator('#snippet').inner_text())
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('cuiGallery.renderedReducedMotion')
            page.mouse.move(**point('Search'))
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            assert bounds('Find your work') is None
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Find your work")?.[3]>15''')
            search = page.get_by_role('button', name='Search', exact=True)
            files = page.get_by_role('button', name='Files', exact=True)
            assert search.get_attribute('aria-description') == 'Find your work'
            page.mouse.move(**point('Files'))
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Browse files")?.[3]>15''')
            assert bounds('Find your work') is None
            assert search.get_attribute('aria-description') is None
            assert files.get_attribute('aria-description') == 'Browse files'
            assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
            page.mouse.move(**outside())
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            assert bounds('Browse files') is not None
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Browse files")''')

            t = {'id': 4, **point('Search')}
            touch('touchStart', [t])
            touch('touchEnd', [])
            assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
            assert bounds('Find your work') is None and bounds('Browse files') is None
            canvas.focus()
            page.keyboard.press('Tab')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Browse files")?.[3]>15''')
            page.keyboard.press('Escape')
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Browse files")''')

            page.evaluate('location.hash="HoverCard"')
            page.wait_for_function('cuiGallery.renderedComponent==="HoverCard"')
            wait_open(False)
            assert bounds('Profile details') is None

            page.locator('#hover-policy').select_option('0')
            page.locator('#hover-preview').select_option('3')
            page.wait_for_function('document.querySelector("#snippet").textContent'
                                   '.includes("cui_begin_hover_card_focus_v1(")')
            code = page.locator('#snippet').inner_text()
            assert 'cui_end_hover_card_focus_v1(ui)' in code
            compile_usage(code)
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("View directory")''')
            click('View directory')
            assert bounds('View profile') is None
            page.keyboard.press('Shift+Tab')
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            wait_open(True)
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("View profile")?.[3]>20''')
            assert trigger.get_attribute('aria-expanded') is None
            assert trigger.get_attribute('aria-controls') == card.get_attribute('id')
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View profile')
            page.keyboard.press('Enter')
            page.wait_for_function(DRAW_TEXT, arg='Profile selected')
            page.keyboard.press('Escape')
            wait_open(False)
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View directory')
            page.keyboard.press('Shift+Tab')
            wait_open(True)
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View profile')
            page.keyboard.press('Shift+Tab')
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View profile')
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View directory')
            wait_open(False)
            page.keyboard.press('Enter')
            page.wait_for_function(DRAW_TEXT, arg='Directory selected')

            policy(1)
            touch('touchStart', [{'id': 5, **point('Hover or focus here')}])
            touch('touchEnd', [])
            wait_open(True)
            touch('touchStart', [{'id': 6, **point('View profile')}])
            touch('touchEnd', [])
            page.wait_for_function(DRAW_TEXT, arg='Profile selected')
            assert bounds('View profile') is not None
            touch('touchStart', [{'id': 7, **outside()}])
            touch('touchEnd', [])
            wait_open(False)

            policy(0)
            page.locator('#hover-preview').select_option('4')
            page.wait_for_function('document.querySelector("#snippet").textContent'
                                   '.includes("cui_begin_hover_card_routed_focus_v1(")')
            compile_usage(page.locator('#snippet').inner_text())
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Open workspace")''')
            click('Open workspace')
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Profile workspace")''')
            click('Hover or focus here')
            wait_open(True)
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            page.keyboard.press('Escape')
            wait_open(False)
            assert bounds('Profile workspace') is not None
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            page.keyboard.press('Escape')
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Profile workspace")''')
            page.wait_for_function(FOCUSED, arg='Open workspace')

            policy(1)
            compile_usage(page.locator('#snippet').inner_text())
            touch('touchStart', [{'id': 8, **point('Open workspace')}])
            touch('touchEnd', [])
            page.wait_for_function(f'''()=>({SEMANTIC_BOUNDS})("Profile workspace")''')
            touch('touchStart', [{'id': 9, **point('Hover or focus here')}])
            touch('touchEnd', [])
            wait_open(True)
            page.keyboard.press('Tab')
            page.wait_for_function(FOCUSED, arg='View profile')
            page.keyboard.press('Escape')
            wait_open(False)
            assert bounds('Profile workspace') is not None
            page.wait_for_function(FOCUSED, arg='Hover or focus here')
            page.keyboard.press('Escape')
            page.wait_for_function(f'''()=>!({SEMANTIC_BOUNDS})("Profile workspace")''')
            assert not errors, errors
            browser.close()
            print('PASS: WASM HoverCard policies, anchors, focus and nested Escape; composable and managed Tooltip')
    finally:
        server.shutdown()
        server.server_close()


if __name__ == '__main__':
    main()
