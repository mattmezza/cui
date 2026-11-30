#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual gallery Button collections: controlled input and rendered joins."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import threading
from playwright.sync_api import sync_playwright
from test_control_surface_shadow_gallery import BASELINE, PIXEL_DIFF, SHADOWS
from test_touch_components import Audit

class GalleryAudit(Audit):
    def __init__(self, browser, url, scale=1):
        self.page = browser.new_page(viewport={'width': 1280, 'height': 900}, has_touch=True,
                                     device_scale_factor=scale)
        self.page.set_default_timeout(15000)
        self.errors = []
        self.page.on('pageerror', lambda error: self.errors.append(str(error)))
        self.page.goto(url + '/#Button')
        self.page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent==="Button"')
        self.page.emulate_media(reduced_motion='reduce')
        self.session = self.page.context.new_cdp_session(self.page)
        self.active_touch = False
        self.results = []
        self.inventory = {}

GRADIENT_COUNT = """()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},
 (_,i)=>e.gallery_command(i,0)).filter(kind=>kind===9).length;}"""

GRADIENT_PIXELS = """()=>{const e=cuiGallery.exports, canvas=document.querySelector('#preview');
 const ctx=canvas.getContext('2d'), scale=Math.fround(devicePixelRatio);
 const results=[];
 for(let i=0;i<e.gallery_count();i++){
  if(e.gallery_command(i,0)!==9)continue;
  if(!e.gallery_prepare_background(i,canvas.width,canvas.height,scale,0,0,
      canvas.width/scale,canvas.height/scale,8*1024*1024))throw Error('preparation failed');
  const [x,y,w,h]=[0,1,2,3].map(k=>e.gallery_background_raster_field(k));
  const bytes=new Uint8Array(e.memory.buffer,e.gallery_background_raster_pixels(),w*h*4);
  const row=Math.max(3,Math.floor(h*.16));
  const samples=[Math.floor(w*.15),Math.floor(w*.85)].map(column=>{
   const offset=(row*w+column)*4;
   const expected=Array.from(bytes.slice(offset,offset+4));
   const actual=Array.from(ctx.getImageData(x+column,y+row,1,1).data);
   return {actual,expected};
  });
  results.push(samples);
 }
 return results;
}"""


