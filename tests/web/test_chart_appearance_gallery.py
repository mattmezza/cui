# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual gallery Chart pixels, tooltip appearance and series controls."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import threading
from playwright.sync_api import expect, sync_playwright
from test_touch_components import Audit

COMMANDS = """()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from(
 {length:e.gallery_count()},(_,i)=>({type:e.gallery_command(i,0),
 rect:[1,2,3,4].map(j=>e.gallery_command(i,j)),alpha:e.gallery_command(i,8),
 size:e.gallery_command(i,11),mono:!!e.gallery_command(i,24),
 text:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
 e.gallery_command_length(i)))}));}"""

STROKE_PROFILE = """(scheme)=>{
  const e=cuiGallery.exports,canvas=document.querySelector('#preview');
  const image=Array.from({length:e.gallery_count()},(_,i)=>i)
    .find(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap(i,1)>0);
  if(image===undefined)throw Error('Missing Chart bitmap');
  const [x,y,w,h]=[1,2,3,4].map(field=>e.gallery_command(image,field));
  const scale=canvas.width/canvas.clientWidth;
  const [left,right,top,bottom]=[x+w*.08,x+w*.92,y,y+h].map(v=>Math.round(v*scale));
  const pixels=canvas.getContext('2d').getImageData(left,top,right-left,bottom-top);
  const color=cuiGallery.themes.find(t=>t.id==='default-'+scheme).colors['chart.2'];
  const signal=parseInt(color.slice(5,7),16)-parseInt(color.slice(1,3),16);
  let minThickness=Infinity,minPeak=Infinity,breaks=0;
  for(let col=0;col<pixels.width;col++){
    let sum=0,peak=0;
    for(let row=0;row<pixels.height;row++){
      const at=(row*pixels.width+col)*4;
      // The default light and dark palettes use neutral grid and background colors.
      const coverage=Math.max(0,(pixels.data[at+2]-pixels.data[at])/signal);
      sum+=coverage;
      peak=Math.max(peak,coverage);
    }
    minThickness=Math.min(minThickness,sum/scale);
    minPeak=Math.min(minPeak,peak);
    if(peak<.75)breaks++;
  }
  return {minThickness,minPeak,breaks,scale};
}"""


DOT_PROFILE = """([scheme,centerY])=>{
  const e=cuiGallery.exports, canvas=document.querySelector('#preview');
  const image=Array.from({length:e.gallery_count()},(_,i)=>i)
    .find(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap(i,1)>0);
  if(image===undefined)throw Error('Missing Chart bitmap');
  const [x,y,w,h]=[1,2,3,4].map(field=>e.gallery_command(image,field));
  const scale=canvas.width/canvas.clientWidth, cx=(x+w/5)*scale;
  const left=Math.round(cx)-Math.ceil(5*scale), top=Math.round(y*scale);
  const pixels=canvas.getContext('2d').getImageData(left,top,2*Math.ceil(5*scale)+1,
      Math.round((y+h)*scale)-top);
  const color=cuiGallery.themes.find(t=>t.id==='default-'+scheme).colors['chart.2'];
  const signal=parseInt(color.slice(5,7),16)-parseInt(color.slice(1,3),16);
  function ink(col,row){
    const at=(row*pixels.width+col)*4;
    return Math.max(0,(pixels.data[at+2]-pixels.data[at])/signal);
  }
  const col=Math.floor(cx)-left;
  const center=Array.from({length:pixels.height},(_,i)=>i).filter(i=>ink(col,i)>.75);
  if(!center.length)throw Error('Missing line at February');
  const cy=centerY ?? center.reduce((sum,i)=>sum+i+.5,0)/center.length;
  const sample=(dx,dy)=>ink(Math.floor(cx+dx*scale)-left,Math.floor(cy+dy*scale));
  return {cy,bottom:sample(0,2.8),outer:sample(0,5.6),corner:sample(3.3,3.3)};
}"""


def wait_for_chart_change(page, action):
    before = page.evaluate('cuiGallery.exports.gallery_chart_stats(4)')
    action()
    page.wait_for_function('before=>cuiGallery.exports.gallery_chart_stats(4)>before', arg=before)


