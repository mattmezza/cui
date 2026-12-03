#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Actual WASM Stepper requests and Canvas connector/icon evidence; no desktop."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import tempfile
import threading
from playwright.sync_api import sync_playwright

TARGET = '''name=>{const w=cuiGallery.exports,d=new TextDecoder();
 for(let i=0;i<w.gallery_semantic_count();i++){
 const nameAt=d.decode(new Uint8Array(w.memory.buffer,w.gallery_semantic_name(i),w.gallery_semantic_length(i)));
 if(nameAt===name)return {i,x:w.gallery_semantic(i,1),y:w.gallery_semantic(i,2),w:w.gallery_semantic(i,3),h:w.gallery_semantic(i,4)};
 }throw Error('Missing '+name);}'''
COMMANDS = '''()=>{const w=cuiGallery.exports,d=new TextDecoder();return Array.from({length:w.gallery_count()},(_,i)=>({
 i,type:w.gallery_command(i,0),x:w.gallery_command(i,1),y:w.gallery_command(i,2),w:w.gallery_command(i,3),h:w.gallery_command(i,4),
 color:[5,6,7,8].map(f=>w.gallery_command(i,f)),radius:w.gallery_command(i,9),
 font:w.gallery_command(i,11),family:w.gallery_command_family(i),
 text:d.decode(new Uint8Array(w.memory.buffer,w.gallery_command_text(i),w.gallery_command_length(i))),
 bitmap:Array.from({length:14},(_,f)=>w.gallery_bitmap(i,f))}));}'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--source-root', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--chromium')
    args = parser.parse_args()
    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(args.directory.resolve())))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    snippets = []
    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(headless=True, **({'executable_path': args.chromium} if args.chromium else {}))
            for width, dpr, touch in ((1440, 1, False), (1440, 2, False), (390, 2, True)):
                context = browser.new_context(viewport={'width': width, 'height': 1000 if not touch else 844},
                                              device_scale_factor=dpr, has_touch=touch, is_mobile=touch,
                                              color_scheme='dark' if not touch and dpr == 2 else 'light')
                page = context.new_page()
                errors = []
                page.on('pageerror', lambda error: errors.append(str(error)))
                page.goto(f'http://127.0.0.1:{server.server_port}/#Stepper')
                page.wait_for_function('window.cuiGallery?.renderedComponent==="Stepper"')
                def commands():
                    return page.evaluate(COMMANDS)
                def painted(text):
                    page.wait_for_function('(text)=>('+COMMANDS+')().some(c=>c.text.includes(text))', arg=text)
                def change(id, value):
                    control = page.locator('#'+id)
                    # A pending paint can run while Playwright locates the control.
                    # Read the frame at the change event so we wait for its paint.
                    change_frame = control.evaluate_handle('''select => {
                        const change = {frame: null};
                        select.addEventListener('change', () => { change.frame = cuiGallery.frame; },
                                                {capture: true, once: true});
                        return change;
                    }''')
                    try:
                        control.select_option(str(value))
                        before = change_frame.evaluate('change => change.frame')
                    finally:
                        change_frame.dispose()
                    assert before is not None, id
                    page.wait_for_function('(f)=>cuiGallery.frame>f', arg=before)
                def click(name):
                    t = page.evaluate(TARGET, name)
                    page.locator('#preview').scroll_into_view_if_needed()
                    box = page.locator('#preview').bounding_box()
                    x, y = box['x']+t['x']+t['w']/2, box['y']+t['y']+t['h']/2
                    before = page.evaluate('cuiGallery.frame')
                    if touch:
                        page.touchscreen.tap(x, y)
                    else:
                        page.mouse.click(x, y)
                    page.wait_for_function('(f)=>cuiGallery.frame>f', arg=before)
                def sample(command, fx=.5, fy=.5):
                    return page.evaluate('''([c,fx,fy])=>{const a=document.querySelector('#preview'),d=a.width/a.clientWidth;
                     return [...a.getContext('2d').getImageData(Math.floor((c.x+c.w*fx)*d),Math.floor((c.y+c.h*fy)*d),1,1).data];}''', [command, fx, fy])
                def geometry(vertical, diameter=24, thickness=2, span=20, icons=0):
                    # Requests update the owner for the next submission. Advance
                    # that ordinary paint frame before comparing pixels/commands.
                    page.evaluate('cuiGallery.render();cuiGallery.render()')
                    cs = commands()
                    separators = [c for c in cs if c['type'] == 0 and
                                  abs(c['w']-(thickness if vertical else span)) < .01 and
                                  abs(c['h']-(span if vertical else thickness)) < .01]
                    assert len(separators) == 2, (width, dpr, [c for c in cs if c['type']==0])
                    indicators = [c for c in cs if c['type'] == 0 and
                                  abs(c['w']-diameter) < .01 and abs(c['h']-diameter) < .01 and
                                  abs(c['radius']-diameter/2) < .01]
                    assert len(indicators) == 3, (width, dpr, indicators)
                    for c in separators:
                        px = sample(c)
                        # Fractional XS/scale strokes cover only part of a physical
                        # pixel. Compare the visible composite against area coverage.
                        bg_command = dict(c)
                        bg_command['x' if vertical else 'y'] -= 3
                        bg = sample(bg_command)
                        dx, dy = int((c['x']+c['w']/2)*dpr), int((c['y']+c['h']/2)*dpr)
                        coverage = max(0, min(dx+1, (c['x']+c['w'])*dpr)-max(dx, c['x']*dpr)) * max(0, min(dy+1, (c['y']+c['h'])*dpr)-max(dy, c['y']*dpr))
                        expected = [round(c['color'][i]*coverage+bg[i]*(1-coverage)) for i in range(4)]
                        assert all(abs(px[i]-expected[i]) <= 3 for i in range(4)), (px, expected, c)
                    images = [c for c in cs if c['type'] == 5 and c['bitmap'][:3] == [8, 8, 32]]
                    assert len(images) == icons, images
                    ordinals = [c for c in cs if c['type']==2 and c['text'] in ('1','2','3')]
                    assert len(ordinals) == (3 if not icons and page.locator('#stepper-density').input_value()!='1' else 0)
                    if icons:
                        assert images[0]['w'] == diameter and images[0]['h'] == diameter
                        assert images[0]['bitmap'][9] == 1
                        tint = images[0]['bitmap'][10:14]
                        solid, empty = sample(images[0], 4.5/8, 4.5/8), sample(images[0], 2.5/8, 2.5/8)
                        assert all(abs(solid[i]-tint[i]) <= 8 for i in range(4)), (solid, tint)
                        assert sum(abs(solid[i]-empty[i]) for i in range(3)) > 60, (solid, empty)
                    return separators, indicators
                def fit_axis(vertical):
                    page.wait_for_function(
                        """vertical => {
                            const bounds = """ + TARGET + """;
                            const details = bounds('Details'), finish = bounds('Finish');
                            const width = document.querySelector('#preview').clientWidth;
                            if (finish.x + finish.w > width + .01) return false;
                            return vertical
                                ? Math.abs(finish.x - details.x) < .01 && finish.y > details.y
                                : finish.x > details.x && Math.abs(finish.y - details.y) < .01;
                        }""", arg=vertical, timeout=5000)

                def fill_geometry(vertical):
                    fit_axis(vertical)
                    cs = commands()
                    stroke, length = ('w', 'h') if vertical else ('h', 'w')
                    connectors = [c for c in cs if c['type'] == 0 and
                                  abs(c[stroke] - 2) < .01 and c[length] > 40]
                    assert len(connectors) == 2, connectors
                    for connector in connectors:
                        assert sample(connector) == connector['color']
                    indicators = [c for c in cs if c['type'] == 0 and
                                  abs(c['w'] - 24) < .01 and abs(c['h'] - 24) < .01 and
                                  abs(c['radius'] - 12) < .01]
                    assert len(indicators) == 3, indicators
                    return sorted(indicators, key=lambda c: c['y' if vertical else 'x'])

                def hover_indicator(command, fraction):
                    canvas = page.locator('#preview')
                    canvas.scroll_into_view_if_needed()
                    canvas_box = canvas.bounding_box()
                    page.mouse.move(canvas_box['x'] + command['x'] + command['w'] * fraction,
                                    canvas_box['y'] + command['y'] + command['h'] / 2)

                def wait_for_indicator_paint(previous):
                    page.wait_for_function(
                        """previous => (""" + COMMANDS + """)().some(command =>
                            ['type', 'x', 'y', 'w', 'h', 'radius'].every(
                                key => command[key] === previous[key]) &&
                            command.color.some((channel, i) => channel !== previous.color[i]))""",
                        arg=previous, timeout=5000)

                assert page.locator('#stepper-mode').input_value() == '2'
                assert page.locator('#stepper-axis').input_value() == '2'
                painted('Step 1 of 3')
                snippets.append(page.locator('#snippet').inner_text())
                assert 'cui_stepper_present(' in snippets[-1]
                indicators = fill_geometry(touch)
                if not touch:
                    # The unchecked indicator has independent paint for hover and capture.
                    review = indicators[1]
                    hover_indicator(review, .28)
                    wait_for_indicator_paint(review)
                    hovered = fill_geometry(False)[1]
                    assert hovered['color'] != review['color'], (review, hovered)
                    assert sample(hovered, .28) == hovered['color']
                    page.mouse.down()
                    wait_for_indicator_paint(hovered)
                    pressed = fill_geometry(False)[1]
                    assert pressed['color'] != hovered['color'], (pressed, hovered)
                    assert sample(pressed, .28) == pressed['color']
                    frame = page.evaluate('cuiGallery.frame')
                    canvas_box = page.locator('#preview').bounding_box()
                    page.mouse.move(canvas_box['x'] + 5, canvas_box['y'] + 5)
                    page.mouse.up()
                    page.wait_for_function('previous=>cuiGallery.frame>previous', arg=frame)
                    painted('Navigation requests: 0')

                    # Use the same mounted controls through both viewport widths.
                    page.set_viewport_size({'width': 720, 'height': 1000})
                    fill_geometry(True)
                    page.set_viewport_size({'width': width, 'height': 1000})
                    fill_geometry(False)
                    change('stepper-design', 9)
                    fit_axis(True)
                    change('stepper-design', 0)
                    fill_geometry(False)

                # Keep legacy and fixed connectors under the existing input/pixel tests.
                change('stepper-mode', 0)
                change('stepper-axis', 1)
                assert not page.locator('#stepper-density').is_visible()
                painted('Current')
                snippets.append(page.locator('#snippet').inner_text())
                change('stepper-mode', 1)
                assert page.locator('#stepper-density').is_visible()
                geometry(True)
                snippets.append(page.locator('#snippet').inner_text())
                click('Review')
                painted('Navigation requests: 1')
                painted('Confirm details to continue.')
                painted('Step 1 of 3')
                click('Details')
                painted('Navigation requests: 2')
                click('Details confirmed')
                click('Review')
                painted('Step 2 of 3')
                painted('Navigation requests: 3')
                separators, _ = geometry(True)
                assert separators[0]['color'] != separators[1]['color']
                # Keyboard dispatch uses the real previous semantic target.
                target = page.evaluate(TARGET, 'Finish')
                page.evaluate('(i)=>{cuiGallery.exports.gallery_focus(i);cuiGallery.render();}', target['i'])
                page.locator('#preview').focus()
                page.keyboard.press('Enter')
                painted('Step 3 of 3')
                painted('Navigation requests: 4')
                page.keyboard.press('Space')
                painted('Navigation requests: 5')
                page.locator('#disabled').check()
                click('Details')
                painted('Navigation requests: 5')
                painted('Step 3 of 3')
                page.locator('#disabled').uncheck()
                change('stepper-icons', 1)
                geometry(True, icons=3)
                snippets.append(page.locator('#snippet').inner_text())
                for density, side, stroke in ((1, 8, 1.5), (2, 18, 2), (3, 32, 3), (0, 24, 2)):
                    change('stepper-density', density)
                    geometry(True, side, stroke, icons=0 if density == 1 else 3)
                # Shared LG metrics scale source proportions; all tokens remain selectable.
                assert page.locator('#stepper-design option').count() == 15
                change('stepper-design', 5)
                geometry(True, 27, 2.25, 22.5, 3)
                snippets.append(page.locator('#snippet').inner_text())
                change('stepper-design', 0)
                if not touch:
                    change('stepper-axis', 0)
                    geometry(False, span=36, icons=3)
                    snippets.append(page.locator('#snippet').inner_text())
                assert page.evaluate('document.documentElement.scrollWidth<=innerWidth+1')
                change('stepper-mode', 2)
                change('stepper-axis', 2)
                click('Details')
                painted('Step 1 of 3')
                painted('Navigation requests: 6')
                click('Details confirmed')
                click('Review')
                painted('Confirm details to continue.')
                painted('Navigation requests: 7')
                painted('Step 1 of 3')
                click('Details confirmed')
                if touch:
                    click('Review')
                else:
                    target = page.evaluate(TARGET, 'Review')
                    page.evaluate('(i)=>{cuiGallery.exports.gallery_focus(i);cuiGallery.render();}', target['i'])
                    page.locator('#preview').focus()
                    page.keyboard.press('Enter')
                painted('Navigation requests: 8')
                painted('Step 2 of 3')
                snippets.append(page.locator('#snippet').inner_text())
                change('stepper-icons', 0)
                change('stepper-mode', 3)
                change('stepper-axis', 0)
                snippets.append(page.locator('#snippet').inner_text())
                assert 'CUI_STEPPER_LAYOUT_WRAPPED_FILL' in snippets[-1]
                first, middle, last = [page.evaluate(TARGET, n) for n in ('Details', 'Review', 'Finish')]
                assert first['x'] < middle['x'] < last['x']
                assert first['y'] == middle['y'] == last['y']
                assert abs(middle['x']-first['x']-(last['x']-middle['x'])) < .1
                preview_width = page.locator('#preview').evaluate('(c)=>c.clientWidth')
                assert last['x'] + last['w'] <= preview_width
                label_lines = [c for c in commands() if c['type'] == 2 and
                               first['x'] <= c['x'] < middle['x'] and
                               first['y'] <= c['y'] < first['y'] + first['h'] and
                               c['text'] not in ('1', 'Details')]
                assert ''.join(c['text'] for c in label_lines).strip() == 'Confirm before continuing'
                assert len(label_lines) > 1 if touch else len(label_lines) == 1
                assert all(c['x']+c['w'] <= middle['x']+.1 for c in label_lines)
                click('Finish')
                painted('Step 3 of 3')
                click('Review')
                painted('Step 2 of 3')
                change('stepper-axis', 1)
                first, middle = [page.evaluate(TARGET, n) for n in ('Details', 'Review')]
                assert first['x'] == middle['x'] and first['y'] + first['h'] <= middle['y']
                def centered_geometry(vertical):
                    cs = commands()
                    along, size = ('y', 'h') if vertical else ('x', 'w')
                    across, stroke = ('x', 'w') if vertical else ('y', 'h')
                    indicators = sorted(
                        (c for c in cs if c['type'] == 0 and c['radius'] == 12),
                        key=lambda c: c[along])
                    connectors = sorted(
                        (c for c in cs if c['type'] == 0 and c[stroke] == 2),
                        key=lambda c: c[along])
                    assert len(indicators) == 3 and len(connectors) == 2
                    for first, line, following in zip(indicators, connectors, indicators[1:]):
                        assert abs(line[along] - first[along] - first[size] - 4) < .1
                        assert abs(following[along] - line[along] - line[size] - 4) < .1
                        assert abs(line[across] + line[stroke]/2 -
                                   first[across] - first[stroke]/2) < .1
                        assert sample(line) == line['color']
                    for name, marker in zip(('Details', 'Review', 'Finish'), indicators):
                        label = next(c for c in cs if c['type'] == 2 and c['text'] == name)
                        trigger = page.evaluate(TARGET, name)
                        if vertical:
                            assert abs(marker['y']+marker['h']/2-trigger['y']-trigger['h']/2) < .1
                        else:
                            assert abs(label['x']+label['w']/2-marker['x']-marker['w']/2) < .1

                change('stepper-mode', 4)
                centered_geometry(True)
                snippets.append(page.locator('#snippet').inner_text())
                assert 'CUI_STEPPER_LAYOUT_CENTERED_FILL' in snippets[-1]
                change('stepper-axis', 0)
                centered_geometry(False)
                snippets.append(page.locator('#snippet').inner_text())
                click('Finish')
                painted('Step 3 of 3')
                click('Review')
                painted('Step 2 of 3')
                change('stepper-type', 1)
                styled = commands()
                titles = [c for c in styled if c['type'] == 2 and c['text'] == 'Review']
                assert len(titles) == 1 and titles[0]['font'] == 23 and titles[0]['h'] == 31
                assert titles[0]['family'] == 2
                ordinals = [c for c in styled if c['type'] == 2 and c['text'] in ('1', '2', '3')]
                assert len(ordinals) == 3 and all(c['family'] == 0 for c in ordinals)
                painted('Step 2 of 3')
                snippets.append(page.locator('#snippet').inner_text())
                assert 'cui_set_text_defaults_v2' in snippets[-1]
                change('stepper-axis', 2)
                snippets.append(page.locator('#snippet').inner_text())
                assert '23 / theme->font_size' in snippets[-1]
                # Leave every route-owned choice nondefault before SPA navigation.
                change('stepper-mode', 1)
                change('stepper-axis', 0)
                change('stepper-density', 3)
                change('stepper-design', 5)
                page.evaluate("location.hash='Kbd'")
                page.wait_for_function('window.cuiGallery?.renderedComponent==="Kbd"')
                assert not page.locator('#stepper-controls').is_visible()
                page.evaluate("location.hash='Stepper'")
                page.wait_for_function('window.cuiGallery?.renderedComponent==="Stepper"')
                painted('Step 2 of 3')  # SPA route keeps owner data, resets only controls.
                assert page.locator('#stepper-mode').input_value() == '2'
                assert page.locator('#stepper-axis').input_value() == '2'
                assert page.locator('#stepper-density').input_value() == '0'
                assert page.locator('#stepper-icons').input_value() == '0'
                assert page.locator('#stepper-design').input_value() == '0'
                assert page.locator('#stepper-type').input_value() == '0'
                assert not errors, errors
                context.close()
            browser.close()
        # Compile exactly the displayed snippets, not a parallel hand-written example.
        with tempfile.TemporaryDirectory() as temporary:
            for i, code in enumerate(dict.fromkeys(snippets)):
                source = Path(temporary)/f'stepper-{i}.c'
                source.write_text(code)
                subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                                '-I'+str(args.source_root.resolve()/'include'), '-c', str(source),
                                '-o', str(source.with_suffix('.o'))], check=True)
        print('PASS: desktop DPR1/2 + touch390 DPR2 WASM Fill, wrapping, centered connectors, hover/capture pixels, validation, keyboard and touch, legacy layouts, route reset and compiled snippets')
    finally:
        server.shutdown()
        server.server_close()


if __name__ == '__main__':
    main()