def verify_gradients(browser, url):
    audit = GalleryAudit(browser, url, 1.25)
    page = audit.page
    assert page.evaluate('cuiGallery.exports.gallery_draw_version()') == 1
    page.locator('#button-gradient').check()
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')

    def check_pixels(count):
        page.wait_for_function(f'()=>({GRADIENT_COUNT})()==={count}')
        gradients = page.evaluate(GRADIENT_PIXELS)
        assert len(gradients) == count
        for samples in gradients:
            assert samples[0]['expected'] != samples[1]['expected']
            for sample in samples:
                assert sample['expected'][3] == 255
                assert sample['actual'] == sample['expected'], sample
        return gradients

    def compile_usage(symbol):
        code = page.locator('#snippet').text_content()
        assert symbol in code
        subprocess.run(['cc', '-I', str(Path(__file__).resolve().parents[2] / 'include'),
                        '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-std=c11',
                        '-x', 'c', '-fsyntax-only', '-'], input=code, text=True, check=True)

    initial = check_pixels(1)
    compile_usage('cui_button_surface_ex_v2(')
    assert page.evaluate("""()=>{
      const canvas=document.querySelector('#preview'), before=canvas.toDataURL();
      const imageData=window.ImageData;
      let rejected=false;
      try{
        window.ImageData=class {constructor(){throw Error('injected staging failure');}};
        cuiGallery.render();
      }catch(error){rejected=error.message==='injected staging failure';}
      finally{window.ImageData=imageData;}
      return rejected&&canvas.toDataURL()===before;
    }""")
    point = audit.point(audit.target('Run action', 1))
    page.mouse.move(point['x'], point['y'])
    page.wait_for_function(f'previous=>JSON.stringify(({GRADIENT_PIXELS})())!==JSON.stringify(previous)',
                           arg=initial)
    assert check_pixels(1) != initial
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function("""()=>{const e=cuiGallery.exports;
        for(let i=0;i<e.gallery_count();i++)if(e.gallery_command_length(i)===15){
            const p=e.gallery_command_text(i);
            if(new TextDecoder().decode(new Uint8Array(e.memory.buffer,p,15))==='Clicked 1 times')
                return true;
        }
        return false;
    }""")

    for mode in (1, 3):
        audit.configure('button-collection', mode)
        check_pixels(3)
        compile_usage('cui_button_group_surface_ex_v2(')
        point = audit.point(audit.target('Week' if mode == 1 else 'Month', 1))
        page.mouse.click(point['x'], point['y'])
        page.wait_for_function('(i)=>cuiGallery.exports.gallery_button_collection_stat(i)===1',
                               arg=mode if mode == 1 else 2)
        check_pixels(3)
    audit.configure('button-collection', 4)
    check_pixels(3)
    compile_usage('cui_button_group_wrap_ex(')
    audit.configure('button-collection', 3)
    page.locator('#control-shadows').check()
    page.wait_for_function(f'()=>({SHADOWS})().length===3')
    check_pixels(3)
    assert page.evaluate("""async()=>{
      const {prepareBackgrounds}=await import('./modules/cui_background.js');
      const e=cuiGallery.exports,c=document.querySelector('#preview'),scale=devicePixelRatio;
      const indices=Array.from({length:e.gallery_count()},(_,i)=>i)
        .filter(i=>e.gallery_command(i,0)===9);
      const index=indices[1], x=e.gallery_command(index,1), y=e.gallery_command(index,2);
      const width=e.gallery_command(index,3),height=e.gallery_command(index,4);
      const left=x+width*.35+.3, right=x+width*.65+.2;
      const commands=Array.from({length:index+2},()=>({type:'other'}));
      commands[index-1]={type:'clipPush',bounds:[left,y,right-left,height]};
      commands[index]={type:'background'};
      commands[index+1]={type:'clipPop'};
      const ctx=new OffscreenCanvas(c.width,c.height).getContext('2d');
      prepareBackgrounds(e,commands,c.width,c.height,scale).draw(index,ctx);
      const edge=logical=>Math.ceil(logical*scale-.5), row=Math.floor((y+height/2)*scale);
      const alpha=col=>ctx.getImageData(col,row,1,1).data[3];
      return alpha(edge(left)-1)===0&&alpha(edge(left))===255&&
        alpha(edge(right)-1)===255&&alpha(edge(right))===0;
    }""")
    assert page.evaluate("""()=>{const e=cuiGallery.exports,c=document.querySelector('#preview');
      const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===9);
      return !e.gallery_prepare_background(i,c.width,c.height,devicePixelRatio,0,0,
        c.width/devicePixelRatio,c.height/devicePixelRatio,0)&&!e.gallery_background_raster_pixels()
        &&!e.gallery_backgrounds_negotiate(3,1);
    }""")
    audit.configure('disabled', True)
    check_pixels(0)
    page.locator('#button-gradient').uncheck()
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    assert page.evaluate(GRADIENT_COUNT) == 0
    assert not audit.errors, audit.errors
    page.close()