def verify_dots(page, scheme):
    dots = page.get_by_role('checkbox', name='Data points')
    assert not dots.is_checked()
    baseline = page.evaluate(DOT_PROFILE, [scheme, None])
    assert baseline['bottom'] < .2, baseline
    wait_for_chart_change(page, dots.check)
    shown = page.evaluate(DOT_PROFILE, [scheme, baseline['cy']])
    assert shown['bottom'] > .75 and shown['outer'] < .2 and shown['corner'] < .4, shown
    wait_for_chart_change(page, dots.uncheck)
    assert page.evaluate(DOT_PROFILE, [scheme, baseline['cy']]) == baseline


def verify_stroke_pixels(browser, url):
    for width, scale, scheme in [(1280, 1, 'light'), (1280, 2, 'dark'), (390, 2, 'light')]:
        page = browser.new_page(viewport={'width': width, 'height': 900},
                                device_scale_factor=scale, color_scheme=scheme)
        try:
            page.goto(url + '/#Chart')
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
            curve = page.locator('#chart-curve')
            for value in ['0', '1', '2']:
                if curve.input_value() != value:
                    wait_for_chart_change(page, lambda: curve.select_option(value))
                profile = page.evaluate(STROKE_PROFILE, scheme)
                assert abs(profile['scale'] - scale) < .01, profile
                assert profile['minThickness'] >= 1.5 and profile['breaks'] == 0, (
                    width, scale, scheme, value, profile)
            wait_for_chart_change(page, lambda: curve.select_option('0'))
            verify_dots(page, scheme)
            kind = page.locator('#chart-kind')
            wait_for_chart_change(page, lambda: kind.select_option('1'))  # Area
            assert page.locator('#chart-dots-control').is_hidden()
            wait_for_chart_change(page, lambda: kind.select_option('4'))  # Radar
            assert page.locator('#chart-dots-control').is_visible()
        finally:
            page.close()


def verify_category_fit(browser, url):
    names = {'January planning', 'February review', 'March rollout',
             'April training', 'May migration', 'June reporting'}
    for kind in ['0', '1']:
        page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
        try:
            page.goto(url + '/#Chart')
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
            if kind != '0':
                wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option(kind))
            wait_for_chart_change(page, page.get_by_role('checkbox', name='Long category labels').check)

            def visible_labels():
                commands = page.evaluate(COMMANDS)
                image = next(c for c in commands if c['type'] == 5)
                left, _, width, _ = image['rect']
                labels = [c for c in commands if c['type'] == 2 and c['text'] in names]
                labels.sort(key=lambda c: c['rect'][0])
                previous = left - 4
                for c in labels:
                    x, _, w, _ = c['rect']
                    assert x + .1 >= previous + 4 and x + w <= left + width + .1, labels
                    previous = x + w
                return {c['text'] for c in labels}

            assert visible_labels() == names
            page.set_viewport_size({'width': 390, 'height': 900})
            page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]<350)')
            narrow = visible_labels()
            assert {'January planning', 'June reporting'}.issubset(narrow) and narrow < names, narrow
            page.set_viewport_size({'width': 1280, 'height': 900})
            page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]>500)')
            assert visible_labels() == names
        finally:
            page.close()


