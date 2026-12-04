#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual WASM opt-in Button phases and named control paint, pixels and input."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import threading
from playwright.sync_api import expect, sync_playwright
from test_touch_components import Audit

SHADOWS = '''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i)
 .filter(i=>[7,8].includes(e.gallery_command(i,0))).map(i=>({type:e.gallery_command(i,0),
 v:Array.from({length:16},(_,f)=>e.gallery_shadow_value(i,f))}));}'''
BASELINE = '''()=>{const c=document.querySelector('canvas'),x=c.getContext('2d');
 window.__controlShadowBaseline=x.getImageData(0,0,c.width,c.height);}'''
PIXEL_DIFF = '''shadows=>{const c=document.querySelector('canvas'),ctx=c.getContext('2d'),
 base=window.__controlShadowBaseline,scale=ctx.getTransform().a;
 if(base.width!==c.width||base.height!==c.height)throw Error('baseline geometry changed');
 const now=ctx.getImageData(0,0,c.width,c.height);let changed=0;
 for(const {v} of shadows){
  const left=Math.max(0,Math.floor((v[0]-10)*scale)),top=Math.max(0,Math.floor((v[1]-10)*scale)),
   right=Math.min(c.width,Math.ceil((v[0]+v[2]+10)*scale)),
   bottom=Math.min(c.height,Math.ceil((v[1]+v[3]+10)*scale));
  for(let y=top;y<bottom;y++)for(let x=left;x<right;x++){
   const i=(y*c.width+x)*4;
   if([0,1,2].some(k=>Math.abs(now.data[i+k]-base.data[i+k])>=3))changed++;
  }
 }
 if(changed<8)throw Error('named shadow did not produce distinguishable painted pixels: '+changed);
 return changed;
}'''

def check_copyable_c(page, symbol):
    code = page.locator('#snippet').inner_text()
    assert symbol in code
    include = Path(__file__).resolve().parents[2] / 'include'
    subprocess.run(['cc', '-I', str(include), '-std=c11', '-Wall', '-Wextra',
                    '-Wpedantic', '-Werror', '-x', 'c', '-fsyntax-only', '-'],
                   input=code, text=True, check=True)