def verify_responsive_wrap(browser, url):
    audit = GalleryAudit(browser, url)
    page = audit.page
    audit.configure('button-collection', 4)
    names = ('Day', 'Week', 'Month')
    wide = [audit.target(name, 1)['f'][1:5] for name in names]
    assert all(box[1] == wide[0][1] for box in wide)
    page.set_viewport_size({'width': 390, 'height': 900})
    page.wait_for_function("""wide_y=>{const e=cuiGallery.exports;
        const labels=new TextDecoder();
        for(let i=0;i<e.gallery_semantic_count();i++){
            const length=e.gallery_semantic_length(i), name=e.gallery_semantic_name(i);
            if(labels.decode(new Uint8Array(e.memory.buffer,name,length))==='Month')
                return e.gallery_semantic(i,2)>wide_y;
        }
        return false;
    }""", arg=wide[2][1])
    narrow = [audit.target(name, 1)['f'][1:5] for name in names]
    assert narrow[0][1] <= narrow[1][1] < narrow[2][1]
    assert narrow[0][0] == narrow[2][0]
    audit.tap(audit.target('Month', 1))
    page.wait_for_function('cuiGallery.exports.gallery_button_collection_stat(2)===1')
    assert page.evaluate('cuiGallery.exports.gallery_button_collection_stat(3)') == 1
    page.set_viewport_size({'width': 1280, 'height': 900})
    page.wait_for_function('document.querySelector("#preview").clientWidth > 500')
    page.wait_for_function("""y=>{const e=cuiGallery.exports;
        return Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(i=>
            e.gallery_semantic(i,7) && e.gallery_semantic(i,2) === y);
    }""", arg=wide[2][1])
    assert audit.target('Month', 1)['f'][6]
    assert page.evaluate('cuiGallery.exports.gallery_button_collection_stat(3)') == 1
    assert not audit.errors, audit.errors
    page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_): pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    results = []
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            for width in (1280, 390):
                a = GalleryAudit(browser, f'http://127.0.0.1:{server.server_port}')
                a.page.set_viewport_size({'width': width, 'height': 900})
                assert a.target('Run action', 1)  # Initial standalone mode remains available.
                assert not any(node['name'] == 'Day' for node in a.snapshot())
                a.configure('button-collection', 1)
                def stat(field):
                    return a.page.evaluate('(f)=>cuiGallery.exports.gallery_button_collection_stat(f)', field)
                def selected(expected):
                    assert [stat(i) for i in range(3)] == expected
                    assert [bool(a.target(name, 1)['f'][6]) for name in ('Day', 'Week', 'Month')] == [bool(v) for v in expected]
                def mouse(name):
                    q = a.point(a.target(name, 1)); a.page.mouse.click(q['x'], q['y'])
                def activation(action, expected):
                    before = stat(3); action()
                    a.page.wait_for_function('(n)=>cuiGallery.exports.gallery_button_collection_stat(3)===n', arg=before+1)
                    selected(expected); a.page.wait_for_timeout(80); assert stat(3) == before+1
                selected([1, 0, 0])
                activation(lambda: mouse('Week'), [0, 1, 0])
                activation(lambda: mouse('Week'), [0, 1, 0])
                activation(lambda: a.tap(a.target('Month', 1)), [0, 0, 1])
                activation(lambda: a.page.keyboard.press('Enter'), [0, 0, 1])
                before = stat(3)
                a.page.keyboard.down('Enter'); a.page.wait_for_function('(n)=>cuiGallery.exports.gallery_button_collection_stat(3)===n', arg=before+1)
                a.page.keyboard.down('Enter'); a.page.keyboard.up('Enter'); a.page.wait_for_timeout(100)
                assert stat(3) == before+1
                a.configure('button-collection', 2)
                activation(lambda: a.tap(a.target('Day', 1)), [1, 0, 1])
                activation(lambda: mouse('Month'), [1, 0, 0])
                point = a.point(a.target('Week', 1)); before = stat(3)
                a.dispatch('touchStart', [point]); a.dispatch('touchCancel', [])
                assert stat(3) == before; selected([1, 0, 0])
                a.configure('disabled', True); before = stat(3)
                assert all(a.target(name, 1)['f'][5] for name in ('Day', 'Week', 'Month'))
                mouse('Week'); a.tap(a.target('Month', 1)); a.page.keyboard.press('Enter'); a.page.wait_for_timeout(100)
                assert stat(3) == before; selected([1, 0, 0])
                a.configure('disabled', False)
                activation(lambda: a.tap(a.target('Week', 1)), [1, 1, 0])
                for mode in (1, 3):
                    a.configure('button-collection', mode)
                    bounds = [a.target(name, 1)['f'][1:5] for name in ('Day', 'Week', 'Month')]
                    commands = a.page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>Array.from({length:22},(_,f)=>e.gallery_command(i,f)));}''')
                    for i, b in enumerate(bounds):
                        border = next(c for c in commands if c[0] == 1 and all(abs(c[j+1]-b[j]) < .5 for j in range(4)))
                        assert border[12] and border[17]
                        assert (border[13] > 0) == (i == 0)
                        assert (border[16] > 0) == (i == 2)
                        if mode == 1:
                            assert (border[14] > 0) == (i == 2) and (border[15] > 0) == (i == 0)
                            if i: assert border[18] == 0 and abs(b[0]-bounds[i-1][0]-bounds[i-1][2]) < .5
                        else:
                            assert (border[14] > 0) == (i == 0) and (border[15] > 0) == (i == 2)
                            if i: assert border[20] == 0 and abs(b[1]-bounds[i-1][1]-bounds[i-1][3]) < .5
                    if args.report:
                        args.report.parent.mkdir(parents=True, exist_ok=True)
                        a.page.locator('canvas').screenshot(path=str(args.report.with_name(f'button-collection-{width}-{mode}.png')))
                    # Sample the actual Canvas renderer: the rounded outer corner
                    # must expose the same background as the pixel just outside.
                    corner = a.page.evaluate("""b=>{const canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');const scale=canvas.width/canvas.getBoundingClientRect().width;const pixel=(x,y)=>Array.from(ctx.getImageData(Math.floor(x*scale),Math.floor(y*scale),1,1).data);return [pixel(b[0],b[1]),pixel(b[0]-2,b[1]-2)];}""", bounds[0])
                    assert corner[0][3] == 255 and corner[1][3] == 255
                    assert all(abs(corner[0][i]-corner[1][i]) <= 3 for i in range(3)), corner
                    canvas = a.page.locator('canvas')
                    assert a.page.locator('#button-focus').is_enabled()
                    a.configure('button-focus', 1)
                    a.page.evaluate('cuiGallery.exports.gallery_focus(0xffffffff); cuiGallery.render();')
                    canvas.focus()
                    a.page.keyboard.press('Tab')
                    a.page.keyboard.press('Tab')
                    a.page.wait_for_function('''b=>{const e=cuiGallery.exports;
                      return Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(i=>
                        e.gallery_semantic(i,7) && [1,2,3,4].every((f,j)=>
                          Math.abs(e.gallery_semantic(i,f)-b[j])<.1));}''', arg=bounds[1])
                    x, y, w, h = bounds[1]
                    point = [x + w / 2, y - 2] if mode == 1 else [x - 2, y + h / 2]
                    pixel = '''([x,y])=>{const c=document.querySelector('canvas'),s=c.width/c.clientWidth;
                      return [...c.getContext('2d').getImageData(Math.floor(x*s),Math.floor(y*s),1,1).data];}'''
                    before = a.page.evaluate(pixel, point)
                    a.configure('button-focus', 2)
                    assert a.page.evaluate(pixel, point) != before
                    focused = a.target('Week', 1)['f']
                    assert focused[7] and focused[1:5] == bounds[1]
                    snippet = a.page.locator('#snippet').text_content()
                    assert 'cui_button_group_focus_ex' in snippet and 'CUI_BUTTON_FOCUS_OUTER_RING' in snippet
                    a.configure('button-focus', 0)
                    assert a.page.evaluate(pixel, point) == before
                for mode in (1, 3):
                    a.configure('button-collection', mode)
                    a.configure('button-focus', 1)
                    activation(lambda: mouse('Day'), [1, 0, 0])
                    a.page.mouse.move(0, 0)
                    a.page.wait_for_function(f'()=>({SHADOWS})().length === 0')
                    bounds = [a.target(name, 1)['f'][1:5] for name in ('Day', 'Week', 'Month')]
                    a.page.evaluate(BASELINE)
                    a.page.locator('#control-shadows').check()
                    a.page.wait_for_function(f'()=>({SHADOWS})().length === 3')
                    shadows = a.page.evaluate(SHADOWS)
                    assert len(shadows) == 3
                    assert a.page.evaluate(PIXEL_DIFF, shadows)
                    for i, shadow in enumerate(shadows):
                        assert shadow['v'][:4] == bounds[i]
                        mask = (i == 0, i == 0 if mode == 3 else i == 2,
                                i == 2 if mode == 3 else i == 0, i == 2)
                        assert tuple(v > 0 for v in shadow['v'][4:8]) == mask
                    point = a.point(a.target('Week', 1))
                    a.page.mouse.move(point['x'], point['y'])
                    a.page.wait_for_function(
                        f'()=>({SHADOWS})().some(s=>s.type===7&&s.v[9]===6)')
                    before = stat(3)
                    a.page.mouse.down()
                    a.page.wait_for_function(f'()=>({SHADOWS})().some(s=>s.type===8)')
                    a.page.mouse.up()
                    a.page.wait_for_function(
                        '(n)=>cuiGallery.exports.gallery_button_collection_stat(3)===n', arg=before+1)
                    selected([0, 1, 0])
                    a.configure('disabled', True)
                    assert not a.page.evaluate(SHADOWS)
                    a.configure('disabled', False)
                    a.page.locator('#control-shadows').uncheck()
                    a.page.wait_for_function(f'()=>({SHADOWS})().length === 0')
                    assert a.page.evaluate('cuiGallery.exports.gallery_control_stats(14)') == 0
                assert not a.errors, a.errors
                results.append({'width': width, 'status': 'verified',
                                'mouse_touch_keyboard_disabled_cancel_joins': True, 'focus_paint': True,
                                'phase_shadows': True})
                a.page.close()
            verify_gradients(browser, f'http://127.0.0.1:{server.server_port}')
            verify_responsive_wrap(browser, f'http://127.0.0.1:{server.server_port}')
            browser.close()
    finally:
        server.shutdown(); server.server_close()
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(results, indent=2)+'\n')
    print('Button gallery input, responsive joins, phase shadows and Draw V2 gradients PASS')


if __name__ == '__main__':
    main()