def verify_value_axis_fit(browser, url):
    page = browser.new_page(viewport={'width': 390, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        value_axis = page.get_by_role('checkbox', name='Value axis')
        kind = page.locator('#chart-kind')

        def value_captions():
            commands = page.evaluate(COMMANDS)
            image = next(c for c in commands if c['type'] == 5)
            _, top, _, height = image['rect']
            labels = [c for c in commands if c['type'] == 2 and c['alpha'] > 0 and
                      re.fullmatch(r'-?\d+(?:\.\d+)?', c['text'])]
            labels.sort(key=lambda c: c['rect'][1])
            previous = top - 4
            for label in labels:
                _, y, _, h = label['rect']
                assert y + .1 >= previous + 4 and y + h <= top + height + .1, labels
                previous = y + h
            return labels

        for chart_kind in ['0', '1', '2']:
            if kind.input_value() != chart_kind:
                wait_for_chart_change(page, lambda: kind.select_option(chart_kind))
            assert not value_captions()
            wait_for_chart_change(page, value_axis.check)
            captions = value_captions()
            assert 1 < len(captions) < 24, (chart_kind, captions)
            wait_for_chart_change(page, value_axis.uncheck)
            assert not value_captions()
        wait_for_chart_change(page, lambda: kind.select_option('4'))
        assert value_axis.is_hidden()
    finally:
        page.close()


def verify_axis_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        wait_for_chart_change(page, page.get_by_role('checkbox', name='Value axis').check)
        page.get_by_role('checkbox', name='Larger labels').check()
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.text==="Jan"&&c.size===14&&c.mono)')

        def captions():
            commands = page.evaluate(COMMANDS)
            x, y, width, height = next(cmd['rect'] for cmd in commands if cmd['type'] == 5)
            categories, values = [], []
            for cmd in commands:
                if cmd['type'] != 2 or not cmd['alpha']:
                    continue
                text = cmd['text']
                if text in {'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun'}:
                    categories.append(cmd)
                elif re.fullmatch(r'-?\d+(?:\.\d+)?', text):
                    values.append(cmd)
            assert len(categories) >= 2 and len(values) >= 2, (categories, values)
            baseline = page.evaluate("""() => {
                const e = cuiGallery.exports;
                const image = Array.from({length: e.gallery_count()}, (_, i) => i)
                    .find(i => e.gallery_command(i, 0) === 5 && e.gallery_bitmap(i, 1) > 0);
                const width = e.gallery_bitmap(image, 0), height = e.gallery_bitmap(image, 1);
                const bytes = new Uint8Array(e.memory.buffer);
                const start = e.gallery_bitmap_pixels(image), stride = e.gallery_bitmap(image, 2);
                const pixel = (x, y) => Array.from(bytes.subarray(start + y * stride + x * 4,
                    start + y * stride + x * 4 + 4)).join(',');
                // The 18px line, 6px gap and 2px bottom clearance are rasterized at 2×.
                const row = height - 52;
                const x = Math.floor(width * .8);
                if (pixel(x, row) === pixel(x, row + 2) ||
                    pixel(x, height - 18) !== pixel(x, row + 2))
                    throw new Error('Chart bitmap did not move its category baseline');
                return row * e.gallery_command(image, 4) / height;
            }""")
            assert all(cmd['rect'][1] >= y + baseline + 5.9 for cmd in categories), categories
            assert all(cmd['rect'][1] + cmd['rect'][3] <= y + baseline + .1 for cmd in values), values
            for cmd in categories + values:
                cx, cy, w, h = cmd['rect']
                assert cmd['size'] == 14 and cmd['mono'], cmd
                assert x - .1 <= cx and cx + w <= x + width + .1, cmd
                assert y - .1 <= cy and cy + h <= y + height + .1, cmd
            return {cmd['text'] for cmd in categories}

        assert len(captions()) == 6
        page.set_viewport_size({'width': 390, 'height': 900})
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]<350)')
        assert {'Jan', 'Jun'}.issubset(captions())
    finally:
        page.close()


def verify_banded_axis_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        for kind in ('2', '5'):
            wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option(kind))
            page.get_by_role('checkbox', name='Larger labels').check()
            page.wait_for_function(
                '(' + COMMANDS + ')().some(c=>c.text==="Feb"&&c.size===14&&c.mono)')
            commands = page.evaluate(COMMANDS)
            x, y, width, height = next(c['rect'] for c in commands if c['type'] == 5)
            labels = [c for c in commands if c['type'] == 2 and
                      c['text'] in {'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun'}]
            assert len(labels) == 6, labels
            assert all(y + height - 26 + 3.9 <= c['rect'][1] and
                       c['rect'][1] + c['rect'][3] <= y + height - 1.9 for c in labels), labels
            assert page.evaluate("""() => {
                const e = cuiGallery.exports;
                const image = Array.from({length: e.gallery_count()}, (_, i) => i)
                    .find(i => e.gallery_command(i, 0) === 5 && e.gallery_bitmap(i, 1) > 0);
                const row = e.gallery_bitmap(image, 1) - 52;
                const start = e.gallery_bitmap_pixels(image);
                const stride = e.gallery_bitmap(image, 2);
                const bytes = new Uint8Array(e.memory.buffer);
                const pixel = y => bytes.subarray(start + y * stride + 4, start + y * stride + 8)
                    .join(',');
                return pixel(row) !== pixel(row + 2) && pixel(row + 2) === pixel(row + 34);
            }""")
            canvas = page.locator('#preview').bounding_box()
            page.mouse.move(canvas['x'] + x + width / 2, canvas['y'] + y + height - 8)
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)>6')
            page.mouse.move(canvas['x'] + x + width / 2, canvas['y'] + y + height - 34)
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)<6')
            page.get_by_role('checkbox', name='Larger labels').uncheck()
    finally:
        page.close()