def check_checkbox_gradients(a, compile_usage):
    a.route('Checkbox')
    page = a.page
    label = 'Receive updates'
    control = page.locator('#accessible [role=checkbox]')
    page.emulate_media(reduced_motion='reduce')
    a.configure('checkbox-state', 2)
    assert control.get_attribute('aria-checked') == 'mixed'
    geometry = a.target(label)['f'][1:5]
    a.configure('checkbox-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    assert a.target(label)['f'][1:5] == geometry
    colors = '''()=>{const e=cuiGallery.exports,c=document.querySelector('canvas');
      const fills=Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===9);
      if(fills.length!==1)return null;
      const [x,y,w,h]=[1,2,3,4].map(f=>e.gallery_command(fills[0],f));
      const ctx=c.getContext('2d'),s=c.width/c.clientWidth;
      const sample=f=>Array.from(ctx.getImageData(
        Math.floor((x+w*f)*s),Math.floor((y+h*.25)*s),1,1).data);
      const [left,right]=[.25,.75].map(sample);
      if(left[3]!==255||right[3]!==255||right[1]-left[1]<15)return null;
      return Array.from(ctx.getImageData(Math.round(x*s),Math.round(y*s),
        Math.round(w*s),Math.round(h*s)).data);
    }'''
    mixed = page.evaluate(colors)
    assert mixed
    a.configure('checkbox-state', 1)
    assert control.get_attribute('aria-checked') == 'true'
    checked = page.evaluate(colors)
    assert checked and checked != mixed
    a.configure('control-shadows', True)
    assert len(page.evaluate(SHADOWS)) == 1
    a.configure('control-shadows', False)
    if compile_usage:
        check_copyable_c(page, 'cui_checkbox_ex_v2')
    point = a.point(a.target(label))
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.querySelector("#accessible [role=checkbox]").getAttribute("aria-checked")==="false"')
    a.configure('checkbox-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    page.emulate_media(reduced_motion='no-preference')


def check_switch_gradients(a, compile_usage):
    a.route('Switch')
    page = a.page
    label = 'Notifications'
    control = page.locator('#accessible [role=switch]')
    point = a.point(a.target(label))
    page.emulate_media(reduced_motion='reduce')
    if control.get_attribute('aria-checked') == 'false':
        page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.querySelector("#accessible [role=switch]").getAttribute("aria-checked")==="true"')
    geometry = a.target(label)['f'][1:5]
    a.configure('switch-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    assert a.target(label)['f'][1:5] == geometry
    assert page.evaluate('''()=>{const e=cuiGallery.exports,c=document.querySelector("canvas"),
      fills=Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===9);
      if(fills.length!==2)return false;
      const [track,thumb]=fills.map(i=>[1,2,3,4].map(f=>e.gallery_command(i,f)));
      const ctx=c.getContext("2d"),s=c.width/c.clientWidth;
      const color=(box,f)=>Array.from(ctx.getImageData(Math.floor((box[0]+box[2]*f)*s),
        Math.floor((box[1]+box[3]*.5)*s),1,1).data);
      const a=color(track,.2),b=color(track,.4),t=color(thumb,.5);
      return a[3]===255&&b[3]===255&&b[1]>a[1]&&t[0]>200&&t[2]>240;
    }''')
    if compile_usage:
        check_copyable_c(page, 'cui_switch_ex_v2')
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.querySelector("#accessible [role=switch]").getAttribute("aria-checked")==="false"')
    a.configure('switch-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    page.emulate_media(reduced_motion='no-preference')


def check_radio_gradients(a, compile_usage):
    a.route('Radio')
    page = a.page
    page.emulate_media(reduced_motion='reduce')
    point = a.point(a.target('Standard'))
    page.mouse.click(point['x'], point['y'])
    page.mouse.move(1, 1)
    a.configure('radio-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    sample = '''([rx,ry,rw,rh])=>{const e=cuiGallery.exports,c=document.querySelector('canvas');
      const candidates=Array.from({length:e.gallery_count()},(_,i)=>i)
        .filter(i=>e.gallery_command(i,0)===9).map(i=>[1,2,3,4].map(f=>e.gallery_command(i,f)));
      const box=candidates.find(([x,y,w,h])=>x>=rx&&y>=ry&&x+w<=rx+rw+.01&&y+h<=ry+rh+.01);
      if(!box)return null;
      const [x,y,w,h]=box,s=c.width/c.clientWidth;
      return Array.from(c.getContext('2d').getImageData(
        Math.floor((x+w*.38)*s),Math.floor((y+h*.24)*s),1,1).data);
    }'''
    standard = a.target('Standard')['f']
    color = page.evaluate(sample, standard[1:5])
    assert standard[6] and color and color[2] > color[0]
    page.keyboard.press('ArrowDown')
    page.wait_for_function('''()=>Array.from(document.querySelectorAll('#accessible [role=radio]'))
      .some(r=>r.getAttribute('aria-label')==='Priority'&&r.getAttribute('aria-checked')==='true')''')
    priority = a.target('Priority')['f']
    color = page.evaluate(sample, priority[1:5])
    assert priority[6] and priority[7] and color and color[0] > color[2]
    assert not a.target('Standard')['f'][6]
    if compile_usage:
        check_copyable_c(page, 'cui_radio_group_present_styled_v2')
    a.configure('radio-mode', 1)
    point = a.point(a.target('Standalone choice'))
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('''()=>document.querySelector('#accessible [role=radio]')
      .getAttribute('aria-checked')==='true' ''')
    standalone = a.target('Standalone choice')['f']
    color = page.evaluate(sample, standalone[1:5])
    assert standalone[6] and color and color[2] > color[0]
    if compile_usage:
        check_copyable_c(page, 'cui_radio_events_v2')
    a.configure('radio-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    assert not a.errors, a.errors
    page.emulate_media(reduced_motion='no-preference')


def check_slider_gradients(a, compile_usage):
    a.route('Slider')
    page = a.page
    page.emulate_media(reduced_motion='reduce')
    a.configure('slider-kind', 1)
    a.configure('slider-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    probe = '''vertical=>{const e=cuiGallery.exports,c=document.querySelector('canvas');
      const bounds=Array.from({length:4},(_,i)=>e.gallery_slider_part_bounds(2,i));
      const rects=Array.from({length:e.gallery_count()},(_,i)=>i)
        .filter(i=>e.gallery_command(i,0)===9).map(i=>[1,2,3,4].map(k=>e.gallery_command(i,k)));
      if(rects.length!==4||!rects.some(r=>r.every((v,i)=>v===bounds[i])))return null;
      const [x,y,w,h]=bounds,ctx=c.getContext('2d'),s=ctx.getTransform().a;
      if((vertical ? h : w)<40)return null;
      const points=[.25,.75].map(f=>ctx.getImageData(
        Math.floor((x+w*(vertical?.5:f))*s),Math.floor((y+h*(vertical?f:.5))*s),1,1).data);
      if(Math.abs(points[0][0]-points[1][0])<25)return null;
      return bounds;
    }'''
    before = page.evaluate(probe, False)
    assert before
    a.configure('control-shadows', True)
    assert len(page.evaluate(SHADOWS)) == 1 and page.evaluate(probe, False)
    if compile_usage:
        check_copyable_c(page, 'cui_styled_slider_model_events_v2')
    a.configure('control-shadows', False)
    end = a.point(a.target('Selection end'))
    page.mouse.click(end['x'], end['y'])
    value = page.evaluate('cuiGallery.exports.gallery_slider_stats(1)')
    page.keyboard.press('ArrowLeft')
    page.wait_for_function('value=>cuiGallery.exports.gallery_slider_stats(1)<value', arg=value)
    page.wait_for_function('size=>cuiGallery.exports.gallery_slider_part_bounds(2,2)<size',
                           arg=before[2])
    assert page.evaluate(probe, False)
    a.configure('slider-axis', 1)
    assert page.evaluate(probe, True)
    if compile_usage:
        check_copyable_c(page, 'cui_styled_slider_model_events_v2')
    a.configure('disabled', True)
    assert page.evaluate('''()=>{const e=cuiGallery.exports;
      return Array.from({length:e.gallery_count()},(_,i)=>i).every(i=>e.gallery_command(i,0)!==9);
    }''')
    a.configure('slider-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    page.emulate_media(reduced_motion='no-preference')


def check_toggle_gradients(a, compile_usage):
    a.route('Toggle')
    page = a.page
    a.configure('toggle-variant', 1)
    a.configure('toggle-segmented', True)
    a.configure('toggle-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    pressed = lambda label: page.locator(f'#accessible button[aria-label="{label}"]')
    probe = '''()=>{const e=cuiGallery.exports,c=document.querySelector("canvas"),ctx=c.getContext("2d"),
      scale=ctx.getTransform().a;
      return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===9)
        .map(i=>{const [x,y,w,h]=[1,2,3,4].map(k=>e.gallery_command(i,k));
          const [left,right]=[.15,.85].map(f=>ctx.getImageData(
            Math.floor((x+w*f)*scale),Math.floor((y+h*.25)*scale),1,1).data[0]);
          if(Math.abs(left-right)<25)throw Error("Toggle gradient is missing");
          return {x,y,w,h};
        });
    }'''
    initial = page.evaluate(probe)
    assert len(initial) == 1 and pressed('Bold').get_attribute('aria-pressed') == 'true'
    if compile_usage:
        check_copyable_c(page, 'cui_toggle_group_ex_v2')

    point = a.point(a.target('Italic'))
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('document.querySelector("#accessible button[aria-label=Italic]")'
                           '.getAttribute("aria-pressed")==="true"')
    assert pressed('Bold').get_attribute('aria-pressed') == 'false'
    # Controlled groups publish final semantics during the activation frame.
    # A sibling painted earlier in that frame drops its fill on the queued redraw.
    page.wait_for_function(f'''initialX=>{{
        const changed=({probe})();
        return changed.length===1 && changed[0].x>initialX;
    }}''', arg=initial[0]['x'])

    a.configure('toggle-selection', 1)
    page.keyboard.press('Tab')
    page.keyboard.press('Enter')
    page.wait_for_function('document.querySelector("#accessible button[aria-label=Underline]")'
                           '.getAttribute("aria-pressed")==="true"')
    assert pressed('Italic').get_attribute('aria-pressed') == 'true'
    assert len(page.evaluate(probe)) == 2
    if compile_usage:
        check_copyable_c(page, 'cui_toggle_ex_v2')
    a.configure('disabled', True)
    assert page.evaluate(probe) == []
    assert pressed('Underline').get_attribute('aria-pressed') == 'true'
    a.configure('toggle-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')


def check_progress_gradients(a, compile_usage):
    a.route('Progress')
    page = a.page
    bar = page.locator('#accessible [role=progressbar]')
    page.emulate_media(reduced_motion='reduce')
    a.configure('disabled', False)
    a.configure('progress-gradient', True)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    probe = '''()=>{const e=cuiGallery.exports,c=document.querySelector('canvas');
      const rects=Array.from({length:e.gallery_count()},(_,i)=>i)
        .filter(i=>e.gallery_command(i,0)===9).map(i=>[1,2,3,4].map(k=>e.gallery_command(i,k)));
      if(rects.length!==2)return null;
      const [track,fill]=rects.sort((a,b)=>b[2]-a[2]),[x,y,w,h]=fill;
      const ctx=c.getContext('2d'),s=ctx.getTransform().a;
      const reds=[.25,.75].map(f=>ctx.getImageData(
        Math.floor((x+w*f)*s),Math.floor((y+h*.5)*s),1,1).data[0]);
      return reds[1]-reds[0]>20 ? {ratio:w/track[2], offset:(x-track[0])/track[2]} : null;
    }'''
    before = page.evaluate(probe)
    assert before and abs(before['ratio'] - float(bar.get_attribute('aria-valuenow'))) < .01
    if compile_usage:
        check_copyable_c(page, 'cui_progress_ex_v2')

    point = a.point(a.target('Progress', role=5), rx=.76 if before['ratio'] < .5 else .24)
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function(
        'old=>Math.abs(Number(document.querySelector("#accessible [role=progressbar]").'
        'getAttribute("aria-valuenow"))-old)>.2', arg=before['ratio'], timeout=3000)
    changed = page.evaluate(probe)
    assert changed and abs(changed['ratio'] - float(bar.get_attribute('aria-valuenow'))) < .01

    a.configure('progress-mode', 1)
    assert bar.get_attribute('aria-busy') == 'true'
    assert bar.get_attribute('aria-valuenow') is None
    loading = page.evaluate(probe)
    assert loading and abs(loading['ratio'] - .35) < .01 and abs(loading['offset'] - .325) < .01
    if compile_usage:
        check_copyable_c(page, 'cui_progress_ex_v2')
    page.emulate_media(reduced_motion='no-preference')
    animated = page.wait_for_function(
        '()=>{const current=(' + probe + ')();'
        'return current && Math.abs(current.ratio-.35)>.05 ? current : null;}').json_value()
    page.wait_for_function(
        'old=>{const current=(' + probe + ')();'
        'return current && Math.abs(current.ratio-old)>.05;}', arg=animated['ratio'])

    a.configure('progress-shape', 1)
    assert not page.locator('#progress-gradient').is_visible()
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')
    a.configure('progress-shape', 0)
    assert page.locator('#progress-gradient').is_visible()
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===2')
    a.configure('progress-gradient', False)
    page.wait_for_function('cuiGallery.exports.gallery_draw_version()===1')


def check_control_cursors(a, compile_usage=False):
    page = a.page
    selector = page.get_by_role('combobox', name='Pointer cursor')
    canvas = page.locator('canvas')

    def cursor(value):
        page.wait_for_function('value => getComputedStyle(document.querySelector("canvas")).cursor === value',
                               arg=value)

    def hover(label):
        point = a.point(a.target(label))
        page.mouse.move(point['x'], point['y'])
        return point

    for story, label, inherited in (
        ('Button', 'Run action', 'pointer'), ('Checkbox', 'Receive updates', 'default'),
        ('Switch', 'Notifications', 'default'), ('Toggle', 'Pin this item', 'default'),
        ('Radio', 'Standard', 'default'),
    ):
        a.route(story)
        a.configure('disabled', False)
        point = hover(label)
        cursor(inherited)
        selector.select_option('7')
        cursor('crosshair')
        assert page.locator('#snippet').inner_text().count('CUI_CURSOR_CROSSHAIR') == 1
        selector.select_option('0')
        cursor('default')
        selector.select_option('7')
        cursor('crosshair')
        if story == 'Checkbox':
            before = a.target(label)['f'][6]
            page.mouse.click(point['x'], point['y'])
            page.wait_for_function('(previous) => cuiGallery.exports.gallery_checkbox_state(-1) !== previous',
                                   arg=int(before))
            assert a.target(label)['f'][6] != before
        a.configure('disabled', True)
        cursor('default')
        a.configure('disabled', False)
        cursor('crosshair')
        selector.select_option('-1')
        cursor(inherited)
        assert 'CUI_CURSOR_CROSSHAIR' not in page.locator('#snippet').inner_text()

    a.route('Button')
    a.configure('button-collection', 1)
    selector.select_option('8')
    hover('Day')
    cursor('grab')
    a.route('Toggle')
    selector.select_option('13')
    hover('Bold')
    cursor('help')
    a.route('Radio')
    a.configure('radio-mode', 1)
    selector.select_option('7')
    hover('Standalone choice')
    cursor('crosshair')
    page.mouse.move(1, 1)
    a.route('Slider')
    assert not selector.is_visible() and canvas.evaluate('el => el.style.cursor') == 'default'

    a.route('NumberInput')
    a.configure('disabled', False)
    selector.select_option('7')
    for label in ('Quantity', 'Decrement', 'Increment'):
        hover(label)
        cursor('crosshair')
    snippet = page.locator('#snippet')
    expect(snippet).to_contain_text('cui_numeric_part_id(id, 2)')
    a.configure('disabled', True)
    cursor('default')
    a.configure('disabled', False)
    cursor('crosshair')
    selector.select_option('-1')
    cursor('pointer')

    a.route('DatePicker')
    a.configure('date-locale', 0)
    selector.select_option('13')
    opener = page.locator('#accessible button[aria-haspopup="dialog"]')

    def open_target():
        return hover(opener.get_attribute('aria-label'))

    def click(label):
        point = hover(label)
        page.mouse.click(point['x'], point['y'])

    def check_date_usage(count):
        page.wait_for_function('count => document.querySelector("#snippet").textContent'
                               '.split("CUI_CURSOR_HELP").length === count+1', arg=count)
        if compile_usage:
            from test_questionnaire_progress_gallery import compile_usage as check_c
            check_c(snippet.inner_text())

    point = open_target()
    cursor('help')
    check_date_usage(1)
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
    hover('Choose year')
    cursor('default')
    page.keyboard.press('Escape')
    page.wait_for_function('cuiGallery.exports.gallery_modal()===0')

    for mode, mode_stat, clear_stat in (('Date-only actions', 7, 8), ('Date + time', 9, 13)):
        click(mode)
        page.wait_for_function('stat => cuiGallery.exports.gallery_control_stats(stat) === 1',
                               arg=mode_stat)
        click('Clear button and Delete')
        page.wait_for_function('stat => cuiGallery.exports.gallery_control_stats(stat) === 1',
                               arg=clear_stat)
        open_target()
        cursor('help')
        hover('Clear date')
        cursor('help')
        check_date_usage(2)
    a.configure('disabled', True)
    cursor('default')
    a.configure('disabled', False)
    cursor('help')
    selector.select_option('-1')

    page.context.grant_permissions(['clipboard-read', 'clipboard-write'])
    for story, trigger, item in (('Select', 'Delivery', 'Priority'),
                                 ('Combobox', 'Find a fruit', 'Apple'),
                                 ('Menu', 'Actions', 'Priority'),
                                 ('DropdownButton', 'Export options', 'Priority')):
        a.route(story)
        a.configure('disabled', False)
        selector.select_option('7')
        if story == 'DropdownButton':
            hover('Export workspace')
            cursor('crosshair')
        point = hover(trigger)
        cursor('crosshair')
        page.mouse.click(point['x'], point['y'])
        page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
        hover('Unavailable')
        cursor('default')
        point = hover(item)
        cursor('crosshair')
        selector.select_option('13')
        cursor('help')
        code = page.locator('#snippet').text_content()
        assert code.count('CUI_CURSOR_HELP') == (3 if story == 'DropdownButton' else 2)
        assert 'CUI_CURSOR_CROSSHAIR' not in code
        if story == 'DropdownButton' and compile_usage:
            check_copyable_c(page, 'cui_set_cursor')
        page.mouse.click(point['x'], point['y'])
        page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
        cursor('default')
        page.locator('#copy-snippet').click()
        page.wait_for_function('document.getElementById("copy-snippet").textContent==="Copied"')
        assert page.evaluate('navigator.clipboard.readText()') == code
        hover(trigger)
        cursor('help')
        a.configure('disabled', True)
        cursor('default')
        a.configure('disabled', False)
        cursor('help')
        selector.select_option('-1')
        page.wait_for_function('!document.getElementById("snippet").textContent.includes("CUI_CURSOR_HELP")')
    assert not a.errors, a.errors


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--directory', type=Path, required=True)
    p.add_argument('--chromium')
    p.add_argument('--report', type=Path)
    p.add_argument('--compile-usage', action='store_true', help='Requires an allocated compiler slot')
    args = p.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *_): pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    results = []
    try:
        with sync_playwright() as pw:
            browser = pw.chromium.launch(headless=True,
                **({'executable_path': args.chromium} if args.chromium else {}))
            for width, dpr in ((1280, 1), (390, 2)):
                page = browser.new_page(viewport={'width': width, 'height': 1000}, device_scale_factor=dpr)
                a = Audit.__new__(Audit)
                a.page, a.errors = page, []
                page.on('pageerror', lambda e: a.errors.append(str(e)))
                page.goto(f'http://127.0.0.1:{server.server_port}/#Button')
                page.wait_for_function('window.cuiGallery&&cuiGallery.renderedComponent==="Button"')
                page.emulate_media(reduced_motion='reduce')
                def shadows(): return page.evaluate(SHADOWS)
                def clean():
                    assert page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    assert page.evaluate('cuiGallery.exports.gallery_control_stats(14)') == 0
                    assert not a.errors, a.errors
                def painted():
                    values = shadows()
                    assert values and all(v['v'][2] > 0 and v['v'][3] > 0 for v in values)
                    pixels = page.evaluate(PIXEL_DIFF, values)
                    clean()
                    return values, pixels
                def code(name):
                    text = page.locator('#snippet').inner_text()
                    assert 'void shadow_example' in text and 'cui_' in text, (name, text)
                    if args.compile_usage:
                        from test_questionnaire_progress_gallery import compile_usage
                        compile_usage(text)
                for name, label in (('Button', 'Run action'), ('Checkbox', 'Receive updates'),
                                    ('Radio', 'Priority'), ('Switch', 'Notifications'), ('Slider', 'Volume')):
                    a.route(name)
                    if name == 'Slider':
                        page.evaluate('cuiGallery.exports.gallery_slider_legacy_fixture(1)')
                        a.configure('control-shadows', False)
                    page.mouse.move(1, 1)
                    page.wait_for_timeout(80)
                    assert not page.locator('#control-shadows').is_checked()
                    assert shadows() == [], (name, shadows())
                    if name == 'Radio':
                        label = 'Standard' if a.target('Priority')['f'][6] else 'Priority'
                    before = a.target(label)
                    geometry = before['f'][1:5]
                    page.evaluate(BASELINE)
                    a.configure('control-shadows', True)
                    assert a.target(label)['f'][1:5] == geometry, name
                    values, pixels = painted()
                    code(name)
                    results.append({'component': name, 'width': width, 'dpr': dpr,
                                    'painted_difference_pixels': pixels, 'layers': values})
                    point = a.point(a.target(label))
                    if name == 'Button':
                        # Pointer hover and press must actually resolve different policies.
                        page.mouse.move(point['x'], point['y'])
                        page.wait_for_timeout(80)
                        assert [(v['type'], v['v'][9], v['v'][10]) for v in shadows()] == [(7, 6, 3)]
                        clicks = page.evaluate('cuiGallery.exports.gallery_clicks()')
                        page.mouse.down()
                        page.wait_for_timeout(80)
                        assert [(v['type'], v['v'][9], v['v'][10]) for v in shadows()] == [(8, 2, 1)]
                        # Same pressed state, legacy paint baseline, then INSET pixels.
                        a.configure('control-shadows', False)
                        assert shadows() == []
                        page.evaluate(BASELINE)
                        a.configure('control-shadows', True)
                        painted()
                        page.mouse.up()
                        page.wait_for_timeout(80)
                        assert page.evaluate('cuiGallery.exports.gallery_clicks()') == clicks + 1
                        a.configure('disabled', True)
                        assert shadows() == []  # Instance replay must retain explicit clear.
                        a.configure('control-shadows', False)
                        page.evaluate(BASELINE)
                        a.configure('control-shadows', True)
                        assert page.evaluate('''()=>{const c=document.querySelector('canvas'),
                          a=c.getContext('2d').getImageData(0,0,c.width,c.height),b=window.__controlShadowBaseline;
                          return a.data.every((v,i)=>v===b.data[i]);}''')
                        page.mouse.click(point['x'], point['y'])
                        assert page.evaluate('cuiGallery.exports.gallery_clicks()') == clicks + 1
                        a.configure('disabled', False)
                        page.mouse.move(1, 1)
                        a.configure('button-focus', 1)
                        page.evaluate('cuiGallery.exports.gallery_focus(0xffffffff); cuiGallery.render();')
                        page.locator('canvas').focus()
                        page.keyboard.press('Tab')
                        page.wait_for_function('''()=>{const e=cuiGallery.exports;
                          return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>
                            e.gallery_command(i,0)===7 && e.gallery_shadow_value(i,9)===0 &&
                            e.gallery_shadow_value(i,10)===4);}''')
                        assert [(v['type'], v['v'][9], v['v'][10]) for v in shadows()] == [(7, 0, 4)]
                        x, y, w, _ = geometry
                        sample = [x + w / 2, y - 2]
                        pixel = '''([x,y])=>{const c=document.querySelector('canvas'),s=c.width/c.clientWidth;
                          return [...c.getContext('2d').getImageData(Math.floor(x*s),Math.floor(y*s),1,1).data];}'''
                        variant = page.evaluate(pixel, sample)
                        a.configure('button-focus', 2)
                        assert [(v['type'], v['v'][9], v['v'][10]) for v in shadows()] == [(7, 0, 4)]
                        assert page.evaluate(pixel, sample) != variant
                        focused = a.target(label)['f']
                        assert focused[7] and focused[1:5] == geometry
                        text = page.locator('#snippet').inner_text()
                        assert 'cui_button_surface_focus_ex' in text and 'CUI_BUTTON_FOCUS_OUTER_RING' in text
                        code(name)
                        results[-1]['focus_treatment_with_shadow'] = True
                    elif name == 'Slider':
                        old = page.evaluate('cuiGallery.exports.gallery_control_stats(15)')
                        page.mouse.click(point['x'], point['y'])
                        expected = 0 if old == 100 else 100
                        page.keyboard.press('Home' if expected == 0 else 'End')
                        page.wait_for_timeout(80)
                        assert page.evaluate('cuiGallery.exports.gallery_control_stats(15)') == expected
                        assert old != expected and shadows()[0]['type'] == 8
                    else:
                        old = a.target(label)['f'][6]
                        page.mouse.click(point['x'], point['y'])
                        page.wait_for_timeout(80)
                        assert a.target(label)['f'][6] != old, name
                        clean()
                        assert shadows()
                    # Named indicators must remain aligned over design-token changes.
                    if name != 'Slider':
                        for size in (1, 6):
                            a.configure('design-size', size)
                            assert shadows() or name == 'Button' and page.locator('#disabled').is_checked()
                            clean()
                    a.configure('control-shadows', False)
                    assert shadows() == []
                    clean()
                    if name == 'Slider':
                        page.evaluate('cuiGallery.exports.gallery_slider_legacy_fixture(0)')
                check_checkbox_gradients(a, args.compile_usage)
                results.append({'name': 'Checkbox indicator fills', 'width': width, 'dpr': dpr})
                check_radio_gradients(a, args.compile_usage)
                results.append({'name': 'Radio indicator fills', 'width': width, 'dpr': dpr})
                check_slider_gradients(a, args.compile_usage)
                results.append({'name': 'Slider part fills', 'width': width, 'dpr': dpr})
                check_toggle_gradients(a, args.compile_usage)
                clean()
                results.append({'name': 'Toggle surface fills', 'width': width, 'dpr': dpr})
                check_progress_gradients(a, args.compile_usage)
                clean()
                results.append({'name': 'Progress part fills and motion', 'width': width, 'dpr': dpr})
                if width == 1280:
                    check_switch_gradients(a, args.compile_usage)
                    check_control_cursors(a, args.compile_usage)
                page.close()
            browser.close()
    finally:
        server.shutdown()
    if args.report:
        args.report.write_text(json.dumps({'status': 'passed', 'cases': results}, indent=2) + '\n')
    print('PASS actual gallery control shadows, state fills, cursors, geometry and values')


if __name__ == '__main__': main()