def verify_bar_value_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option('2'))
        page.get_by_role('checkbox', name='Larger labels').check()
        page.get_by_role('checkbox', name='Bar values').check()
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.text==="53"&&c.size===14&&c.mono)')

        for width in (1280, 390):
            page.set_viewport_size({'width': width, 'height': 900})
            if width == 390:
                page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]<350)')
            commands = page.evaluate(COMMANDS)
            x, y, w, h = next(c['rect'] for c in commands if c['type'] == 5)
            values = [c for c in commands if c['type'] == 2 and c['text'].isdecimal() and
                      c['size'] == 14 and c['mono']]
            assert {c['text'] for c in values} == {'28', '36', '31', '46', '39', '53'}, values
            peak = next(c['rect'] for c in values if c['text'] == '53')
            center = peak[0] + peak[2] / 2
            assert x <= peak[0] and peak[0] + peak[2] <= x + w and y <= peak[1], peak
            assert peak[1] + peak[3] <= y + 20.1, peak
            assert page.evaluate("""center => {
                const e = cuiGallery.exports;
                const image = Array.from({length: e.gallery_count()}, (_, i) => i)
                    .find(i => e.gallery_command(i, 0) === 5 && e.gallery_bitmap(i, 1) > 0);
                const x = e.gallery_command(image, 1), w = e.gallery_command(image, 3);
                const start = e.gallery_bitmap_pixels(image);
                const stride = e.gallery_bitmap(image, 2);
                const dx = Math.floor((center - x) * stride / (w * 4)) * 4;
                const bytes = new Uint8Array(e.memory.buffer);
                const pixel = row => bytes.subarray(start + row * stride + dx,
                                                     start + row * stride + dx + 4).join(',');
                return pixel(42) === pixel(1) && pixel(46) !== pixel(1);
            }""", center)
            canvas = page.locator('#preview').bounding_box()
            page.mouse.move(canvas['x'] + center, canvas['y'] + y + 12)
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)>6')
            page.mouse.move(canvas['x'] + center, canvas['y'] + y + min(34, h / 2))
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)===5')
            page.mouse.move(2, 2)
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)>6')
    finally:
        page.close()


def verify_sankey_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option('6'))
        wait_for_chart_change(page, page.get_by_role('checkbox', name='Labels', exact=True).check)
        names = {'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun'}

        def captions(size):
            commands = page.evaluate(COMMANDS)
            x, y, w, h = next(c['rect'] for c in commands if c['type'] == 5)
            labels = {c['text']: c for c in commands if c['type'] == 2 and c['text'] in names}
            assert labels.keys() == names, labels
            for caption in labels.values():
                assert caption['size'] == size and caption['mono'] == (size == 14), caption
                cx, cy, cw, ch = caption['rect']
                assert x - .1 <= cx and cx + cw <= x + w + .1, caption
                assert y - .1 <= cy and cy + ch <= y + h + .1, caption

        def set_larger(enabled):
            before = page.evaluate('cuiGallery.exports.gallery_chart_stats(3)')
            page.get_by_role('checkbox', name='Larger labels').set_checked(enabled)
            page.wait_for_function('before=>cuiGallery.exports.gallery_chart_stats(3)>before',
                                   arg=before)

        captions(10)
        set_larger(True)
        captions(14)
        page.set_viewport_size({'width': 390, 'height': 900})
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]<350)')
        captions(14)
        set_larger(False)
        captions(10)
    finally:
        page.close()


def verify_pie_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option('3'))
        larger = page.get_by_role('checkbox', name='Larger labels')
        expect(larger).to_be_hidden()
        page.get_by_role('checkbox', name='Labels', exact=True).check()
        larger.check()
        page.wait_for_function(
            '(' + COMMANDS + ')().some(c=>c.text==="January planning"&&c.size===14&&c.mono)')

        def captions(expect_ellipsis):
            commands = page.evaluate(COMMANDS)
            x, y, w, h = next(c['rect'] for c in commands if c['type'] == 5)
            labels = [c for c in commands if c['type'] == 2 and c['size'] == 14 and c['mono']]
            rows = {0: set(), 1: set()}
            assert bool([c for c in labels if c['text'] == '…']) == expect_ellipsis, labels
            for caption in labels:
                cx, cy, cw, ch = caption['rect']
                assert x + 1.9 <= cx and cx + cw <= x + w - 1.9, caption
                assert y + 1.9 <= cy and cy + ch <= y + h - 1.9 and ch == 18, caption
                rows[int(cx > x + w / 2)].add(round(cy, 3))
            assert sum(map(len, rows.values())) == 6, labels
            for side in rows.values():
                ordered = sorted(side)
                assert all(b - a >= 19.99 for a, b in zip(ordered, ordered[1:])), labels

        captions(expect_ellipsis=False)
        page.set_viewport_size({'width': 390, 'height': 900})
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]<350)')
        captions(expect_ellipsis=True)
    finally:
        page.close()


def verify_radar_typography(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2)
    try:
        page.goto(url + '/#Chart')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Chart"')
        wait_for_chart_change(page, lambda: page.locator('#chart-kind').select_option('4'))
        page.get_by_role('checkbox', name='Larger labels').check()
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.text==="Jan"&&c.size===14&&c.mono)')
        names = {'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun'}

        def captions():
            commands = page.evaluate(COMMANDS)
            x, y, w, h = next(c['rect'] for c in commands
                              if c['type'] == 5 and c['rect'][2] >= 100)
            labels = {c['text']: c for c in commands if c['type'] == 2 and c['text'] in names}
            assert labels.keys() == names, labels
            for caption in labels.values():
                assert caption['size'] == 14 and caption['mono'], caption
                cx, cy, cw, ch = caption['rect']
                assert x - .1 <= cx and cx + cw <= x + w + .1, caption
                assert y - .1 <= cy and cy + ch <= y + h + .1, caption

        captions()
        page.set_viewport_size({'width': 390, 'height': 900})
        page.wait_for_function(
            '(' + COMMANDS + ')().some(c=>c.type===5&&c.rect[2]>=100&&c.rect[2]<350)')
        captions()
        page.get_by_role('checkbox', name='Series legend').check()
        page.wait_for_function('(' + COMMANDS + ')().some(c=>c.text==="Plan"&&c.size===14&&c.mono)')
        captions()
    finally:
        page.close()


def verify_series_legend(browser, url):
    audit = Audit(browser, url)
    page = audit.page
    page.set_viewport_size({'width': 390, 'height': 900})
    page.emulate_media(color_scheme='light', reduced_motion='reduce')
    try:
        audit.route('Chart')
        kind = page.locator('#chart-kind')
        legend = page.get_by_role('checkbox', name='Series legend')
        activity = page.get_by_role('checkbox', name='Activity', exact=True)
        plan = page.get_by_role('checkbox', name='Plan', exact=True)
        checkbox_role = 2  # CUI_ROLE_CHECKBOX
        wait_for_chart_change(page, legend.check)
        expect(page.locator('#snippet')).to_contain_text('cui_chart_project_series_v1(')

        def verify_mask(mask, activity_color):
            page.wait_for_function('m=>cuiGallery.exports.gallery_chart_stats(8)===m', arg=mask)
            expected = [(mask & bit) == 0 for bit in (1, 2)]
            expect(activity).to_have_attribute('aria-checked', str(expected[0]).lower())
            expect(plan).to_have_attribute('aria-checked', str(expected[1]).lower())
            pixels = page.evaluate('''primary=>{
                const e=cuiGallery.exports;
                const image=Array.from({length:e.gallery_count()},(_,i)=>i)
                   .find(i=>e.gallery_command(i,0)===5&&e.gallery_command(i,4)>100);
                if(image===undefined)return null;
                const theme=cuiGallery.themes.find(t=>t.id==='default-light');
                const swatches=[primary,'chart.3'].map(token=>
                   [1,3,5].map(i=>parseInt(theme.colors[token].slice(i,i+2),16)));
                const bytes=new Uint8Array(e.memory.buffer,e.gallery_bitmap_pixels(image),
                   e.gallery_bitmap(image,1)*e.gallery_bitmap(image,2));
                const counts=[0,0];
                for(let i=0;i<bytes.length;i+=4){
                   if(bytes[i+3]!==255)continue;
                   for(let c=0;c<2;c++)if(swatches[c].every((v,k)=>bytes[i+k]===v))counts[c]++;
                }
                return counts;
            }''', activity_color)
            if mask == 3:
                assert pixels is None, pixels
                audit.assert_shows_text('No visible series')
            else:
                assert pixels and [n > 0 for n in pixels] == expected, (
                    kind.input_value(), mask, pixels)
            assert page.evaluate('cuiGallery.exports.gallery_error()') == 0

        for value in ['0', '1', '4']:
            if kind.input_value() != value:
                wait_for_chart_change(page, lambda: kind.select_option(value))
            color = 'chart.1' if value == '4' else 'chart.2'
            verify_mask(0, color)
            audit.tap(audit.target('Activity', checkbox_role))
            verify_mask(1, color)
            audit.tap(audit.target('Plan', checkbox_role))
            verify_mask(3, color)
            audit.tap(audit.target('Activity', checkbox_role))
            verify_mask(2, color)
            audit.tap(audit.target('Plan', checkbox_role))
            verify_mask(0, color)
        wait_for_chart_change(page, lambda: kind.select_option('2'))
        expect(legend).to_be_hidden()
        expect(page.locator('#snippet')).not_to_contain_text('cui_chart_project_series_v1(')
        expect(activity).to_have_count(0)
        expect(plan).to_have_count(0)
        assert not audit.errors, audit.errors
    finally:
        page.close()


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--directory',type=Path,default=Path('build/web'))
    p.add_argument('--chromium')
    args=p.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self,*args): pass
    server=ThreadingHTTPServer(('127.0.0.1',0),partial(Handler,directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever,daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser=pw.chromium.launch(headless=True,**({'executable_path':args.chromium} if args.chromium else {}))
            url=f'http://127.0.0.1:{server.server_port}'
            verify_stroke_pixels(browser, url)
            verify_category_fit(browser, url)
            verify_value_axis_fit(browser, url)
            verify_axis_typography(browser, url)
            verify_banded_axis_typography(browser, url)
            verify_bar_value_typography(browser, url)
            verify_sankey_typography(browser, url)
            verify_radar_typography(browser, url)
            verify_pie_typography(browser, url)
            verify_series_legend(browser, url)
            audit=Audit(browser,url)
            for width in [1280,390]:
                audit.page.set_viewport_size({'width':width,'height':900})
                audit.route('Chart')
                assert audit.page.locator('#chart-tooltip-appearance').is_visible()
                assert audit.page.locator('#chart-tooltip-appearance').input_value()==('0' if width==1280 else '2')
                for custom in [False,True]:
                    audit.configure('chart-custom-rows',custom)
                    sizes=[]
                    for appearance in [0,1,2]:
                        audit.page.locator('#chart-tooltip-appearance').select_option(str(appearance))
                        audit.page.wait_for_function('cuiGallery.exports.gallery_chart_stats(7)==='+str(appearance))
                        target=audit.target('Project activity chart')
                        point=audit.point(target,.08,.4)
                        audit.page.mouse.move(point['x'],point['y'])
                        wanted='Reporting period' if custom else 'Project activity chart'
                        # Automatic fallback uses the chart's supplied series name.
                        audit.page.wait_for_function('('+COMMANDS+')().some(c=>c.type===2&&c.alpha>0&&c.text==='+repr(wanted)+')')
                        commands=audit.page.evaluate(COMMANDS)
                        row=next(c for c in commands if c['type']==2 and c['alpha']>0 and c['text']==wanted)
                        sizes.append(row['rect'][3])
                        if appearance==2:
                            # Bare content begins at the plot origin, with a swatch slot
                            # only for automatic series rows; plain copied rows have none.
                            assert row['rect'][0] < target['f'][1]+40,(target,row)
                        else:
                            assert row['rect'][0] > target['f'][1]+40,(target,row)
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()')==0
                    assert sizes[1]==sizes[2] and sizes[0]!=sizes[1],sizes
            audit.page.locator('#component-guides').get_by_role('link',name='Opt-in Chart tooltip appearance').click()
            audit.page.locator('#docs-title').filter(has_text='Opt-in Chart tooltip appearance').wait_for(state='visible')
            assert audit.page.get_by_role('heading',name='Opt-in Chart tooltip appearance',exact=True).count()==1
            assert audit.page.locator('#doc-opt-in-chart-tooltip-appearance').count()==1
            assert not audit.errors,audit.errors
            browser.close()
        print('PASS gallery curve and dot pixels at desktop/mobile and 1×/2×, adaptive axis labels and typography with Bar and Candlestick category lanes, Bar value clearance, Pie and Radar captions, touch series legends, tooltip placement, rows and linked guide')
    finally:
        server.shutdown()

if __name__=='__main__': main()
