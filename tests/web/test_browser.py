#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Real Chromium tests of the CUI WASM gallery, including repo-relative hosting."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
import threading
from playwright.sync_api import sync_playwright


def verify_disclosure_accessibility(page, component):
    page.evaluate('name=>location.hash=name', component)
    page.wait_for_function('name=>window.cuiGallery?.renderedComponent===name', arg=component)
    names = ['Show details']
    if component == 'Accordion':
        page.locator('#disclosure-mode').select_option('0')
        page.locator('#disclosure-multiple').check()
        names = ['Getting started', 'Configuration']
    current = page.evaluate('''names=>{
        const rows=names.map(name=>
            document.querySelector(`#accessible button[aria-label="${name}"]`));
        const expected=rows.map(row=>[row.id,String(row.getAttribute('aria-expanded')==='false')]);
        const before=[2,3].map(field=>cuiGallery.exports.gallery_pointer_stats(field));
        for(const row of rows)row.click();
        return {expected,before};
    }''', names)
    page.wait_for_function('''expected=>expected.every(([id,value])=>
        document.getElementById(id)?.getAttribute('aria-expanded')===value)''', arg=current['expected'])
    assert page.evaluate('[2,3].map(f=>cuiGallery.exports.gallery_pointer_stats(f))') == current['before']
    verify_disclosure_focus_return(page, names[0])


def verify_disclosure_focus_return(page, name):
    mode = page.locator('#disclosure-mode')
    previous_mode = mode.input_value()
    mode.select_option('1')
    trigger = page.locator(f'#accessible button[aria-label="{name}"]')
    if trigger.get_attribute('aria-expanded') == 'false':
        trigger.evaluate('node=>node.click()')
    panel_id = page.wait_for_function('''name=>{
        const trigger=document.querySelector(`#accessible button[aria-label="${name}"]`);
        return trigger?.getAttribute('aria-expanded')==='true' &&
               trigger?.getAttribute('aria-controls');
    }''', arg=name).json_value()
    panel = page.locator(f'#{panel_id}')
    assert panel.get_attribute('role') == 'group'
    assert panel.get_attribute('aria-labelledby') == trigger.get_attribute('id')
    action = panel.get_by_role('button', name='Apply panel')
    action_id = action.get_attribute('id')
    has_focus = '''id=>{
        const e=cuiGallery.exports;
        for(let i=0;i<e.gallery_semantic_count();i++)
            if(`cui-semantic-${e.gallery_semantic_id(i)}`===id)
                return e.gallery_semantic(i,7)===1;
        return false;
    }'''
    action.focus()
    page.wait_for_function(has_focus, arg=action_id)
    trigger.evaluate('node=>node.click()')
    panel.wait_for(state='detached')
    page.wait_for_function(has_focus, arg=trigger.get_attribute('id'))
    assert trigger.get_attribute('aria-expanded') == 'false'
    assert trigger.get_attribute('aria-controls') is None
    mode.select_option(previous_mode)


def verify_tree_expansion(page):
    page.evaluate('location.hash="Tree"')
    page.wait_for_function('window.cuiGallery?.renderedComponent==="Tree"')
    source = page.locator('#accessible [role=treeitem][aria-label="src"]')
    leaf = page.locator('#accessible [role=treeitem][aria-label="core.c"]')
    docs = page.locator('#accessible [role=treeitem][aria-label="docs"]')
    assert source.get_attribute('aria-expanded') == 'true'
    assert source.get_attribute('aria-haspopup') is None
    assert leaf.get_attribute('aria-expanded') is None
    assert docs.get_attribute('aria-expanded') == 'false'
    for action, expanded in [('Collapse', 'false'), ('Expand', 'true')]:
        caret = source.locator(f'button[aria-label="{action}"]')
        caret.evaluate('button=>button.click()')
        page.wait_for_function('''value=>document.querySelector(
            '#accessible [role=treeitem][aria-label="src"]'
        )?.getAttribute('aria-expanded') === value''', arg=expanded)
        assert leaf.count() == (expanded == 'true')


def verify_joined_accordion(page):
    page.evaluate('location.hash="Accordion"')
    page.wait_for_function('window.cuiGallery?.renderedComponent==="Accordion"')
    page.locator('#disclosure-mode').select_option('0')
    page.locator('#disclosure-multiple').uncheck()
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    page.mouse.move(0, 0)
    snapshot = """() => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        const fields = (fn, i, a, b) => Array.from({length:b-a+1}, (_,k)=>fn(i,a+k));
        const semantic = (name, role) => {
            for (let i=0; i<e.gallery_semantic_count(); i++) {
                if (e.gallery_semantic(i,0)!==role) continue;
                const text = decode.decode(new Uint8Array(e.memory.buffer,
                    e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
                if (text===name) return fields(e.gallery_semantic,i,1,4);
            }
            return null;
        };
        const commands = Array.from({length:e.gallery_count()}, (_,i)=>
            fields(e.gallery_command,i,0,9));
        const first = semantic('Getting started',1), next = semantic('Configuration',1);
        if (!first || !next) return null;
        const sameBounds = (c,b) => b.every((v,j)=>Math.abs(c[j+1]-v)<.01);
        const divider = commands.some(c=>c[0]===0 &&
            sameBounds(c,[next[0],next[1]-1,next[2],1]));
        const outline = commands.find(c=>c[0]===1 && c[9]>0 &&
            c[1]<=first[0] && c[2]<=first[1] && c[3]>=first[2] &&
            c[2]+c[4]>=next[1]+next[3]);
        const fill = commands.find(c=>c[0]===0 && sameBounds(c,first))?.slice(5,9)??null;
        return {first,next,divider,outline,fill};
    }"""
    idle = page.wait_for_function(f'()=>{{const s=({snapshot})();'
                                  'return s?.outline && s.divider && !s.fill ? s : null}').json_value()
    x, y, width, height = idle['first']
    box = canvas.bounding_box()
    point = (box['x'] + x + width / 2, box['y'] + y + height / 2)
    page.mouse.move(*point)
    hovered = page.wait_for_function(f'()=>({snapshot})()?.fill').json_value()
    assert canvas.evaluate("(node)=>getComputedStyle(node).cursor") == 'pointer'
    page.mouse.down()
    page.wait_for_function(f'(color)=>{{const s=({snapshot})(); '
                           'return s?.fill && s.fill.join()!==color.join()}', arg=hovered)
    row = page.locator('#accessible button[aria-label="Getting started"]')
    expected = 'false' if row.get_attribute('aria-expanded') == 'true' else 'true'
    page.mouse.up()
    page.wait_for_function('value=>document.querySelector('
                           '`#accessible button[aria-label="Getting started"]`).'
                           'getAttribute("aria-expanded")===value', arg=expected)
    after = page.evaluate(snapshot)
    assert after['divider'] and after['outline']
    page.mouse.move(0, 0)
    page.locator('#disclosure-mode').select_option('4')
    page.wait_for_function(f'()=>{{const s=({snapshot})();return s?.divider&&!s.outline}}')
    assert '.joined = true' in page.locator('#snippet').text_content()



def verify_interactive_disclosure_headings(browser, url):
    sample = """({name, weight, italic}) => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (e.gallery_semantic(i,0) !== 1) continue;
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (label !== name) continue;
            const bounds = [1,2,3,4].map(f => e.gallery_semantic(i,f));
            const [,y,,height] = bounds;
            const titles = [];
            for (let j = 0; j < e.gallery_count(); j++) {
                const top = e.gallery_command(j,2);
                if (e.gallery_command(j,0) === 2 && top >= y && top < y+height)
                    titles.push([e.gallery_command(j,22), e.gallery_command(j,23)]);
            }
            return titles.length && titles.every(t => t[0] === weight && t[1] === italic)
                ? {bounds, lines: titles.length} : null;
        }
    }"""
    expanded = """({name, value}) => document.querySelector(
        `#accessible button[aria-label="${name}"]`)?.getAttribute('aria-expanded') === value"""
    for component, name in (('Accordion', 'Getting started with workspace access and sharing'),
                            ('Collapsible', 'Show details')):
        page = browser.new_page(viewport={'width': 390, 'height': 840}, has_touch=True)
        try:
            page.goto(f'{url}#{component}')
            page.wait_for_function('name => window.cuiGallery?.renderedComponent === name', arg=component)
            page.locator('#disclosure-mode').select_option('6')
            row = page.locator(f'#accessible button[aria-label="{name}"]')
            if row.get_attribute('aria-expanded') == 'true':
                row.evaluate('element => element.click()')
            page.wait_for_function(expanded, arg={'name': name, 'value': 'false'})

            def title(weight, italic=False):
                return page.wait_for_function(sample, arg={
                    'name': name, 'weight': weight, 'italic': int(italic)
                }).json_value()

            initial = title(1)
            if component == 'Accordion':
                assert initial['lines'] > 1
            canvas = page.locator('#preview')
            canvas.scroll_into_view_if_needed()
            canvas_rect = canvas.bounding_box()
            x, y, _, _ = initial['bounds']
            x += canvas_rect['x'] + 12
            y += canvas_rect['y'] + 8
            page.mouse.move(x, y)
            title(2)
            canvas.focus()
            page.keyboard.press('Tab')
            title(3)
            page.mouse.down()
            title(2, italic=True)
            page.mouse.up()
            page.wait_for_function(expanded, arg={'name': name, 'value': 'true'})
            page.mouse.move(0, 0)
            title(3)
            page.touchscreen.tap(x, y)
            page.wait_for_function(expanded, arg={'name': name, 'value': 'false'})
            title(1)
            page.locator('#disabled').check()
            page.mouse.move(x, y)
            title(1, italic=True)
            assert '_present_with_title_states(' in page.locator('#snippet').text_content()
        finally:
            page.close()


def verify_scoped_disclosure_headings(page):
    title_sample = """name => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        let height = 0;
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (e.gallery_semantic(i, 0) !== 1) continue;
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (label === name) height = e.gallery_semantic(i, 4);
        }
        if (!height) return null;
        for (let i = 0; i < e.gallery_count(); i++) {
            if (e.gallery_command(i, 0) !== 2) continue;
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_command_text(i), e.gallery_command_length(i)));
            if (label === name) return {family: e.gallery_command_family(i),
                weight: e.gallery_command(i, 22), size: e.gallery_command(i, 11), height};
        }
        return null;
    }"""
    for component, name in (('Accordion', 'Getting started'), ('Collapsible', 'Show details')):
        page.evaluate('component => location.hash = component', component)
        page.wait_for_function('component => cuiGallery.renderedComponent === component', arg=component)
        page.locator('#disabled').uncheck()
        page.locator('#design-size').select_option('3')
        row = page.locator(f'#accessible button[aria-label="{name}"]')
        row.wait_for(state='attached')
        before = page.wait_for_function(title_sample, arg=name).json_value()
        expanded = row.get_attribute('aria-expanded')
        page.locator('#disclosure-mode').select_option('7')
        styled = page.wait_for_function(
            f'name => {{const s=({title_sample})(name); return s?.family===2?s:null}}',
            arg=name).json_value()
        assert styled['weight'] == 2 and styled['size'] == before['size']
        assert styled['height'] > before['height']
        assert row.get_attribute('aria-expanded') == expanded
        assert 'cui_set_text_defaults_v2' in page.locator('#snippet').text_content()


def verify_disclosure_heading_appearance(page):
    name = 'Getting started with workspace access and sharing'
    page.evaluate('location.hash="Accordion"')
    page.wait_for_function('window.cuiGallery?.renderedComponent==="Accordion"')
    page.locator('#disabled').uncheck()
    page.locator('#density').select_option('0')
    page.locator('#disclosure-mode').select_option('5')
    sample = '''name => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        const semantic = term => {
            for (let i = 0; i < e.gallery_semantic_count(); i++) {
                const text = decode.decode(new Uint8Array(e.memory.buffer,
                    e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
                if (e.gallery_semantic(i,0) === 1 && text === term)
                    return [1,2,3,4].map(f => e.gallery_semantic(i,f));
            }
        };
        const row = semantic(name);
        if (!row) return null;
        const [x,y,w,h] = row;
        const next = semantic('Configuration');
        const commands = Array.from({length:e.gallery_count()},(_,i) =>
            [0,1,2,3,4,11,22,23].map(f => e.gallery_command(i,f)));
        const inside = c => c[2] >= y && c[2] < y+h;
        const titles = commands.filter(c => c[0] === 2 && inside(c));
        const icon = commands.find(c => c[0] === 5 && inside(c));
        const divided = next && commands.some(c => c[0] === 0 && c[1] > x &&
            c[1]+c[3] < x+w && c[4] === 2 && Math.abs(c[2]+2-next[1]) < .02);
        const last = semantic('More details');
        const textBottom = Math.max(0, ...commands.filter(c => c[0] === 2).map(c => c[2]+c[4]));
        return {row, titles, icon, divided, last, textBottom};
    }'''
    initial_viewport = page.viewport_size
    page.set_viewport_size({'width': 1280, 'height': 900})
    row = page.locator(f'#accessible button[aria-label="{name}"]')
    activate = '''name => document.querySelector(`#accessible button[aria-label="${name}"]`).click()'''
    if row.get_attribute('aria-expanded') == 'true':
        page.evaluate(activate, name)
        row.wait_for(state='attached')
        page.wait_for_function('name => document.querySelector('
                               '`#accessible button[aria-label="${name}"]`).'
                               'getAttribute("aria-expanded") === "false"', arg=name)
    desktop = page.wait_for_function(f'name=>{{const s=({sample})(name);'
                                     'return s?.divided&&s?.titles.length===1?s:null}', arg=name).json_value()
    assert desktop['titles'][0][6] == 1  # Medium
    page.set_viewport_size({'width': 390, 'height': 840})
    mobile = page.wait_for_function(f'name=>{{const s=({sample})(name);'
                                    'return s?.divided&&s?.titles.length>1?s:null}', arg=name).json_value()
    assert mobile['row'][3] > desktop['row'][3]
    assert abs(mobile['icon'][2] + mobile['icon'][4] / 2 -
               mobile['row'][1] - mobile['row'][3] / 2) < .65
    page.evaluate(activate, name)
    page.wait_for_function(f'name=>{{const s=({sample})(name);'
                           'return s?.divided&&s?.titles.length&&s.titles.every(t=>t[6]===3)}', arg=name)
    page.locator('#disabled').check()
    page.wait_for_function(f'name=>{{const s=({sample})(name);'
                           'return s?.titles.length&&s.titles.every(t=>t[7]===1&&t[6]===1)}', arg=name)
    snippet = page.locator('#snippet').text_content()
    assert 'cui_disclosure_appearance appearance' in snippet and '.separator = &divider' in snippet
    page.locator('#disabled').uncheck()
    page.locator('#design-size').select_option('14')
    fits_preview = f'''name => {{
        const s = ({sample})(name);
        const canvas = document.querySelector('#preview'), wrap = canvas.parentElement;
        return s?.last && s.row[3] > 264 &&
            Math.max(s.last[1]+s.last[3], s.textBottom) <= canvas.clientHeight &&
            wrap.scrollWidth > wrap.clientWidth && canvas.style.touchAction === 'pan-x';
    }}'''
    page.wait_for_function(fits_preview, arg=name)
    page.locator('#disclosure-multiple').check()
    for title in (name, 'Configuration', 'More details'):
        trigger = page.locator(f'#accessible button[aria-label="{title}"]')
        if trigger.get_attribute('aria-expanded') == 'false':
            page.evaluate(activate, title)
            page.wait_for_function('title => document.querySelector('
                                   '`#accessible button[aria-label="${title}"]`).'
                                   'getAttribute("aria-expanded") === "true"', arg=title)
    page.wait_for_function(fits_preview, arg=name)
    page.locator('#design-size').select_option('3')
    page.set_viewport_size(initial_viewport)

    page.evaluate('location.hash="Collapsible"')
    page.wait_for_function('window.cuiGallery?.renderedComponent==="Collapsible"')
    page.locator('#disclosure-mode').select_option('5')
    name = 'Show details'
    row = page.locator(f'#accessible button[aria-label="{name}"]')
    expected_weight = 1 if row.get_attribute('aria-expanded') == 'true' else 3
    page.evaluate(activate, name)
    page.wait_for_function(f'([name,weight])=>{{const s=({sample})(name);'
                           'return s?.titles.length&&s.titles.every(t=>t[6]===weight)}',
                           arg=[name, expected_weight])
    assert '.appearance = &appearance' in page.locator('#snippet').text_content()


def verify_pagination_tooltips(page):
    """Real mouse movement and Escape exercise the C tooltip in WASM."""
    semantic_bounds = """({name, role}) => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (e.gallery_semantic(i, 0) !== role) continue;
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (label === name) return [1,2,3,4].map(f => e.gallery_semantic(i, f));
        }
        return null;
    }"""
    page.evaluate('location.hash = "Pagination"')
    page.wait_for_function('cuiGallery.renderedComponent === "Pagination"')
    page.locator('#pagination-mode').select_option('2')
    page.locator('#pagination-language').select_option('fr')
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    arrow = {'name': 'Suivante', 'role': 1}
    hint = {'name': 'Suivante', 'role': 7}
    x, y, width, height = page.wait_for_function(semantic_bounds, arg=arrow).json_value()
    assert not page.evaluate(semantic_bounds, hint)
    box = canvas.bounding_box()
    page.mouse.move(box['x'] + x + width / 2, box['y'] + y + height / 2)
    tooltip = page.wait_for_function(semantic_bounds, arg=hint).json_value()
    assert tooltip[2] > width and sum(tooltip[::2]) <= box['width']
    assert sum(tooltip[1::2]) <= box['height']
    assert page.evaluate(semantic_bounds, arrow) == [x, y, width, height]
    assert '.tooltip_viewport = viewport' in page.locator('#snippet').text_content()
    canvas.focus()
    page.keyboard.press('Escape')
    page.wait_for_function(f'(hint) => !({semantic_bounds})(hint)', arg=hint)


def verify_pagination_custom_size(browser, url):
    """Custom height survives modes, narrow scrolling and real touch activation."""
    context = browser.new_context(has_touch=True, viewport={'width':390,'height':844})
    page = context.new_page()
    page.goto(url + '#Pagination')
    page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent === "Pagination"')
    metric = """(name) => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (label === name)
                return [1,2,3,4,5,8].map(f => e.gallery_semantic(i, f));
        }
        return null;
    }"""
    page.locator('#design-size').select_option('5')
    page.locator('#pagination-mode').select_option('2')
    page.wait_for_function(f'(name) => (b => b && b[3] === 40)(({metric})(name))', arg='Next')
    page.locator('#pagination-custom').check()
    page.wait_for_function(f'(name) => (b => b && b[2] === 52 && b[3] === 52)(({metric})(name))', arg='Next')
    assert '.custom_size = 52.0f' in page.locator('#snippet').text_content()
    assert page.locator('#design-size').input_value() == '5'
    assert page.locator('#design-size').is_disabled()
    canvas = page.locator('canvas')
    canvas.scroll_into_view_if_needed()
    # Use the actual C group value to check each tap commits exactly one page.
    for name, expected_page in [('Previous', 2), ('Previous', 1), ('Next', 2)]:
        x, y, width, height, _, _ = page.evaluate(metric, name)
        canvas.tap(position={'x':x + width / 2,'y':y + height / 2})
        page.wait_for_function(f'value => (b => b && b[5] === value)(({metric})("Pagination"))',
                               arg=expected_page)
    for mode in ('0', '1', '3', '2'):
        page.locator('#pagination-mode').select_option(mode)
        page.wait_for_function(f'(name) => (b => b && b[3] === 52)(({metric})(name))', arg='Next')
    page.locator('#pagination-height').fill('159.5')
    page.wait_for_function(f'(name) => (b => b && b[2] === 159.5 && b[3] === 159.5)(({metric})(name))',
                           arg='Next')
    assert '.custom_size = 159.5f' in page.locator('#snippet').text_content()
    previous = page.evaluate(metric, 'Previous')
    next_arrow = page.evaluate(metric, 'Next')
    assert next_arrow[1] >= previous[1] + previous[3]
    page.locator('#pagination-mode').select_option('3')
    page.locator('#pagination-language').select_option('fr')
    page.wait_for_function(f'(name) => (b => b && b[3] === 159.5)(({metric})(name))', arg='Suivante')
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    assert page.evaluate("document.querySelector('.canvas-wrap').scrollWidth > document.querySelector('.canvas-wrap').clientWidth")
    assert page.evaluate("getComputedStyle(document.querySelector('canvas')).touchAction") == 'pan-x'
    for name in ('Précédente', 'Suivante'):
        x, y, width, height, _, _ = page.evaluate(metric, name)
        assert x >= 0 and y >= 0
        assert x + width <= canvas.evaluate('(c) => c.clientWidth')
        assert y + height <= canvas.evaluate('(c) => c.clientHeight')
    page.locator('#pagination-mode').select_option('2')
    page.locator('#pagination-language').select_option('en')
    page.locator('#pagination-custom').uncheck()
    page.wait_for_function(f'(name) => (b => b && b[2] === 40 && b[3] === 40)(({metric})(name))', arg='Next')
    assert '.custom_size' not in page.locator('#snippet').text_content()
    assert page.locator('#design-size').is_enabled()
    assert page.locator('#pagination-height-control').is_hidden()
    page.evaluate('location.hash = "Button"')
    page.wait_for_function('cuiGallery.renderedComponent === "Button"')
    assert page.locator('#pagination-custom-control').is_hidden()
    assert page.locator('#pagination-height-control').is_hidden()
    context.close()


def verify_pagination_paint(browser, url):
    """Inspect actual canvas pixels and the host cursor in both system themes."""
    state = """({name, role}) => {
        const e = cuiGallery.exports, decode = new TextDecoder();
        const canvas = document.querySelector('canvas');
        const ctx = canvas.getContext('2d');
        const sample = (x, y) => Array.from(ctx.getImageData(
            Math.floor(x * canvas.width / canvas.clientWidth),
            Math.floor(y * canvas.height / canvas.clientHeight), 1, 1).data);
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (e.gallery_semantic(i, 0) !== role) continue;
            const label = decode.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (label !== name) continue;
            const f = field => e.gallery_semantic(i, field);
            const [x, y, w, h] = [1, 2, 3, 4].map(f);
            return {bounds: [x, y, w, h], fill: sample(x + 4, y + 6),
                edge: sample(x + w / 2, y + .5), background: sample(4, 4), disabled: !!f(5),
                selected: !!f(11), cursor: canvas.style.cursor};
        }
        return null;
    }"""
    button = {'name': 'Next', 'role': 1}
    current = {'name': '3', 'role': 1}
    for scheme in ('light', 'dark'):
        page = browser.new_page(viewport={'width': 1280, 'height': 900},
                                device_scale_factor=2, color_scheme=scheme)
        try:
            page.goto(url + '#Pagination')
            page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent === "Pagination"')
            page.locator('#pagination-mode').select_option('1')
            canvas = page.locator('canvas')
            canvas.scroll_into_view_if_needed()
            selected = page.wait_for_function(state, arg=current).json_value()
            assert selected['selected'] and selected['disabled']
            assert selected['edge'] != selected['background'], selected
            normal = page.evaluate(state, button)
            assert normal['fill'] == normal['edge'] == normal['background'], normal
            x, y, width, height = normal['bounds']
            box = canvas.bounding_box()
            page.mouse.move(box['x'] + x + width / 2, box['y'] + y + height / 2)
            hovered = page.wait_for_function(
                f'button => (s => s && s.fill.some((v, i) => v !== s.background[i]) && s.cursor === "pointer" && s)(({state})(button))',
                arg=button).json_value()
            assert hovered['bounds'] == normal['bounds']
            page.mouse.down()
            pressed = page.wait_for_function(
                f'args => (s => s && s.fill.some((v, i) => v !== args.fill[i]) && s)(({state})(args.button))',
                arg={'fill': hovered['fill'], 'button': button}).json_value()
            assert pressed['fill'] != normal['fill'] and pressed['bounds'] == normal['bounds']
            assert page.evaluate(state, current)['selected']
            page.mouse.up()
            page.wait_for_function(f'button => (s => s && s.selected)(({state})(button))',
                                   arg={'name': '4', 'role': 1})
            assert not page.evaluate(state, current)['selected']
            page.locator('#disabled').check()
            box = canvas.bounding_box()
            page.mouse.move(box['x'] + x + width / 2, box['y'] + y + height / 2)
            disabled = page.wait_for_function(
                f'button => (s => s && s.disabled && s.cursor === "default" && s)(({state})(button))',
                arg=button).json_value()
            assert disabled['fill'] == normal['fill']
        finally:
            page.close()


def verify_notification_close(browser, url):
    """Exercise actual WASM focus and touch; Close must exist without hover."""
    context = browser.new_context(has_touch=True, viewport={'width':390,'height':844})
    page = context.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.goto(url + '#Notification')
        page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent === "Notification"')
        notification_url = page.url
        completion = page.locator('#accessible [role="status"][aria-label="Last notification dismissed"]')
        assert completion.count() == 0
        assert 'cui_notifications_with_events' in page.locator('#snippet').inner_text()
        canvas = page.locator('canvas')
        canvas.scroll_into_view_if_needed()
        metric = """name => {
            const e = cuiGallery.exports, d = new TextDecoder();
            for (let i = 0; i < e.gallery_semantic_count(); i++) {
                if (e.gallery_semantic(i, 0) !== 1) continue;
                if (d.decode(new Uint8Array(e.memory.buffer, e.gallery_semantic_name(i),
                    e.gallery_semantic_length(i))) === name)
                    return {index:i, bounds:[1,2,3,4].map(f=>e.gallery_semantic(i,f)),
                            focused:e.gallery_semantic(i,7)};
            }
            return null;
        }"""
        def tap(name):
            value = page.wait_for_function(metric, arg=name).json_value()
            x, y, w, h = value['bounds']
            canvas.tap(position={'x':x+w/2,'y':y+h/2})
        focused = """() => {
            const e = window.cuiGallery?.exports;
            if (!e) return null;
            for (let i = 0; i < e.gallery_semantic_count(); i++) {
                if (e.gallery_semantic(i, 7)) return String(e.gallery_semantic_id(i));
            }
            return null;
        }"""
        tap('Add persistent notice')
        page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===1 && cuiGallery.exports.gallery_notification_entry(0,0)===1')
        page.wait_for_function(metric, arg='Close')
        assert page.evaluate(metric, 'Review') is None
        assert page.locator('#accessible [aria-label="Pin alert"]').count() == 0
        assert page.evaluate("""() => {
            const e = cuiGallery.exports, y = e.gallery_notification_entry(0, 3);
            const lines = Array.from({length:e.gallery_count()}, (_, i) => i).filter(i =>
                e.gallery_command(i, 0) === 2 && e.gallery_command(i, 2) >= y &&
                e.gallery_command(i, 22) === 2);
            return lines.length >= 2;
        }""")
        canvas.focus()
        # Only real Tab events choose Close; do not set C focus or hover the toast.
        for _ in range(12):
            previous = page.evaluate(focused)
            page.keyboard.press('Tab')
            page.wait_for_function(f'''before => {{
                const current = ({focused})();
                return document.activeElement.id === "preview" && current !== null && current !== before;
            }}''', arg=previous)
            if page.evaluate(metric, 'Close')['focused']:
                break
        else:
            raise AssertionError('Actionless persistent notice Close is not keyboard reachable')
        page.keyboard.press('Enter')
        page.wait_for_function('''() => {
            const gallery = window.cuiGallery;
            if (gallery?.renderedComponent !== "Notification") return false;
            const stats = gallery.exports.gallery_notification_stats;
            return stats(0) === 0 && stats(3) === 1;
        }''')
        completion.wait_for(state='attached')
        assert page.url == notification_url
        assert page.evaluate('cuiGallery.exports.gallery_notification_stats(1)') == 0
        page.set_viewport_size({'width': 274, 'height': 844})
        page.wait_for_function("document.querySelector('canvas').clientWidth < 274")
        page.locator('#notification-autohide').uncheck()
        canvas.scroll_into_view_if_needed()
        tap('Add notification')
        page.wait_for_function('cuiGallery.exports.gallery_notification_entry(0,0)===1')
        action = page.wait_for_function(metric, arg='Review').json_value()['bounds']
        close = page.wait_for_function(metric, arg='Close').json_value()['bounds']
        ax, ay, aw, ah = action
        cx, cy, cw, ch = close
        assert cy+ch < ay, (action, close)
        assert 0 < ax < ax + aw < canvas.evaluate('(c) => c.clientWidth')
        assert 0 < cx < cx + cw < canvas.evaluate('(c) => c.clientWidth')
        tap('Review')
        page.wait_for_function('cuiGallery.exports.gallery_notification_stats(2)===1')
        page.locator('#accessible [role="status"][aria-label="Notification action activated"]').wait_for(
            state='attached')
        assert page.evaluate('cuiGallery.exports.gallery_notification_stats(0)') == 1
        assert page.evaluate('cuiGallery.exports.gallery_notification_stats(3)') == 1
        tap('Close')
        page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===0 && cuiGallery.exports.gallery_notification_stats(3)===2')
        completion.wait_for(state='attached')
        assert page.evaluate('cuiGallery.exports.gallery_notification_stats(2)') == 1
        assert page.evaluate('cuiGallery.exports.gallery_notification_stats(1)') == 0
        assert not errors, errors
    finally:
        context.close()


def verify_attachment_metadata(browser, url):
    """Mobile WASM paint retains full labels and renders custom child slots."""
    context = browser.new_context(viewport={'width':390, 'height':844}, has_touch=True,
                                  permissions=['clipboard-read', 'clipboard-write'])
    page = context.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    title = 'Workspace planning and quarterly delivery review — November 2026.pdf'
    description = 'PDF document · 12.8 MB · Updated today by the workspace planning team'
    metric = """name => {
        const e = cuiGallery.exports, d = new TextDecoder();
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            if (d.decode(new Uint8Array(e.memory.buffer, e.gallery_semantic_name(i),
                e.gallery_semantic_length(i))) === name)
                return [1,2,3,4].map(f => e.gallery_semantic(i,f));
        }
        return null;
    }"""
    try:
        page.goto(url + '#Attachment')
        page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent === "Attachment" && cuiGallery.exports.gallery_attachment_stats(5)>0')
        canvas = page.locator('canvas')
        canvas.scroll_into_view_if_needed()
        page.wait_for_function(metric, arg=title)
        page.wait_for_function(metric, arg=description)
        for label in (title, description):
            assert page.locator('#accessible').get_by_text(label, exact=True).count() == 1
        assert page.locator('#accessible [role=group]').evaluate_all('(nodes)=>nodes.filter(n=>/^Attachment [1-6]$/.test(n.getAttribute("aria-label"))).length') == 6
        def configure(vertical, size):
            # Update both host controls in the same task, then wait for WASM geometry.
            frame = page.evaluate('''([vertical, size]) => {
                const frame = cuiGallery.frame;
                const orientation = document.querySelector('#attachment-vertical');
                const design = document.querySelector('#design-size');
                orientation.checked = vertical;
                design.value = size;
                for (const control of [orientation, design])
                    control.dispatchEvent(new Event('change', {bubbles: true}));
                return frame;
            }''', [vertical, size])
            page.wait_for_function('frame=>cuiGallery.frame>frame', arg=frame)

        def geometry():
            return [page.evaluate(metric, name) for name in ('Attachment 1', title, 'Open')]

        base_geometry = None
        for vertical, size in ((False, '3'), (False, '1'), (True, '1'), (True, '3')):
            configure(vertical, size)
            page.wait_for_function('cuiGallery.exports.gallery_error()===0')
            # Metadata semantics keep the original string while paint has a single ellipsized line.
            for text, weight in ((title, 1), (description, 0)):
                page.wait_for_function(metric, arg=text)
                painted = page.evaluate("""text => {
                    const e=cuiGallery.exports,d=new TextDecoder();
                    const commands = Array.from({length:e.gallery_count()},(_,i)=>i)
                        .filter(i=>e.gallery_command(i,0)===2)
                        .map(i=>({text:d.decode(new Uint8Array(e.memory.buffer,
                            e.gallery_command_text(i),e.gallery_command_length(i))),
                            bounds:[1,2,3,4].map(f=>e.gallery_command(i,f)),
                            weight:e.gallery_command(i,22)}))
                    return commands.filter(c=>c.text.startsWith(text.slice(0,8))).map(prefix=>{
                        if (prefix.text.endsWith('…'))
                            return prefix;
                        const [x,y,w] = prefix.bounds;
                        const tail = commands.find(c=>c.text==='…'&&c.weight===prefix.weight&&
                            Math.abs(c.bounds[0]-x-w)<.5&&Math.abs(c.bounds[1]-y)<.5);
                        if (!tail) return prefix;
                        return {...prefix,text:prefix.text+tail.text,
                            bounds:[x,y,w+tail.bounds[2],prefix.bounds[3]]};
                    });
                }""", text)
                assert len(painted) == 1, painted
                command = painted[0]
                assert command['text'] != text and command['text'].endswith('…'), command
                assert command['weight'] == weight, command
                x,y,w,h = command['bounds']
                cx,cy,cw,ch = page.evaluate(metric, 'Attachment 1')
                assert cx <= x < x+w <= cx+cw+.5 and cy <= y < y+h <= cy+ch+.5, (command, [cx,cy,cw,ch])
                assert '\n' not in command['text'] and '\ufffd' not in command['text']
            page.wait_for_function('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap(i,0)===256&&e.gallery_bitmap(i,1)===144&&e.gallery_bitmap_revision(i,0)===1);}')
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
            if not vertical and size == '3':
                base_geometry = geometry()
        configure(False, '3')
        restored = geometry()
        assert all(base_geometry) and all(restored)
        assert all(abs(a-b)<.5 for before, after in zip(base_geometry, restored)
                   for a, b in zip(before, after)), (base_geometry, restored)

        def click(name, *, touch=False):
            x,y,w,h = page.wait_for_function(metric, arg=name).json_value()
            position = {'x':x+w/2, 'y':y+h/2}
            if touch:
                canvas.tap(position=position)
            else:
                canvas.click(position=position)
        clicks = page.evaluate('cuiGallery.exports.gallery_attachment_stats(0)')
        click(title)
        page.wait_for_function('n=>cuiGallery.exports.gallery_attachment_stats(0)===n+1',
                               arg=clicks)
        actions = page.evaluate('cuiGallery.exports.gallery_attachment_stats(3)')
        click('Open', touch=True)
        page.wait_for_function('n=>cuiGallery.exports.gallery_attachment_stats(3)===n+1', arg=actions)
        assert page.evaluate('cuiGallery.exports.gallery_attachment_stats(0)') == clicks+1
        page.locator('#attachment-status').select_option('3')
        retries = page.evaluate('cuiGallery.exports.gallery_attachment_stats(2)')
        click('Retry attachment')
        page.wait_for_function('n=>cuiGallery.exports.gallery_attachment_stats(2)===n+1&&cuiGallery.exports.gallery_attachment_stats(9)===1', arg=retries)

        def image_bounds():
            return page.evaluate("""() => {
                const e = cuiGallery.exports;
                return Array.from({length: e.gallery_count()}, (_, i) => i)
                    .filter(i => e.gallery_command(i, 0) === 5)
                    .map(i => [1, 2, 3, 4].map(f => e.gallery_command(i, f)));
            }""")

        composed = page.locator('#attachment-composed')
        composed.check()
        page.wait_for_function(metric, arg='Shared')
        assert page.locator('#attachment-status').is_hidden()
        assert page.locator('#scrollbar-policy').is_hidden()
        assert page.locator('#accessible').get_by_text('Release notes.pdf', exact=True).count() == 1
        fallback, = image_bounds()
        assert all(size > 0 for size in fallback[2:]), fallback
        click('Inspect', touch=True)
        page.wait_for_function(metric, arg='Inspected')
        painted = image_bounds()
        assert len(painted) == 2 and fallback in painted, painted
        check, = [image for image in painted if image != fallback]
        assert check[0] > fallback[0] and check[1] > fallback[1], painted
        assert page.evaluate('cuiGallery.exports.gallery_attachment_stats(0)') == clicks+1

        inspect = page.locator('#accessible [aria-label="Inspect"]')
        inspect.focus()
        page.keyboard.press('Enter')
        page.wait_for_function(metric, arg='Shared')
        assert image_bounds() == [fallback]
        configure(True, '3')
        card = page.wait_for_function(metric, arg='Release notes attachment').json_value()
        button = page.evaluate(metric, 'Inspect')
        assert all(card[i] <= button[i] and button[i] + button[i+2] <= card[i] + card[i+2]
                   for i in range(2)), (card, button)
        page.locator('#disabled').check()
        click('Inspect')
        assert page.evaluate(metric, 'Inspected') is None
        page.locator('#disabled').uncheck()
        click('Inspect')
        page.wait_for_function(metric, arg='Inspected')
        assert len(image_bounds()) == 2
        configure(False, '3')
        # The overlay uses the last completed media bounds. An orientation
        # change can request another paint once the new bounds are available.
        page.wait_for_function('!cuiGallery.exports.gallery_redraw()')
        restored = image_bounds()
        assert len(restored) == len(painted), (restored, painted)
        assert all(abs(actual-expected)<.5
                   for a, b in zip(restored, painted)
                   for actual, expected in zip(a, b)), (restored, painted)

        configure(False, '7')
        card = page.evaluate(metric, 'Release notes attachment')
        button = page.evaluate(metric, 'Inspect')
        assert card[3] > card[2] *.8, card  # A large size stacks at mobile width.
        assert all(card[i] <= button[i] and button[i] + button[i+2] <= card[i] + card[i+2]
                   for i in range(2)), (card, button)
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')

        source = Path(__file__).resolve().parents[2] / 'web/attachment_slots_example.h'
        page.locator('#copy-snippet').click()
        page.wait_for_function("document.querySelector('#copy-snippet').textContent==='Copied'")
        assert page.evaluate('navigator.clipboard.readText()') == source.read_text()
        composed.uncheck()
        page.wait_for_function(metric, arg=title)
        assert page.locator('#attachment-status').is_visible()
        assert not page.evaluate('cuiGallery.exports.gallery_error()')
        assert not errors, errors
    finally:
        context.close()


def verify_sidebar_scrolling(browser, url):
    snapshot = """() => {
        const e = cuiGallery.exports, decoder = new TextDecoder(), rows = {};
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            const field = n => e.gallery_semantic(i, n);
            const name = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            if (field(0) === 23 || ['Workspace sidebar', 'Scrollable content',
                'Vertical scroll', 'Toggle sidebar'].includes(name))
                rows[name] = {bounds:[1,2,3,4].map(field), focused:!!field(7),
                    value:field(8), max:field(0)===32?field(13):field(21)};
        }
        return {rows, scroll:e.gallery_sidebar_stats(2)};
    }"""
    pinned_pixels = """([sidebar, body, compare]) => {
        const canvas = document.querySelector('canvas'), scale = canvas.width/canvas.clientWidth;
        const x0 = Math.ceil(sidebar[0]*scale), x1 = Math.floor((sidebar[0]+sidebar[2])*scale);
        const y0 = Math.floor(body[1]*scale), y1 = Math.ceil((body[1]+body[3])*scale);
        const image = canvas.getContext('2d');
        const parts = [image.getImageData(x0,0,x1-x0,y0).data,
            image.getImageData(x0,y1,x1-x0,canvas.height-y1).data];
        if (!compare) {
            window.sidebarPinnedPixels = parts;
            return true;
        }
        return parts.every((part,i)=>part.length===sidebarPinnedPixels[i].length &&
            part.every((value,index)=>value===sidebarPinnedPixels[i][index]));
    }"""
    for width, scale, side in ((1080, 1, '1'), (390, 2, '0')):
        context = browser.new_context(viewport={'width':width, 'height':950},
                                      device_scale_factor=scale, reduced_motion='reduce',
                                      color_scheme='light' if scale == 1 else 'dark')
        page = context.new_page()
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        try:
            page.goto(url + '#Sidebar')
            page.wait_for_function('window.cuiGallery && cuiGallery.renderedComponent==="Sidebar"')
            page.locator('#sidebar-side').select_option(side)
            page.locator('#scrollbar-policy').select_option('1')
            page.locator('#scrollbar-width').select_option('16')
            page.wait_for_function(f'() => ({snapshot})().rows["Vertical scroll"]?.bounds[2]===16')
            canvas = page.locator('canvas')
            canvas.scroll_into_view_if_needed()
            page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
            start = page.evaluate(snapshot)
            sidebar = start['rows']['Workspace sidebar']['bounds']
            body = start['rows']['Scrollable content']['bounds']
            track = start['rows']['Vertical scroll']['bounds']
            first = start['rows']['Overview']['bounds']
            assert first[0]+first[2]+12 == track[0], (first, track)
            assert page.evaluate(pinned_pixels, [sidebar, body, False])
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+body[0]+40, rect['y']+body[1]+75)
            canvas.evaluate('canvas=>canvas.addEventListener("wheel",e=>window.sidebarWheel=e.deltaY,{once:true})')
            page.mouse.wheel(0, 37)
            page.wait_for_function('window.sidebarWheel>0&&Math.abs(cuiGallery.exports.gallery_sidebar_stats(2)-sidebarWheel)<.1')
            wheel = page.evaluate(snapshot)
            assert abs(wheel['rows']['Overview']['bounds'][1]-first[1]+wheel['scroll']) < .1
            assert page.evaluate(pinned_pixels, [sidebar, body, True])
            maximum = wheel['rows']['Vertical scroll']['max']
            thumb = max(12, track[3]**2 / (track[3]+maximum))
            drag_y = track[1]+thumb/2+(track[3]-thumb)*wheel['scroll']/maximum
            page.mouse.move(rect['x']+track[0]+track[2]/2, rect['y']+drag_y)
            page.mouse.down()
            page.mouse.move(rect['x']+track[0]+track[2]/2, rect['y']+drag_y+track[3]-thumb, steps=4)
            page.mouse.up()
            page.wait_for_function('n=>cuiGallery.exports.gallery_sidebar_stats(2)>=n-.1', arg=maximum)
            end = page.evaluate(snapshot)
            assert end['rows']['Vertical scroll']['bounds'] == track
            assert end['rows']['Help']['bounds'][1]+end['rows']['Help']['bounds'][3] <= body[1]+body[3]
            assert page.evaluate(pinned_pixels, [sidebar, body, True])
            page.locator('#scrollbar-policy').select_option('2')
            page.wait_for_function(f'() => !({snapshot})().rows["Vertical scroll"]')
            hidden = page.evaluate(snapshot)['rows']['Help']['bounds']
            assert hidden[0]+hidden[2]+12 == body[0]+body[2], (hidden, body)
            canvas.focus()
            for name in ('Toggle sidebar', 'Overview', 'Files', 'Activity', 'Reviews',
                         'Alerts', 'Search', 'Projects', 'Deployments', 'Usage',
                         'Billing', 'Team', 'Help'):
                page.keyboard.press('Tab')
                page.wait_for_function(f'name => ({snapshot})().rows[name]?.focused', arg=name)
                if name != 'Toggle sidebar':
                    row = page.evaluate(snapshot)['rows'][name]['bounds']
                    assert row[1] >= body[1]-.1 and row[1]+row[3] <= body[1]+body[3]+.1, (name, row, body)
            # The semantic row click targets its identity. Focus still belongs
            # to Help, and a separate semantic focus can reveal another row.
            files = page.locator('#accessible').get_by_role('treeitem', name='Files', exact=True)
            files.evaluate('element => element.click()')
            page.wait_for_function("""() => {
                const e = cuiGallery.exports;
                return e.gallery_sidebar_stats(3) === 1 && e.gallery_sidebar_stats(4) === 1;
            }""")
            assert page.evaluate(snapshot)['rows']['Help']['focused']
            page.locator('#accessible [aria-label="Files"][aria-selected="true"]').wait_for(state='attached')
            overview = page.locator('#accessible').get_by_role('treeitem', name='Overview', exact=True)
            overview.evaluate('element => element.focus()')
            page.wait_for_function(f'() => ({snapshot})().rows["Overview"]?.focused')
            assert files.get_attribute('aria-selected') == 'true'
            assert page.evaluate('cuiGallery.exports.gallery_sidebar_stats(3)') == 1
            assert not errors, errors
        finally:
            context.close()


def verify_sheet_numeric_resize(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, reduced_motion='reduce')
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.goto(url + '#Sheet')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Sheet"')
        canvas = page.locator('#preview')
        canvas.scroll_into_view_if_needed()
        page.locator('#accessible').get_by_role('button', name='Open settings sheet').evaluate(
            'element=>element.click()')
        range_selector = '#accessible input[type=range]'
        control = page.locator(range_selector)
        control.wait_for(state='attached')
        info = control.evaluate("e=>({id:e.id,min:Number(e.min),max:Number(e.max),value:e.valueAsNumber})")
        assert info['min'] < 280.5 < info['max'] and info['value'] != 280.5

        client = page.context.new_cdp_session(page)
        root = client.send('DOM.getDocument')['root']['nodeId']

        def accessible_range(name, orientation, value):
            node = client.send('DOM.querySelector', {'nodeId': root, 'selector': range_selector})['nodeId']
            tree = client.send('Accessibility.getPartialAXTree', {'nodeId': node, 'fetchRelatives': False})
            entry = tree['nodes'][0]
            props = {item['name']: item['value']['value'] for item in entry['properties']}
            assert not entry['ignored'] and entry['role']['value'] == 'slider'
            assert entry['name']['value'] == name and entry['value']['value'] == value
            assert props['orientation'] == orientation
            assert [props['valuemin'], props['valuemax']] == control.evaluate('e=>[+e.min,+e.max]')

        focused_handle = '''(id) => {
            const e=cuiGallery.exports;
            const index=Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                .find(i=>`cui-semantic-${e.gallery_semantic_id(i)}`===id);
            return index!==undefined&&e.gallery_semantic(index,7)&&document.activeElement.id==='preview';
        }'''
        control.evaluate('e=>e.focus({preventScroll:true})')
        page.wait_for_function(focused_handle, arg=info['id'])

        # Exercise the input event boundary used by the native DOM range. The
        # Chrome accessibility snapshot independently verifies its exposed role.
        edit = "(e,value)=>{e.value=String(value);e.dispatchEvent(new Event('input',{bubbles:true}));}"
        width_in_cui = '''(value) => {
            const e=cuiGallery.exports;
            const i=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,44)===2);
            return i!==undefined&&e.gallery_semantic(i,8)===value;
        }'''
        pointer_counts = '[2,3].map(f=>cuiGallery.exports.gallery_pointer_stats(f))'
        pointer_before = page.evaluate(pointer_counts)
        control.evaluate(edit, 280.5)
        page.wait_for_function(width_in_cui, arg=280.5)
        accessible_range('Sheet width', 'horizontal', 280.5)
        assert page.evaluate(focused_handle, info['id'])
        assert page.evaluate(pointer_counts) == pointer_before

        page.keyboard.press('ArrowRight')
        page.wait_for_function(width_in_cui, arg=290.5)
        box = canvas.bounding_box()
        page.mouse.move(box['x'] + 287, box['y'] + box['height'] / 2)
        page.mouse.down()
        page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
        control.evaluate(edit, 220.5)
        page.wait_for_function(f'document.querySelector({range_selector!r}).valueAsNumber===290.5')
        assert page.evaluate(width_in_cui, 290.5)
        page.mouse.up()

        prior = control.element_handle()
        page.locator('#surface-variant').select_option('2')
        page.wait_for_function(f'document.querySelector({range_selector!r})?.getAttribute("aria-label")==="Sheet height"')
        assert prior.evaluate('e=>!e.isConnected')
        # Old browser node identities must not target the new axis.
        axis_value = control.evaluate('e=>Math.fround(e.valueAsNumber)')
        prior.evaluate(edit, 140.5)
        page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
        assert page.evaluate(width_in_cui, axis_value)
        control.evaluate(edit, 145.5)
        page.wait_for_function(width_in_cui, arg=145.5)
        accessible_range('Sheet height', 'vertical', 145.5)

        page.locator('#surface-variant').select_option('0')
        page.wait_for_function(f'document.querySelector({range_selector!r})?.getAttribute("aria-label")==="Sheet width"')
        control.evaluate(edit, 245.5)
        page.wait_for_function(width_in_cui, arg=245.5)
        canvas.evaluate("e=>e.style.width='120px'")
        page.wait_for_function(f'document.querySelector({range_selector!r})?.disabled')
        assert control.evaluate('e=>e.valueAsNumber===+e.min && +e.min===+e.max')
        canvas.evaluate("e=>e.style.removeProperty('width')")
        page.wait_for_function(width_in_cui, arg=245.5)
        control.evaluate('e=>e.focus({preventScroll:true})')
        page.wait_for_function(focused_handle, arg=info['id'])
        page.keyboard.press('Escape')
        control.wait_for(state='detached')
        assert not errors, errors
    finally:
        page.close()


def verify_sheet_appearance(browser, url):
    page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2,
                            reduced_motion='reduce', has_touch=True)
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.goto(url + '#Sheet')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Sheet"')
        canvas = page.locator('#preview')
        canvas.scroll_into_view_if_needed()
        page.locator('#surface-variant').select_option('1')
        appearance = page.get_by_role('combobox', name='Sheet appearance')
        appearance.select_option('1')
        pixel = '''() => {
            const c=document.querySelector('#preview').getContext('2d'), d=c.getTransform().a;
            return Array.from(c.getImageData(Math.floor(12*d),Math.floor(c.canvas.height/2),1,1).data);
        }'''
        base = page.evaluate(pixel)
        page.locator('#accessible').get_by_role('button', name='Open settings sheet').evaluate(
            'element=>element.click()')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===1')
        assert page.locator('#accessible [role=dialog]').get_attribute('aria-modal') == 'true'
        snapshot = '''() => {
            const e=cuiGallery.exports;
            const commands=Array.from({length:e.gallery_count()},(_,i)=>
                Array.from({length:14},(_,f)=>e.gallery_command(i,f)));
            return {tint:commands.some(c=>c[0]===0&&c.slice(5,9).join()==='16,27,46,120'),
                    radius:commands.some(c=>c[0]===0&&(c[12]?c[13]:c[9])===18),
                    stroke:commands.some(c=>c[0]===1&&c[10]===2),
                    shadow:commands.filter(c=>c[0]===7).length};
        }'''
        accent = page.evaluate(snapshot)
        assert accent['tint'] and accent['radius'] and accent['stroke'] and accent['shadow'] >= 1, accent
        assert page.evaluate(pixel) != base
        assert 'CUI_SHADOW_XL' in page.locator('#snippet').inner_text()
        appearance.select_option('2')
        page.wait_for_function(f'()=>!({snapshot})().tint && !({snapshot})().radius')
        assert page.evaluate(pixel) == base
        assert page.locator('#accessible [role=dialog]').get_attribute('aria-modal') == 'true'
        assert 'CUI_SHEET_STYLE_BACKDROP_V1' in page.locator('#snippet').inner_text()
        assert 'CUI_SHADOW_XL' not in page.locator('#snippet').inner_text()
        assert 'cui_surface_footer_begin' in page.locator('#snippet').inner_text()
        semantic_bounds = '''(name) => {
            const e=cuiGallery.exports, decoder=new TextDecoder();
            for(let i=0;i<e.gallery_semantic_count();i++){
                const label=decoder.decode(new Uint8Array(e.memory.buffer,
                    e.gallery_semantic_name(i),e.gallery_semantic_length(i)));
                if(label===name)
                    return [1,2,3,4].map(field=>e.gallery_semantic(i,field));
            }
            return null;
        }'''
        panel_name = 'Workspace settings'
        flush_panel = page.evaluate(semantic_bounds, panel_name)
        assert flush_panel and flush_panel[1] == 0
        page.get_by_role('combobox', name='Sheet panel insets').select_option('1')
        page.wait_for_function(f'(name)=>({semantic_bounds})(name)?.[1]===48', arg=panel_name)
        inset_panel = page.evaluate(semantic_bounds, panel_name)
        assert inset_panel == [flush_panel[0] - 12, 48, flush_panel[2], flush_panel[3] - 48]
        assert 'cui_sheet_present_v1' in page.locator('#snippet').inner_text()
        assert '.top = 48' in page.locator('#snippet').inner_text()
        page.get_by_role('combobox', name='Sheet header').select_option('1')
        dialog = page.locator('#accessible').get_by_role('dialog', name=panel_name)
        reset = dialog.get_by_role('button', name='Reset', exact=True)
        updates = dialog.get_by_role('checkbox', name='Automatic updates')
        reset.wait_for(state='attached')
        assert dialog.get_attribute('aria-labelledby') is None
        assert 'cui_sheet_begin_composed_v1' in page.locator('#snippet').inner_text()
        assert updates.get_attribute('aria-checked') == 'true'
        updates.evaluate('element=>element.click()')
        page.wait_for_function(
            'document.querySelector(\'#accessible [aria-label="Automatic updates"]\')'
            '?.getAttribute("aria-checked")==="false"')
        reset.evaluate('element=>element.click()')
        page.wait_for_function(
            'document.querySelector(\'#accessible [aria-label="Automatic updates"]\')'
            '?.getAttribute("aria-checked")==="true"')
        assert page.evaluate('cuiGallery.exports.gallery_surface_open(2)') == 1
        reset_before = page.evaluate(semantic_bounds, 'Reset')
        assert reset_before

        setting_name = 'Confirm before archiving'
        action_name = 'Apply changes'
        setting_before = page.evaluate(semantic_bounds, setting_name)
        action_before = page.evaluate(semantic_bounds, action_name)
        assert setting_before and action_before and setting_before[1] < action_before[1], (
            setting_before, action_before)
        box = canvas.bounding_box()
        page.mouse.move(box['x'] + setting_before[0] + 12, box['y'] + setting_before[1] + 10)
        page.mouse.wheel(0, 128)
        page.wait_for_function(
            f'([name,y])=>({semantic_bounds})(name)?.[1]<y',
            arg=[setting_name, setting_before[1]])
        assert page.evaluate(semantic_bounds, action_name) == action_before
        assert page.evaluate(semantic_bounds, 'Reset') == reset_before
        page.mouse.click(box['x'] + action_before[0] + action_before[2] / 2,
                         box['y'] + action_before[1] + action_before[3] / 2)
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0')
        page.locator('#accessible').get_by_role('button', name='Open settings sheet').evaluate(
            'element=>element.click()')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===1')
        box = canvas.bounding_box()
        page.mouse.click(box['x'] + inset_panel[0] + inset_panel[2] / 2, box['y'] + 20)
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0')

        page.get_by_role('combobox', name='Sheet header').select_option('0')
        mode = page.get_by_role('combobox', name='Sheet input mode')
        mode.select_option('1')
        appearance.select_option('1')
        page.locator('#accessible').get_by_role('button', name='Open settings sheet').evaluate(
            'element=>element.click()')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===1')
        assert mode.is_disabled()
        assert page.locator('#accessible [role=dialog]').get_attribute('aria-modal') == 'false'
        assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
        assert not page.evaluate(snapshot)['tint']
        assert 'cui_sheet_present_nonmodal_v1' in page.locator('#snippet').inner_text()
        backdrop_name = 'Show project IDs'
        setting_box = page.evaluate(semantic_bounds, backdrop_name)
        assert setting_box and setting_box[0] + setting_box[2] < inset_panel[0]
        canvas.scroll_into_view_if_needed()
        box = canvas.bounding_box()
        x = box['x'] + setting_box[0] + setting_box[2] / 2
        y = box['y'] + setting_box[1] + setting_box[3] / 2
        checked = '''(value)=>document.querySelector(
            '#accessible [role=checkbox][aria-label="Show project IDs"]'
        )?.getAttribute('aria-checked')===value'''
        page.mouse.click(x, y)
        page.wait_for_function(checked, arg='true')
        page.touchscreen.tap(x, y)
        page.wait_for_function(checked, arg='false')
        assert page.evaluate('cuiGallery.exports.gallery_surface_open(2)') == 1
        page.locator('#accessible').get_by_role('button', name=action_name).evaluate(
            'element=>element.click()')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0')
        assert mode.is_enabled()

        mode.select_option('2')
        page.locator('#accessible').get_by_role('button', name='Open settings sheet').evaluate(
            'element=>element.click()')
        page.wait_for_function('cuiGallery.exports.gallery_keyboard_trapped()===1')
        assert mode.is_disabled()
        assert page.locator('#accessible [role=dialog]').get_attribute('aria-modal') is None
        assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
        assert not page.evaluate(snapshot)['tint']
        assert 'CUI_SHEET_INPUT_TRAPPED_FOCUS_V1' in page.locator('#snippet').inner_text()

        # Focus the last Sheet control through the semantic mirror, then wrap
        # through actual browser Tab keystrokes without leaving the canvas.
        focused_name = """() => {
            const e=cuiGallery.exports, decoder=new TextDecoder();
            for(let i=0;i<e.gallery_semantic_count();i++) {
                if(e.gallery_semantic(i,7))return decoder.decode(new Uint8Array(
                    e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)));
            }
            return null;
        }"""
        apply = page.locator('#accessible').get_by_role('button', name=action_name)
        apply.evaluate('element=>element.focus()')
        page.wait_for_function(f'name=>({focused_name})()===name', arg=action_name)
        page.keyboard.press('Tab')
        page.wait_for_function(f'name=>({focused_name})()!==name', arg=action_name)
        first = page.evaluate(focused_name)
        assert first not in (None, 'Open settings sheet', backdrop_name)
        assert page.evaluate('document.activeElement.id') == 'preview'
        page.keyboard.press('Shift+Tab')
        page.wait_for_function(f'name=>({focused_name})()===name', arg=action_name)

        canvas.scroll_into_view_if_needed()
        box = canvas.bounding_box()
        setting_box = page.evaluate(semantic_bounds, backdrop_name)
        x = box['x'] + setting_box[0] + setting_box[2] / 2
        y = box['y'] + setting_box[1] + setting_box[3] / 2
        page.mouse.click(x, y)
        page.wait_for_function(checked, arg='true')
        page.touchscreen.tap(x, y)
        page.wait_for_function(checked, arg='false')
        assert page.evaluate(focused_name) == action_name

        # Focus can enter a clipped setting through the semantic mirror.
        # The next real Tab reveals the last setting without moving Apply.
        penultimate = 'Show keyboard hints'
        last = 'Remember last workspace'
        body_name = 'Surface content'
        body_bounds = page.evaluate(semantic_bounds, body_name)
        pinned = page.evaluate(semantic_bounds, action_name)
        initially_clipped = page.evaluate(semantic_bounds, last)
        assert body_bounds and pinned and initially_clipped
        assert initially_clipped[1] > body_bounds[1] + body_bounds[3]
        page.locator('#accessible').get_by_role('checkbox', name=penultimate).evaluate(
            'element=>element.focus()')
        within_body = f"""([name, body]) => {{
            const target = ({semantic_bounds})(name);
            return ({focused_name})() === name && target && target[1] >= body[1] - .1 &&
                   target[1] + target[3] <= body[1] + body[3] + .1;
        }}"""
        page.wait_for_function(within_body, arg=[penultimate, body_bounds])
        page.keyboard.press('Tab')
        page.wait_for_function(within_body, arg=[last, body_bounds])
        assert page.evaluate(semantic_bounds, action_name) == pinned
        page.keyboard.press('Tab')
        page.wait_for_function(f'name=>({focused_name})()===name', arg=action_name)

        # The accessibility activation uses its own input route, with no
        # synthesized pointer press or transfer of keyboard focus.
        backdrop = page.locator('#accessible').get_by_role('checkbox', name=backdrop_name)
        pointer_counts = '[2,3].map(f=>cuiGallery.exports.gallery_pointer_stats(f))'
        before = page.evaluate(pointer_counts)
        backdrop.evaluate('element=>element.click()')
        page.wait_for_function(checked, arg='true')
        assert page.evaluate(pointer_counts) == before
        assert page.evaluate(focused_name) == action_name
        assert page.evaluate('cuiGallery.exports.gallery_surface_open(2)') == 1
        page.keyboard.press('Escape')
        page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0')
        assert page.evaluate('cuiGallery.exports.gallery_keyboard_trapped()') == 0
        assert page.evaluate(focused_name) == 'Open settings sheet'
        assert mode.is_enabled()
        assert not errors, errors
    finally:
        page.close()


def verify_settings_virtualization(browser, url):
    snapshot = """() => {
        const e = cuiGallery.exports, decoder = new TextDecoder(), nodes = [];
        for (let i = 0; i < e.gallery_semantic_count(); i++) {
            const name = decoder.decode(new Uint8Array(e.memory.buffer,
                e.gallery_semantic_name(i), e.gallery_semantic_length(i)));
            const f = n => e.gallery_semantic(i, n);
            nodes.push({name, role:f(0), bounds:[1,2,3,4].map(f), focused:!!f(7),
                        y:f(19), max:f(21)});
        }
        return {sidebar:nodes.filter(n=>n.max>0&&n.name==='Scrollable content')
                             .sort((a,b)=>a.bounds[0]-b.bounds[0])[0],
                first:nodes.find(n=>n.role===3&&n.name==='Sync workspace 01'),
                last:nodes.find(n=>n.role===3&&n.name==='Sync workspace 48'),
                search:nodes.find(n=>n.role===6&&n.name==='Search settings'),
                navigation:nodes.find(n=>n.role===23&&n.name==='Workspace 48')};
    }"""
    context = browser.new_context(viewport={'width': 1280, 'height': 920},
                                  has_touch=True, reduced_motion='reduce')
    page = context.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.goto(url + '#Settings')
        page.wait_for_function('window.cuiGallery?.renderedComponent==="Settings"')
        page.locator('#settings-example').select_option('1')
        page.wait_for_function(f'() => Boolean(({snapshot})().sidebar)')
        canvas = page.locator('canvas')
        canvas.scroll_into_view_if_needed()
        start = page.evaluate(snapshot)
        assert start.get('first') and not start.get('last'), start
        assert page.evaluate('cuiGallery.exports.gallery_settings_stats(11)') == 48
        assert 0 < page.evaluate('cuiGallery.exports.gallery_settings_stats(10)') < 20
        excerpt = page.locator('#snippet').inner_text()
        assert 'cui_settings_virtualized' in excerpt
        headers = Path(__file__).resolve().parents[2] / 'include'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                        '-fsyntax-only', '-I', str(headers), '-x', 'c', '-'],
                       input=excerpt, text=True, check=True)

        canvas_rect = canvas.bounding_box()
        x, y, width, _ = start['sidebar']['bounds']
        page.mouse.move(canvas_rect['x'] + x + width / 2, canvas_rect['y'] + y + 100)
        page.mouse.wheel(0, 180)
        page.wait_for_function(f'y=>({snapshot})().sidebar.y>y', arg=start['sidebar']['y'])
        after_wheel = page.evaluate(snapshot)
        assert after_wheel['search']['bounds'] == start['search']['bounds']
        assert page.evaluate('cuiGallery.exports.gallery_settings_stats(12)') == 0

        touch = page.context.new_cdp_session(page)
        point = {'x': canvas_rect['x'] + x + width / 2,
                 'y': canvas_rect['y'] + y + 180, 'id': 1}
        touch.send('Input.dispatchTouchEvent', {'type': 'touchStart', 'touchPoints': [point]})
        touch.send('Input.dispatchTouchEvent',
                   {'type': 'touchMove', 'touchPoints': [{**point, 'y': point['y'] - 80}]})
        touch.send('Input.dispatchTouchEvent', {'type': 'touchEnd', 'touchPoints': []})
        page.wait_for_function(f'y=>({snapshot})().sidebar.y>y', arg=after_wheel['sidebar']['y'])
        assert page.evaluate(snapshot)['search']['bounds'] == start['search']['bounds']
        assert page.evaluate('cuiGallery.exports.gallery_settings_stats(12)') == 0

        navigation = page.locator('#accessible [role=treeitem][aria-label="Workspace 48"]')
        navigation.evaluate('node => node.focus()')
        page.wait_for_function(f'''() => {{
            const {{navigation,sidebar}} = ({snapshot})();
            return navigation?.focused && navigation.bounds[1] >= sidebar.bounds[1] &&
                navigation.bounds[1]+navigation.bounds[3] <= sidebar.bounds[1]+sidebar.bounds[3]+1;
        }}''')

        jump = page.locator('#settings-reveal-workspace')
        jump.click()
        last = page.locator('#accessible [role=switch][aria-label="Sync workspace 48"]')
        last.wait_for(state='attached')
        assert page.evaluate('cuiGallery.exports.gallery_settings_stats(12)') > 500
        assert not page.evaluate(snapshot).get('first')
        last.evaluate('node => node.click()')
        page.wait_for_function('document.querySelector(\'#accessible [aria-label="Sync workspace 48"]\')'
                               '?.getAttribute("aria-checked")==="true"')
        canvas.scroll_into_view_if_needed()
        canvas_rect = canvas.bounding_box()
        x, y, width, height = page.evaluate(snapshot)['search']['bounds']
        page.mouse.click(canvas_rect['x'] + x + width / 2, canvas_rect['y'] + y + height / 2)
        page.keyboard.type('workspace 05')
        page.wait_for_function('cuiGallery.exports.gallery_settings_stats(11)===1')
        assert jump.is_disabled()
        assert page.evaluate('cuiGallery.exports.gallery_settings_stats(10)') == 1
        page.keyboard.press('Control+a')
        page.keyboard.press('Backspace')
        page.wait_for_function('cuiGallery.exports.gallery_settings_stats(11)===48')
        jump.click()
        last.wait_for(state='attached')
        assert last.get_attribute('aria-checked') == 'true'
        page.wait_for_function('cuiGallery.exports.gallery_redraw()===0')
        page.locator('#settings-example').select_option('0')
        page.wait_for_function('cuiGallery.exports.gallery_settings_stats(1)===6')
        assert not jump.is_visible()
        assert not errors, errors
    finally:
        context.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium', help='Optional installed Chromium executable')
    parser.add_argument('--attachment-only', action='store_true',
                        help='Run focused Attachment metadata and composition checks only')
    parser.add_argument('--sidebar-only', action='store_true', help='Run focused Sidebar scrolling checks only')
    parser.add_argument('--notification-only', action='store_true', help='Run focused Notification checks only')
    parser.add_argument('--pagination-only', action='store_true', help='Run focused Pagination checks only')
    parser.add_argument('--disclosure-only', action='store_true',
                        help='Run the focused disclosure accessibility checks only')
    parser.add_argument('--sheet-only', action='store_true', help='Run focused Sheet checks only')
    parser.add_argument('--settings-only', action='store_true',
                        help='Run the focused Settings virtualization checks only')
    args = parser.parse_args()
    if not args.disclosure_only and not args.settings_only:
        subprocess.run([sys.executable, str(Path(__file__).with_name('test_snippets.py'))], check=True)
    root = args.directory.resolve()
    # Mount as /cui/ to exercise the same URL shape as GitHub project Pages.
    class Handler(SimpleHTTPRequestHandler):
        def translate_path(self, path):
            if path.startswith('/cui/'):
                path = path[4:]
            return super().translate_path(path)
        def log_message(self, *args):
            pass
    server = ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=str(root)))
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        with sync_playwright() as p:
            options = {'headless': True}
            if args.chromium:
                options['executable_path'] = args.chromium
            browser = p.chromium.launch(**options)
            if args.settings_only:
                verify_settings_virtualization(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                print('Settings long page, sidebar wheel and touch, search and activation passed.')
                browser.close()
                return
            if args.sheet_only:
                verify_sheet_appearance(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                verify_sheet_numeric_resize(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                print('Sheet appearance, fixed regions, modal input and browser range resize passed.')
                browser.close()
                return
            if args.disclosure_only:
                page = browser.new_page()
                page.goto(f'http://127.0.0.1:{server.server_port}/cui/#Accordion')
                verify_joined_accordion(page)
                verify_disclosure_accessibility(page, 'Accordion')
                verify_disclosure_accessibility(page, 'Collapsible')
                verify_disclosure_heading_appearance(page)
                verify_scoped_disclosure_headings(page)
                verify_interactive_disclosure_headings(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                verify_tree_expansion(page)
                print('Disclosure composition, styling and semantic activation passed.')
                browser.close()
                return
            if args.attachment_only:
                verify_attachment_metadata(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                browser.close()
                return
            if args.sidebar_only:
                verify_sidebar_scrolling(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                print('Sidebar scrolling, focus and targeted accessibility activation passed.')
                browser.close()
                return
            if args.notification_only:
                verify_notification_close(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                browser.close()
                return
            if args.pagination_only:
                verify_pagination_custom_size(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                verify_pagination_paint(browser, f'http://127.0.0.1:{server.server_port}/cui/')
                browser.close()
                return
            verify_notification_close(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_attachment_metadata(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_sidebar_scrolling(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_sheet_appearance(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_sheet_numeric_resize(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_settings_virtualization(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            page = browser.new_page(viewport={'width': 1280, 'height': 900}, device_scale_factor=2, permissions=['clipboard-read', 'clipboard-write'])
            errors = []
            page.on('pageerror', lambda error: errors.append(str(error)))
            page.goto(f'http://127.0.0.1:{server.server_port}/cui/')
            page.wait_for_function('window.cuiGallery && window.cuiGallery.catalog.components.length === 78')
            baseline = set(page.evaluate('cuiGallery.catalog.components.map(c => c.name)'))
            extensions = set(page.evaluate('(cuiGallery.catalog.extensions || []).map(c => c.name)'))
            assert len(baseline) == 78 and extensions == {'Video', 'VideoPlayer'} and not baseline & extensions
            assert set(page.evaluate('Object.keys(cuiGallery.stories)')) == baseline | extensions
            assert page.locator('#home-page').is_visible()
            assert page.locator('#gallery-page').is_hidden()
            assert 'Portable C11 UI' in page.title()
            assert page.locator('#home-story-count').inner_text() == str(len(page.evaluate('Object.keys(cuiGallery.stories)')))
            assert page.locator('header').get_by_role('link', name='GitHub', exact=True).count() == 1
            assert page.locator('header a[href*="github.com"] svg[aria-hidden="true"]').count() == 1
            assert page.locator('.search svg[aria-hidden="true"]').count() == 1
            page.screenshot(path='/tmp/cui-web-home-light.png')
            page.emulate_media(color_scheme='dark')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="dark"')
            page.screenshot(path='/tmp/cui-web-home-dark.png')
            page.emulate_media(color_scheme='light')
            page.set_viewport_size({'width':390,'height':844})
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'), 'Homepage overflows mobile viewport'
            page.locator('#menu').click()
            assert page.locator('#sidebar').is_visible()
            page.set_viewport_size({'width':1280,'height':900})
            page.locator('#copy-quickstart').click()
            page.wait_for_function('document.querySelector("#copy-quickstart").textContent==="Copied"')
            assert '#include "cui/cui_components.h"' in page.evaluate('navigator.clipboard.readText()')
            page.evaluate('location.hash="#docs/getting-started"')
            page.wait_for_function('document.querySelector("#docs-page")&&!document.querySelector("#docs-page").hidden')
            assert page.locator('#docs-title').inner_text() == 'CUI'
            assert page.locator('#docs-content h1').count() == 0
            assert page.locator('#docs-content span#doc-cui').count() == 1
            assert page.get_by_role('link', name='View Markdown source').count() == 1
            assert page.locator('#docs-content a[href="#docs/api"]').count() >= 1
            assert page.locator('#docs-nav a').count() >= 40
            page.wait_for_function('document.querySelector("#docs-content img")?.complete&&document.querySelector("#docs-content img")?.naturalWidth>0')
            page.wait_for_function('window.scrollY===0')
            page.screenshot(path='/tmp/cui-web-docs.png')
            page.evaluate('location.hash="#docs/getting-started/build-and-run"')
            page.wait_for_function('document.querySelector("#doc-build-and-run")?.getBoundingClientRect().top<200&&window.scrollY>0')
            page.locator('#docs-content a[href="#docs/api"]').first.click()
            page.wait_for_function('location.hash==="#docs/api"&&document.querySelector("#docs-title").textContent.includes("API")')
            page.evaluate('location.hash="#docs/ai-agents"')
            page.wait_for_function('document.querySelector("#docs-title").textContent==="Build CUI applications with an AI agent"')
            for marker in ('npx skills add', 'My application requirements:'):
                block = page.locator('#docs-content pre').filter(has_text=marker)
                expected = block.locator('code').text_content()
                button = block.locator('.docs-copy')
                button.click()
                page.wait_for_function("button => button.textContent === 'Copied'", arg=button.element_handle())
                assert page.evaluate('navigator.clipboard.readText()') == expected
            exports = page.evaluate("async()=>{const names=['llms.txt','llm.txt','llms-full.txt','llm-full.txt','markdown/docs/AI_AGENTS.md'];return Promise.all(names.map(async name=>{const response=await fetch('./'+name);if(!response.ok)throw Error(name);return response.text();}));}")
            assert exports[0] == exports[1] and exports[2] == exports[3]
            assert 'markdown/docs/START_HERE.md' in exports[0]
            assert 'Current component feature manifest' in exports[2]
            assert 'My application requirements:' in exports[4]
            page.evaluate('location.hash="#docs/start-here"')
            page.wait_for_function('document.querySelector("#docs-title").textContent==="Start building with CUI"')
            assert page.locator('#docs-content .docs-copy').count() == 2
            # Slash searches the current documentation/component context.
            page.locator('header a[href="#Button"]').click()
            page.wait_for_function('window.cuiGallery?.renderedComponent==="Button"')
            page.keyboard.press('/')
            assert page.locator('#search').evaluate('(node)=>document.activeElement===node')
            page.locator('#search').fill('bt')
            assert page.locator('#catalog a').first.get_attribute('href') == '#Button'
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.renderedComponent==="Button"&&cuiGallery.exports.gallery_count()>0')
            assert page.locator('#gallery-page').is_visible()
            pointer_before = page.evaluate('[cuiGallery.exports.gallery_pointer_stats(2),cuiGallery.exports.gallery_pointer_stats(3)]')
            canvas = page.locator('canvas')
            canvas_box = canvas.bounding_box()
            for clicks in (1, 2, 3):
                page.mouse.click(canvas_box['x']+5, canvas_box['y']+5, click_count=clicks)
                assert page.evaluate('[cuiGallery.exports.gallery_pointer_stats(0),cuiGallery.exports.gallery_pointer_stats(1)]') == [clicks, clicks]
            assert page.evaluate('[cuiGallery.exports.gallery_pointer_stats(2),cuiGallery.exports.gallery_pointer_stats(3)]') == [pointer_before[0]+6, pointer_before[1]+6]
            touch_context = browser.new_context(has_touch=True, viewport={'width':1280,'height':900})
            touch_page = touch_context.new_page()
            touch_page.goto(f'http://127.0.0.1:{server.server_port}/cui/#Button')
            touch_page.wait_for_function('window.cuiGallery&&cuiGallery.renderedComponent==="Button"&&cuiGallery.exports.gallery_count()>0')
            touch_page.locator('canvas').tap(position={'x':5,'y':5})
            assert touch_page.evaluate('[cuiGallery.exports.gallery_pointer_stats(0),cuiGallery.exports.gallery_pointer_stats(1),cuiGallery.exports.gallery_pointer_stats(2),cuiGallery.exports.gallery_pointer_stats(3)]') == [1,1,1,1]
            touch_context.close()
            key_delivery = page.evaluate('''() => {
                const e=cuiGallery.exports, canvas=document.querySelector('canvas');
                const chars='abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
                const seen=new Set();
                for(const character of chars){
                    const expected=e.gallery_key_identity(character.charCodeAt(0));
                    if(!expected || e.gallery_key_character(expected)!==character.toUpperCase().charCodeAt(0))
                        throw Error(`bad key identity: ${character}`);
                    canvas.dispatchEvent(new KeyboardEvent('keydown',{key:character,bubbles:true}));
                    if(e.gallery_key_stats(0)!==expected)throw Error(`lost keydown: ${character}`);
                    canvas.dispatchEvent(new KeyboardEvent('keyup',{key:character,bubbles:true}));
                    if(e.gallery_key_stats(1)!==expected)throw Error(`lost keyup: ${character}`);
                    seen.add(expected);
                }
                if(e.gallery_key_identity('!'.charCodeAt(0))!==0||seen.size!==36)
                    throw Error('shortcut identity collision or punctuation mapping');
                return [e.gallery_key_stats(2),e.gallery_key_stats(3),seen.size];
            }''')
            assert key_delivery == [62,62,36], key_delivery
            def control_change(control, value):
                if control == "control-size" and not page.locator("#design-size").is_hidden():
                    control, value = "design-size", {0:3,1:2,2:5,3:1}[int(value)]
                before = page.evaluate('({control,value})=>{const node=document.getElementById(control);if(node.type==="checkbox")node.checked=value;else node.value=String(value);node.dispatchEvent(new Event("change",{bubbles:true}));return cuiGallery.frame;}', {'control':control,'value':value})
                try:
                    page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before)
                except Exception:
                    print('Control render failure', control, value, page.evaluate("""()=>({
                        frame:cuiGallery.frame,component:cuiGallery.renderedComponent,
                        note:document.querySelector('#preview-note').textContent,
                        error:cuiGallery.exports.gallery_error(),visibility:document.visibilityState})"""), errors, flush=True)
                    raise
            assert page.locator('#theme').input_value() == '3'
            assert page.evaluate('getComputedStyle(document.body).colorScheme') == 'light'
            neutral_backgrounds = {
                'default-light': page.evaluate('getComputedStyle(document.body).backgroundColor'),
            }
            light_canvas = page.evaluate('Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_command(0,i+5))')
            page.emulate_media(color_scheme='dark')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="dark"&&cuiGallery.exports.gallery_command(0,0)===0')
            neutral_backgrounds['default-dark'] = page.evaluate('getComputedStyle(document.body).backgroundColor')
            assert neutral_backgrounds['default-dark'] != neutral_backgrounds['default-light']
            page.wait_for_function('(light)=>Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_command(0,i+5)).some((value,i)=>value!==light[i])', arg=light_canvas)
            control_change('theme', '0')
            assert page.evaluate('getComputedStyle(document.body).colorScheme') == 'light'
            page.wait_for_function('(light)=>Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_command(0,i+5)).every((value,i)=>value===light[i])', arg=light_canvas)
            page.emulate_media(color_scheme='light')
            page.emulate_media(color_scheme='dark')
            assert page.evaluate('getComputedStyle(document.body).colorScheme') == 'light'
            control_change('theme', '3')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="dark"')
            page.emulate_media(color_scheme='light')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="light"')
            page.locator('#palette-trigger').click()
            page.locator('#palette-menu [data-palette="high-contrast"]').click()
            assert page.evaluate('getComputedStyle(document.body).backgroundColor') == 'rgb(255, 255, 255)'
            page.locator('#palette-trigger').click()
            page.locator('#palette-menu [data-palette="system"]').click()
            # Named themes use pinned colors in the draw theme. The neutral presets
            # share the site's system colors, and other presets also tint the shell.
            presets = page.evaluate('cuiGallery.themes')
            assert len(presets) == 38
            assert page.locator('#palette-menu [role=group]').count() == 4
            assert page.locator('#palette-menu [role=option]').count() == 40
            for index, preset in enumerate(presets):
                page.locator('#palette-trigger').click()
                assert page.locator('#palette-menu .palette-check:visible').count() == 1
                if index == 0:
                    page.screenshot(path='/tmp/cui-web-palette-light.png')
                before_palette_frame = page.evaluate('cuiGallery.frame')
                page.locator(f'#palette-menu [data-palette="{preset["id"]}"]').click()
                expected_channels = [int(preset['colors']['background'][n:n+2],16) for n in (1,3,5,7)]
                red, green, blue, _ = expected_channels
                shell_background = neutral_backgrounds.get(preset['id'], f'rgb({red}, {green}, {blue})')
                assert page.evaluate('cuiGallery.themeChoice') == preset['id']
                assert page.evaluate('getComputedStyle(document.body).backgroundColor') == shell_background, preset['id']
                page.wait_for_function('''expected=>cuiGallery.frame>expected.before&&
                    [0,1,2,3].every((channel)=>cuiGallery.exports.gallery_theme_channel(0,channel)===expected.rgba[channel])''',
                    arg={'before':before_palette_frame,'rgba':expected_channels})
                channels = page.evaluate('Array.from({length:4},(_,channel)=>cuiGallery.exports.gallery_theme_channel(0,channel))')
                assert channels == expected_channels, (index,preset['name'],channels)
                assert page.locator('#palette-trigger').get_attribute('aria-expanded') == 'false'
                assert page.locator('#palette-trigger').evaluate('(node)=>document.activeElement===node')
                if index == 12:
                    page.locator('#palette-trigger').click()
                    page.screenshot(path='/tmp/cui-web-palette-dark.png')
                    page.keyboard.press('Escape')
            page.reload()
            page.wait_for_function('window.cuiGallery&&cuiGallery.themeChoice===localStorage.getItem("cui.theme")')
            assert page.locator('#palette-label').inner_text() == presets[-1]['name']
            page.emulate_media(color_scheme='dark')
            page.emulate_media(color_scheme='light')
            assert page.evaluate('getComputedStyle(document.body).colorScheme') == 'dark'
            page.locator('#palette-trigger').click()
            page.keyboard.press('Home')
            assert page.locator('#palette-menu [data-palette="system"]').evaluate('(node)=>document.activeElement===node')
            page.keyboard.press('ArrowDown')
            assert page.locator('#palette-menu [data-palette="default-light"]').evaluate('(node)=>document.activeElement===node')
            assert page.locator('#palette-menu [tabindex="0"]').count() == 1
            page.keyboard.press('Escape')
            assert page.locator('#palette-trigger').evaluate('(node)=>document.activeElement===node')
            page.locator('#palette-trigger').click()
            page.keyboard.press('Home')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.themeChoice==="system"')
            page.locator('#palette-trigger').click()
            page.mouse.click(700, 250)
            assert page.locator('#palette-menu').is_hidden()
            page.emulate_media(color_scheme='dark')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="dark"')
            page.emulate_media(color_scheme='light')
            page.wait_for_function('getComputedStyle(document.body).colorScheme==="light"')
            assert page.request.get(f'http://127.0.0.1:{server.server_port}/cui/LICENSE.txt').ok
            assert page.locator('#catalog a').count() == len(baseline | extensions)
            assert page.locator('#name').inner_text() == 'Button'
            assert page.locator('#accessible [role=link][aria-label="Link"]').count() == 1
            assert page.get_by_role('link', name='View source').count() == 1
            assert page.locator('#reference').count() == 0
            page.locator('canvas').focus()
            page.keyboard.press('/')
            page.wait_for_function('document.activeElement===document.querySelector("#search")')
            page.keyboard.press('Escape')
            page.locator('#copy-snippet').click()
            page.wait_for_function('document.querySelector("#copy-snippet").textContent==="Copied"')
            assert page.evaluate('navigator.clipboard.readText()') == page.locator('#snippet').inner_text()
            assert page.evaluate('cuiGallery.exports.gallery_clicks()') == 0
            assert page.locator('#accessible [aria-busy=true]').count() == 1
            canvas = page.locator('canvas')
            bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(0,i+1))')
            # The richer Button story can exceed the viewport. Target the real
            # first control rather than assuming the entire canvas fits.
            page.evaluate('(bounds)=>{const c=document.querySelector("canvas"),r=c.getBoundingClientRect();window.scrollBy({top:r.top+bounds[1]+bounds[3]/2-innerHeight/2,behavior:"instant"});}', bounds)
            box = canvas.bounding_box()
            assert page.evaluate('({x,y})=>document.elementFromPoint(x,y)===document.querySelector("canvas")', {'x':box['x']+bounds[0]+bounds[2]/2,'y':box['y']+bounds[1]+bounds[3]/2}), 'Button point covered or outside viewport'
            page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2, button='right')
            page.wait_for_timeout(50)
            assert page.evaluate('cuiGallery.exports.gallery_clicks()') == 0
            page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
            page.wait_for_function('cuiGallery.exports.gallery_clicks() === 1')
            assert page.evaluate('cuiGallery.exports.gallery_semantic(0,7)') == 0
            page.keyboard.press('Tab')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_clicks() === 2')
            control_change('disabled', True)
            page.wait_for_function('cuiGallery.exports.gallery_semantic(0,5) === 1')
            page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
            page.wait_for_timeout(80)
            assert page.evaluate('cuiGallery.exports.gallery_clicks()') == 2
            height = page.evaluate('cuiGallery.exports.gallery_semantic(0,4)')
            control_change('density', '1')
            page.wait_for_function('(height)=>cuiGallery.exports.gallery_semantic(0,4)<height', arg=height)
            control_change('density', '0')
            control_change('disabled', False)
            def button_text_geometry():
                return page.evaluate('''()=>{
                    const e=cuiGallery.exports,c=document.querySelector('canvas'),ctx=c.getContext('2d'),scale=c.width/c.clientWidth;
                    const bounds=[1,2,3,4].map(f=>e.gallery_semantic(0,f));
                    const text=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='Run action');
                    if(text===undefined)return null;
                    const x=e.gallery_command(text,1),w=e.gallery_command(text,3),font=e.gallery_command(text,11);
                    let top=Infinity,bottom=-Infinity;
                    for(let py=Math.ceil(bounds[1]*scale);py<Math.floor((bounds[1]+bounds[3])*scale);py++){
                      const row=ctx.getImageData(Math.ceil((x+1)*scale),py,Math.floor((w-2)*scale),1).data;
                      const pixels=Array.from({length:row.length/4},(_,i)=>[row[i*4],row[i*4+1],row[i*4+2]]);
                      const bg=[0,1,2].map(ch=>pixels.map(p=>p[ch]).sort((a,b)=>a-b)[Math.floor(pixels.length/2)]);
                      const ink=pixels.some(p=>Math.abs(p[0]-bg[0])+Math.abs(p[1]-bg[1])+Math.abs(p[2]-bg[2])>120);
                      if(ink){top=Math.min(top,py/scale);bottom=Math.max(bottom,(py+1)/scale);}
                    }
                    return {height:bounds[3],font,center:(top+bottom)/2-(bounds[1]+bounds[3]/2),ink:bottom-top};
                }''')
            for theme in ('0', '1'):
                control_change('theme', theme)
                for size, height, font in ((1,20,12),(2,24,14),(3,32,16),(4,32,16),
                                           (5,40,18),(6,48,20),(7,56,24),(8,64,30),(9,80,36)):
                    control_change('design-size', size)
                    geometry = button_text_geometry()
                    assert geometry and abs(geometry['height']-height) < .3, (theme,size,geometry)
                    assert abs(geometry['font']-font) < .1, (theme,size,geometry)
                    assert geometry['ink'] > 4 and abs(geometry['center']) < 2.5, (theme,size,geometry)
                    assert page.locator('#control-size').is_hidden()
            control_change('design-size', '3')
            assert page.locator('#control-size').is_hidden()
            for radius, expected in ((0,0),(4,8),(6,16)):
                control_change('design-radius', radius)
                actual = page.evaluate("""()=>{const e=cuiGallery.exports,b=[1,2,3,4].map(f=>e.gallery_semantic(0,f));
                    const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===0&&Math.abs(e.gallery_command(i,1)-b[0])<.1&&Math.abs(e.gallery_command(i,2)-b[1])<.1&&Math.abs(e.gallery_command(i,3)-b[2])<.1&&Math.abs(e.gallery_command(i,4)-b[3])<.1);return i===undefined?null:e.gallery_command(i,9);}""")
                assert actual == expected, (radius,actual)
            control_change('design-radius', '-1')
            for spacing in (0,2,6):
                control_change('design-spacing', spacing)
                gap = page.evaluate("""()=>{const e=cuiGallery.exports;
                    const texts=Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===2);
                    const label=texts.find(i=>new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))).startsWith('Clicked '));
                    const font=e.gallery_command(label,11),natural=font*1.25;
                    return e.gallery_command(label,2)-(e.gallery_semantic(0,2)+e.gallery_semantic(0,4));}""")
                # Label uses natural line height; the root gap separates it from the button.
                assert abs(gap-spacing*4)<.5, (spacing,gap)
            control_change('design-spacing', '-1')
            assert page.locator('#features tr').count() > 0
            assert page.locator('#reference').count() == 0
            assert 'gpui' not in page.locator('body').inner_text().lower()
            assert page.locator('#design-size option[value="0"]').count() == 0
            control_change('theme', '1')
            assert page.locator('body.dark').count() == 1
            page.evaluate('''()=>{window.styledTextFonts={};window.styledTextPaint={};const original=CanvasRenderingContext2D.prototype.fillText;window.restoreFillText=()=>{CanvasRenderingContext2D.prototype.fillText=original};CanvasRenderingContext2D.prototype.fillText=function(value,...args){if(['Semibold heading','Italic emphasis','Monospace code'].includes(value)){window.styledTextFonts[value]=this.font;window.styledTextPaint[value]={y:args[1],baseline:this.textBaseline};}return original.call(this,value,...args)}}''')
            page.evaluate('location.hash="Theme"')
            page.wait_for_function('cuiGallery.renderedComponent==="Theme"')
            page.wait_for_function("Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===2 && new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))==='Themes are reusable design tokens')")
            for token in ['Background','Surface','Text','Primary','Border','Focus']:
                assert page.evaluate("label=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))===label)}", token)

            page.wait_for_function('Object.keys(window.styledTextFonts).length===3')
            fonts = page.evaluate('window.styledTextFonts')
            assert '600' in fonts['Semibold heading'], fonts
            assert 'italic' in fonts['Italic emphasis'], fonts
            assert 'monospace' in fonts['Monospace code'], fonts
            page.evaluate('window.restoreFillText()')
            styled = page.evaluate('''()=>{const e=cuiGallery.exports,labels=['Semibold heading','Italic emphasis','Monospace code'];return labels.map(label=>{const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))===label);return i===undefined?null:[22,23,24].map(f=>e.gallery_command(i,f))})}''')
            assert styled == [[2,0,0],[0,1,0],[0,0,1]], styled
            widths = page.evaluate('''(fonts)=>{const e=cuiGallery.exports,ctx=document.querySelector('canvas').getContext('2d');return Object.entries(fonts).map(([label,font])=>{const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))===label);ctx.font=font;return [label,e.gallery_command(i,3),ctx.measureText(label).width]})}''', fonts)
            assert all(abs(bounds_width-measured_width)<2 for _,bounds_width,measured_width in widths), widths
            font_metrics = page.evaluate('''()=>{
                const e=cuiGallery.exports,ctx=document.querySelector('canvas').getContext('2d');
                const pointer=e.malloc(12),out=new Float32Array(e.memory.buffer,pointer,3),results=[];
                for(const label of ['Semibold heading','Italic emphasis','Monospace code']){
                    const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))===label);
                    const size=e.gallery_command(i,11),weight=e.gallery_command(i,22),italic=e.gallery_command(i,23),monospace=e.gallery_command(i,24);
                    out.set([37,41,43]);const available=e.gallery_font_metrics(size,weight,italic,monospace,pointer);
                    ctx.font=window.styledTextFonts[label];const browser=ctx.measureText('');
                    results.push({label,available,metrics:Array.from(out),browser:[browser.fontBoundingBoxAscent,browser.fontBoundingBoxDescent,size*1.25],commandY:e.gallery_command(i,2),paint:window.styledTextPaint[label]});
                }
                const invalid=[];
                for(const [size,weight] of [[0,0],[-14,0],[NaN,0],[14,99]]){
                    out.set([37,41,43]);invalid.push([e.gallery_font_metrics(size,weight,0,0,pointer),Array.from(out)]);
                }
                const original=CanvasRenderingContext2D.prototype.measureText;
                CanvasRenderingContext2D.prototype.measureText=function(text){const value=original.call(this,text);return {width:value.width};};
                out.set([37,41,43]);invalid.push([e.gallery_font_metrics(14,0,0,0,pointer),Array.from(out)]);
                CanvasRenderingContext2D.prototype.measureText=original;
                e.free(pointer);return {results,invalid};
            }''')
            for result in font_metrics['results']:
                assert result['available'] == 1, result
                assert all(abs(a-b)<0.05 for a,b in zip(result['metrics'],result['browser'])), result
                ascent,descent,line_height = result['metrics']
                expected_y = result['commandY'] + (line_height-ascent-descent)/2 + ascent
                assert result['paint']['baseline'] == 'alphabetic' and abs(result['paint']['y']-expected_y)<0.05, result
            assert all(available == 0 and values == [37,41,43] for available,values in font_metrics['invalid']), font_metrics['invalid']
            shape = page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).find(i=>{const e=cuiGallery.exports;return e.gallery_command(i,0)===0&&e.gallery_command(i,5)===29&&e.gallery_command(i,6)===100;})')
            assert shape is not None
            assert page.evaluate('(i)=>Array.from({length:5},(_,j)=>cuiGallery.exports.gallery_command(i,12+j))', shape) == [1,24,0,0,18]
            pixels = page.evaluate('''(i)=>{
                const e=cuiGallery.exports,c=document.querySelector('canvas'),ctx=c.getContext('2d');
                const x=e.gallery_command(i,1),y=e.gallery_command(i,2),scale=c.width/c.clientWidth;
                return [[60,32],[1,32],[116,32],[60,1],[60,62],[1,1]].map(([dx,dy])=>Array.from(ctx.getImageData(Math.floor((x+dx)*scale),Math.floor((y+dy)*scale),1,1).data));
            }''', shape)
            blue, orange = [29,100,220,255], [240,150,20,255]
            assert all(all(abs(a-b) <= 1 for a,b in zip(pixel,expected))
                       for pixel,expected in zip(pixels[:5],[blue,blue,orange,orange,blue])), pixels
            assert pixels[5] not in [blue,orange], pixels
            focusable_log = page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,0)===38&&cuiGallery.exports.gallery_semantic(i,33)===1)')
            passive_log = page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,0)===38&&cuiGallery.exports.gallery_semantic(i,33)===0)')
            assert focusable_log is not None and passive_log is not None
            assert page.locator('#accessible [role=log]').count() == 2
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,9)', passive_log) == -1
            theme_button = page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,0)===1)')
            b = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', theme_button)
            rect = canvas.bounding_box()
            page.mouse.click(rect['x']+b[0]+b[2]/2,rect['y']+b[1]+b[3]/2)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=theme_button)
            page.keyboard.press('Tab')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=focusable_log)
            page.keyboard.press('Tab')
            page.wait_for_function('document.activeElement!==document.querySelector("canvas")')
            for name in page.evaluate('Object.keys(cuiGallery.stories)'):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>document.querySelector("#name").textContent===name && cuiGallery.renderedComponent===name', arg=name)
                page.wait_for_timeout(50)
                assert page.locator('#preview-card').is_visible(), name
                assert 'draw commands' in page.locator('#preview-note').inner_text(), (name, page.locator('#preview-note').inner_text(), errors)
                excerpt = page.locator('#snippet').inner_text()
                assert excerpt.strip() and 'No complete styled browser example' not in excerpt, name
            def semantic_index(name, role=None):
                return page.evaluate('({name,role})=>Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>{const e=cuiGallery.exports;return (role===null?e.gallery_semantic(i,0)!==27:e.gallery_semantic(i,0)===role)&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name;})', {'name':name,'role':role})
            def wait_semantic(name, role):
                page.wait_for_function('({name,role})=>Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>{const e=cuiGallery.exports;return e.gallery_semantic(i,0)===role&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name;})', arg={'name':name,'role':role})
            def semantic_point(name, role=None):
                canvas.scroll_into_view_if_needed()
                probe = '''({name,role})=>{
                    const e=cuiGallery.exports,canvas=document.querySelector('canvas');
                    const index=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>
                        (role===null?e.gallery_semantic(i,0)!==27:e.gallery_semantic(i,0)===role)&&
                        new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name);
                    if(index===undefined)return null;
                    const rect=canvas.getBoundingClientRect();
                    const x=rect.left+e.gallery_semantic(index,1)+e.gallery_semantic(index,3)/2;
                    const y=rect.top+e.gallery_semantic(index,2)+e.gallery_semantic(index,4)/2;
                    const top=document.querySelector('header').getBoundingClientRect().bottom+8;
                    const bottom=innerHeight-8;
                    if(y<top){window.scrollBy(0,y-top);return null;}
                    if(y>bottom){window.scrollBy(0,y-bottom);return null;}
                    return document.elementFromPoint(x,y)===canvas?
                        [e.gallery_semantic_id(index),x,y,e.gallery_semantic(index,3),e.gallery_semantic(index,4),rect.left,rect.top]:null;
                }'''
                arg = {'name':name,'role':role}
                first = page.evaluate(probe, arg)
                target = page.evaluate(probe, arg)
                if first is None or target != first:
                    page.evaluate('delete window.__cuiClickSample')
                    stable_probe = '''({name,role})=>{
                        const target=(%s)({name,role});
                        if(!target){window.__cuiClickSample=null;return false;}
                        const signature=target.join(':');
                        if(window.__cuiClickSample===signature)return target;
                        window.__cuiClickSample=signature;
                        return false;
                    }''' % probe
                    polling = 50 if page.evaluate('Boolean(window.__cuiHeldFrames)') else 'raf'
                    target = page.wait_for_function(stable_probe, arg=arg, polling=polling).json_value()
                assert target is not None, name
                return target[1:3]
            def click_semantic(name, role=None):
                page.mouse.click(*semantic_point(name, role))
            def open_surface_first_frame(opener, slot, role, footer):
                # Observe immediately after the first host RAF that publishes the
                # open surface, before any later geometry-correction frame.
                page.evaluate('''args=>{
                    const state={sample:null,stopped:false};
                    window.__firstSurfaceState=state;
                    const original=requestAnimationFrame;
                    window.__surfaceRAF=original;
                    window.requestAnimationFrame=callback=>original(time=>{
                        callback(time);
                        if(state.stopped||state.sample||!cuiGallery.exports.gallery_surface_open(args.slot))return;
                        const e=cuiGallery.exports,d=new TextDecoder();
                        const rows=Array.from({length:e.gallery_semantic_count()},(_,i)=>({
                            role:e.gallery_semantic(i,0),name:d.decode(new Uint8Array(
                                e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i))),
                            bounds:[1,2,3,4].map(f=>e.gallery_semantic(i,f)),maximum:e.gallery_semantic(i,21)}));
                        state.sample={panel:rows.find(r=>r.role===args.role),
                            footer:rows.find(r=>r.role===1&&r.name===args.footer),
                            body:rows.find(r=>r.name==='Dialog body')||null};
                    });
                }''', {'slot':slot,'role':role,'footer':footer})
                try:
                    click_semantic(opener)
                    page.wait_for_function('window.__firstSurfaceState.sample!==null')
                    return page.evaluate('window.__firstSurfaceState.sample')
                finally:
                    page.evaluate('window.__firstSurfaceState.stopped=true;requestAnimationFrame=window.__surfaceRAF;delete window.__surfaceRAF;delete window.__firstSurfaceState')
            def dropdown_select(control, value, role=None):
                control_change('dropdown-'+control, value)
                if role is not None:
                    page.wait_for_function('(role)=>Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===role&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Export options")', arg=role)
            def dropdown_check(control):
                control_change('dropdown-'+control, True)
            page.evaluate('location.hash="Settings"')
            page.wait_for_function('cuiGallery.renderedComponent==="Settings"')
            assert page.evaluate('cuiGallery.exports.gallery_settings_stats(1)') == 6
            assert page.evaluate('cuiGallery.exports.gallery_settings_stats(2)') == 2
            assert semantic_index('Email alerts', 2) is not None
            assert semantic_index('Desktop alerts', 3) is not None
            assert semantic_index('Display name', 6) is not None
            assert semantic_index('Refresh minutes', 6) is not None
            click_semantic('Email alerts', 2)
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(3)===0')
            click_semantic('Desktop alerts', 3)
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(4)===1')
            click_semantic('Workspace mode', 1)
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(9)===1')
            assert semantic_index('Focused') is not None
            page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
            assert semantic_index('Focused') is not None, 'Settings popup closed without dismissal'
            canvas.scroll_into_view_if_needed()
            page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
            assert semantic_index('Focused') is not None, 'Settings popup closed after canvas scroll'
            click_semantic('Focused')
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(8)===1&&cuiGallery.exports.gallery_settings_stats(9)===0')
            click_semantic('Advanced', 23)
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(0)===1')
            assert semantic_index('Usage metrics', 2) is not None
            click_semantic('Usage metrics', 2)
            page.wait_for_function('cuiGallery.exports.gallery_settings_stats(5)===1')
            for size in ('1', '2', '3', '5'):
                control_change('design-size', size)
                assert semantic_index('Usage metrics', 2) is not None
            for variant in ('1', '2', '0'):
                control_change('settings-variant', variant)
                assert semantic_index('Usage metrics', 2) is not None
            page.evaluate('location.hash="Carousel"')
            page.wait_for_function('cuiGallery.renderedComponent==="Carousel"')
            assert semantic_index('Next slide', 1) is not None
            assert semantic_index('Build slide') is not None
            click_semantic('Next slide', 1)
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===1&&cuiGallery.exports.gallery_carousel_stats(1)>=1')
            click_semantic('Previous slide', 1)
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===0')
            control_change('carousel-axis', '1')
            click_semantic('Next slide', 1)
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===1')
            control_change('carousel-loop', True)
            click_semantic('Go to slide 4')
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===3&&Math.abs(cuiGallery.exports.gallery_carousel_stats(2)-cuiGallery.exports.gallery_carousel_stats(3))>1')
            click_semantic('Next slide', 1)
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===0')
            click_semantic('Go to slide 4')
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===3')
            page.wait_for_function('Math.abs(cuiGallery.exports.gallery_carousel_stats(2)-cuiGallery.exports.gallery_carousel_stats(3))<0.01', timeout=5000)
            click_semantic('Next slide', 1)
            page.wait_for_function('cuiGallery.exports.gallery_carousel_stats(0)===0')
            page.evaluate('location.hash="Editor"')
            page.wait_for_function('cuiGallery.renderedComponent==="Editor"')
            wait_semantic('C code editor', 6)
            assert 'base model' not in page.locator('#status').inner_text()
            click_semantic('Collapse line 4', 1)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(6)===1')
            wait_semantic('Expand line 4', 1)
            click_semantic('Expand line 4', 1)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(6)===0')
            click_semantic('C code editor', 6)
            page.keyboard.press('Control+Home')
            page.keyboard.press('Control+f')
            wait_semantic('Find', 6)
            page.keyboard.type('cui_')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(3)===8')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(0)>cuiGallery.exports.gallery_editor_stat(1)')
            selected = page.evaluate('cuiGallery.exports.gallery_editor_stat(0)')
            click_semantic('Next', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(0)!==before', arg=selected)
            click_semantic('Find', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('missing_symbol')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(3)===0')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,5)', semantic_index('Next',1)) == 1
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(4)===0')
            click_semantic('C code editor', 6)
            page.keyboard.press('Control+End')
            original_length = page.evaluate('cuiGallery.exports.gallery_editor_stat(2)')
            page.keyboard.type('/')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+1', arg=original_length)
            click_semantic('Undo', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before', arg=original_length)
            click_semantic('Redo', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+1', arg=original_length)
            click_semantic('Show completions', 1)
            wait_semantic('Code completions', 13)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(9)===3')
            page.keyboard.press('ArrowDown')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(8)===1')
            page.keyboard.press('Enter')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+11', arg=original_length)
            assert page.evaluate('cuiGallery.exports.gallery_editor_stat(7)') == 0
            click_semantic('Undo', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+1', arg=original_length)
            click_semantic('Show completions', 1)
            wait_semantic('Code completions', 13)
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(7)===0')
            click_semantic('C code editor', 6)
            page.keyboard.press('Control+Home')
            page.keyboard.press('Control+h')
            wait_semantic('Replace with', 6)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(10)===1')
            click_semantic('Find', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('welcome')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(11)===1&&cuiGallery.exports.gallery_editor_stat(3)===1')
            click_semantic('Match case', 1)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(11)===0&&cuiGallery.exports.gallery_editor_stat(3)===0')
            click_semantic('Match case', 1)
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(11)===1&&cuiGallery.exports.gallery_editor_stat(3)===1')
            click_semantic('Find', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('cui_')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(3)===8')
            click_semantic('Replace with', 6)
            page.keyboard.type('ui_')
            replace_length = page.evaluate('cuiGallery.exports.gallery_editor_stat(2)')
            click_semantic('Replace all', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before-8', arg=replace_length)
            click_semantic('Undo', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before&&cuiGallery.exports.gallery_editor_stat(3)===8', arg=replace_length)
            click_semantic('Find', 6)
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(4)===0')
            click_semantic('C code editor', 6)
            page.keyboard.press('Control+Home')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===1')
            multi_length = page.evaluate('cuiGallery.exports.gallery_editor_stat(2)')
            page.keyboard.press('Control+Alt+ArrowDown')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===2')
            page.keyboard.press('Control+Alt+ArrowDown')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===3')
            page.keyboard.type('Q')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+3', arg=multi_length)
            page.keyboard.press('Control+z')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before&&cuiGallery.exports.gallery_editor_stat(13)===3', arg=multi_length)
            page.keyboard.press('Control+y')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+3&&cuiGallery.exports.gallery_editor_stat(13)===3', arg=multi_length)
            page.keyboard.press('Control+z')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before', arg=multi_length)
            page.keyboard.press('Control+]')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before+6', arg=multi_length)
            page.keyboard.press('Control+z')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before&&cuiGallery.exports.gallery_editor_stat(13)===3', arg=multi_length)
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===1')
            page.keyboard.press('Control+Home')
            rect = canvas.bounding_box()
            view = page.evaluate('[14,15,17].map(f=>cuiGallery.exports.gallery_editor_stat(f))')
            page.keyboard.down('Shift')
            page.keyboard.down('Alt')
            page.mouse.move(rect['x']+view[0]+15, rect['y']+view[1]+view[2]/2)
            page.mouse.down()
            page.mouse.move(rect['x']+view[0]+40, rect['y']+view[1]+view[2]*1.5, steps=4)
            page.mouse.up()
            page.keyboard.up('Alt')
            page.keyboard.up('Shift')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===2&&cuiGallery.exports.gallery_editor_stat(18)>0')
            selected_bytes = page.evaluate('cuiGallery.exports.gallery_editor_stat(18)')
            page.keyboard.type('R')
            page.wait_for_function('(v)=>cuiGallery.exports.gallery_editor_stat(2)===v.before-v.selected+2', arg={'before':multi_length,'selected':selected_bytes})
            page.keyboard.press('Control+z')
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_editor_stat(2)===before&&cuiGallery.exports.gallery_editor_stat(13)===2', arg=multi_length)
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_editor_stat(13)===1')
            page.screenshot(path='/tmp/cui-web-editor.png')
            page.evaluate('location.hash="Badge"')
            page.wait_for_function('cuiGallery.renderedComponent==="Badge"')
            control_change('badge-layout', '1')
            wait_semantic('7', 19)
            wait_semantic('99+', 19)
            wait_semantic('Notification', 19)
            wait_semantic('Status', 19)
            wait_semantic('Quiet', 1)
            wait_semantic('Custom icon', 1)
            wait_semantic('Configured artwork', 19)
            click_semantic('Inbox', 1)
            wait_semantic('8', 19)
            click_semantic('Custom icon', 1)
            wait_semantic('9', 19)
            for size, extent in [('0', 16), ('1', 14), ('2', 18), ('3', 12)]:
                control_change('control-size', size)
                page.wait_for_function('({i,extent})=>Math.abs(cuiGallery.exports.gallery_semantic(i,3)-extent)<0.01',
                                       arg={'i': semantic_index('Status',19), 'extent': extent})
            control_change('control-size', '0')
            page.evaluate('location.hash="VirtualList"')
            page.wait_for_function('cuiGallery.renderedComponent==="VirtualList"')
            wait_semantic('Task 000001', 37)
            def virtual_rows():
                return page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                    .filter(i=>e.gallery_semantic(i,0)===37).map(i=>d.decode(new Uint8Array(
                        e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i))));}''')
            assert 6 <= len(virtual_rows()) <= 8
            virtual_owner = semantic_index('Scrollable content', 9)
            virtual_rect = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', virtual_owner)
            canvas.scroll_into_view_if_needed()
            virtual_canvas = canvas.bounding_box()
            page.mouse.move(virtual_canvas['x']+virtual_rect[0]+80, virtual_canvas['y']+virtual_rect[1]+70)
            page.mouse.wheel(0,240)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,19)>0', arg=virtual_owner)
            assert virtual_rows()[0] != 'Task 000001'
            assert len(virtual_rows()) <= 9
            click_semantic('Vertical scroll', 32)
            page.keyboard.press('End')
            wait_semantic('Task 100000', 37)
            assert len(virtual_rows()) <= 9
            page.keyboard.press('Home')
            wait_semantic('Task 000001', 37)
            page.screenshot(path='/tmp/cui-web-virtual-list.png')
            page.evaluate('location.hash="Dock"')
            page.wait_for_function('cuiGallery.renderedComponent==="Dock"')
            wait_semantic('Panel 1', 8)
            wait_semantic('Panel 2', 8)
            click_semantic('Panel 2', 8)
            wait_semantic('Workspace panel 2', 41)
            click_semantic('Split panel', 1)
            wait_semantic('Panel 3', 8)
            wait_semantic('Workspace panel 3', 41)
            dock_regions = page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                .filter(i=>e.gallery_semantic(i,0)===41).map(i=>[1,2,3,4].map(f=>e.gallery_semantic(i,f)));}''')
            assert len(dock_regions) == 2 and dock_regions[0][0]+dock_regions[0][2] <= dock_regions[1][0]+0.01, dock_regions
            click_semantic('Split panel', 1)
            wait_semantic('Panel 4', 8)
            wait_semantic('Workspace panel 4', 41)
            page.wait_for_function('cuiGallery.exports.gallery_dock_stat(7)===3&&cuiGallery.exports.gallery_dock_stat(8)===1')
            dock_geometry = '''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                .filter(i=>e.gallery_semantic(i,0)===41).map(i=>[1,2,3,4].map(f=>e.gallery_semantic(i,f)));}'''
            before = page.evaluate(dock_geometry)
            assert len(before) == 3 and all(before[i][0]+before[i][2] <= before[i+1][0]+.01 for i in range(2)), before
            handles = page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                .filter(i=>e.gallery_semantic(i,0)===40&&e.gallery_semantic(i,4)>e.gallery_semantic(i,3)).map(i=>[1,2,3,4].map(f=>e.gallery_semantic(i,f))).sort((a,b)=>a[0]-b[0]);}''')
            assert len(handles) == 2, handles
            canvas.scroll_into_view_if_needed()
            dock_canvas = canvas.bounding_box()
            handle = handles[1]
            drag_x, drag_y = dock_canvas['x']+handle[0]+handle[2]/2, dock_canvas['y']+handle[1]+handle[3]/2
            page.mouse.move(drag_x, drag_y)
            page.mouse.down()
            page.mouse.move(drag_x+24, drag_y, steps=6)
            page.mouse.up()
            page.wait_for_function('(before)=>(%s)()[1][2]>before[1][2]+10' % dock_geometry, arg=before)
            after = page.evaluate(dock_geometry)
            assert abs(after[0][2]-before[0][2]) < 2 and after[2][2] < before[2][2]-10, (before,after)
            page.screenshot(path='/tmp/cui-web-dock.png')
            click_semantic('Maximize panel', 1)
            page.wait_for_function('cuiGallery.exports.gallery_dock_stat(6)===1')
            click_semantic('Restore workspace', 1)
            page.wait_for_function('cuiGallery.exports.gallery_dock_stat(6)===0')
            for index, name in enumerate(['Explorer', 'Inspector', 'Terminal']):
                click_semantic('Toggle ' + name, 1)
                page.wait_for_function('(index)=>cuiGallery.exports.gallery_dock_stat(index)===1', arg=index)
                wait_semantic(name, 8)
                wait_semantic('Workspace panel ' + str(index + 10), 41)
                click_semantic('Toggle ' + name, 1)
                page.wait_for_function('(index)=>cuiGallery.exports.gallery_dock_stat(index)===0', arg=index)
            click_semantic('Reset layout', 1)
            wait_semantic('Workspace panel 1', 41)
            assert semantic_index('Panel 3', 8) is None
            canvas.scroll_into_view_if_needed()
            dock_canvas = canvas.bounding_box()
            tab = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Panel 2', 8))
            area = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Dock area', 9))
            page.mouse.move(dock_canvas['x']+tab[0]+tab[2]/2-12, dock_canvas['y']+tab[1]+tab[3]/2)
            page.mouse.down()
            page.mouse.move(dock_canvas['x']+area[0]+area[2]-5, dock_canvas['y']+area[1]+area[3]/2, steps=12)
            page.mouse.up()
            page.wait_for_function('cuiGallery.exports.gallery_dock_panel_region(2)===2&&cuiGallery.exports.gallery_dock_stat(1)===1')
            wait_semantic('Workspace panel 2', 41)
            click_semantic('Reset layout', 1)
            page.wait_for_function('cuiGallery.exports.gallery_dock_panel_region(2)===0&&cuiGallery.exports.gallery_dock_stat(1)===0')
            click_semantic('Panel 2', 8)
            click_semantic('Panel actions', 1)
            wait_semantic('Close panel', 16)
            click_semantic('Close panel', 16)
            page.wait_for_function('cuiGallery.exports.gallery_dock_panel_region(2)===-1')
            click_semantic('Reset layout', 1)
            page.wait_for_function('cuiGallery.exports.gallery_dock_panel_region(2)===0')
            page.evaluate('location.hash="Plot"')
            page.wait_for_function('cuiGallery.renderedComponent==="Plot"')
            wait_semantic('Projected sine wave', 20)
            plot_probe = '''()=>{const e=cuiGallery.exports;const i=Array.from({length:e.gallery_count()},(_,i)=>i)
                .find(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap_pixels(i));
                const data=new Uint8Array(e.memory.buffer,e.gallery_bitmap_pixels(i),e.gallery_bitmap(i,2)*e.gallery_bitmap(i,1));
                let hash=2166136261;for(let p=0;p<data.length;p+=16)hash=Math.imul(hash^data[p],16777619);return hash>>>0;}'''
            initial_plot = page.evaluate(plot_probe)
            click_semantic('Zoom in', 1)
            page.wait_for_function('(before)=>(%s)()!==before' % plot_probe, arg=initial_plot)
            zoomed_plot = page.evaluate(plot_probe)
            click_semantic('Pan left', 1)
            page.wait_for_function('(before)=>(%s)()!==before' % plot_probe, arg=zoomed_plot)
            click_semantic('Reset', 1)
            page.wait_for_function('(initial)=>(%s)()===initial' % plot_probe, arg=initial_plot)
            plot_hashes = {initial_plot}
            for mode in ['1', '2', '3', '4', '5', '6']:
                previous = page.evaluate(plot_probe)
                control_change('plot-mode', mode)
                page.wait_for_function('(previous)=>(%s)()!==previous' % plot_probe, arg=previous)
                painted = page.evaluate(plot_probe)
                assert painted not in plot_hashes, f'Plot mode {mode} reused another shape'
                plot_hashes.add(painted)
            assert len(plot_hashes) == 7
            control_change('plot-mode', '0')
            page.wait_for_function('(initial)=>(%s)()===initial' % plot_probe, arg=initial_plot)
            page.screenshot(path='/tmp/cui-web-plot.png')
            page.evaluate('location.hash="Command"')
            page.wait_for_function('cuiGallery.renderedComponent==="Command"')
            assert semantic_index('Command palette', 6) is not None
            assert semantic_index('Open file', 14) is not None
            assert semantic_index('Disabled action', 14) is not None
            assert page.evaluate('cuiGallery.exports.gallery_command_palette_stats(1)') == 5
            click_semantic('Command palette', 6)
            page.keyboard.type('path')
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===4&&cuiGallery.exports.gallery_command_palette_stats(1)===1')
            assert semantic_index('Copy path', 14) is not None
            assert semantic_index('Open file', 14) is None
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===0&&cuiGallery.exports.gallery_command_palette_stats(1)===5')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===14&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Open file")')
            click_semantic('Open file', 14)
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(2)===1&&cuiGallery.exports.gallery_command_palette_stats(3)===1')
            click_semantic('Disabled action', 14)
            assert page.evaluate('cuiGallery.exports.gallery_command_palette_stats(2)') == 1
            click_semantic('Command palette', 6)
            page.keyboard.press('ArrowDown')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(2)===2')
            assert page.evaluate('cuiGallery.exports.gallery_command_palette_stats(3)') == 1
            assert page.evaluate('cuiGallery.exports.gallery_command_palette_stats(7)') == 1
            control_change('command-loading', True)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,14)===1)')
            control_change('command-loading', False)
            control_change('command-modal', True)
            click_semantic('Open command palette', 1)
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(8)===1')
            assert semantic_index('Command palette', 6) is not None
            page.keyboard.type('save')
            page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===4&&cuiGallery.exports.gallery_command_palette_stats(1)===1')
            command_frame = page.evaluate('cuiGallery.frame')
            page.keyboard.press('Escape')
            page.wait_for_function('(before)=>cuiGallery.frame>before&&cuiGallery.exports.gallery_command_palette_stats(5)===0&&cuiGallery.exports.gallery_command_palette_stats(8)===1', arg=command_frame)
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===6&&cuiGallery.exports.gallery_semantic(i,7)===1&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Command palette")')
            command_frame = page.evaluate('cuiGallery.frame')
            page.keyboard.press('Escape')
            page.wait_for_function('(before)=>cuiGallery.frame>before&&cuiGallery.exports.gallery_command_palette_stats(8)===0&&cuiGallery.exports.gallery_command_palette_stats(4)>=1', arg=command_frame)
            page.evaluate('location.hash="Root View"')
            page.wait_for_function('cuiGallery.renderedComponent==="Root View"')
            assert page.evaluate('cuiGallery.exports.gallery_root_stats(0)') == 1
            assert all(page.evaluate('(field)=>cuiGallery.exports.gallery_root_stats(field)', field) > 0 for field in (1,2,3,4))
            app_button = semantic_index('Open root dialog', 1)
            overlay = semantic_index('Root plugin overlay', 9)
            assert app_button is not None and overlay is not None
            assert page.evaluate('([app,overlay])=>cuiGallery.exports.gallery_semantic(overlay,1)>cuiGallery.exports.gallery_semantic(app,1)+200', [app_button,overlay])
            click_semantic('Notify workspace', 1)
            page.wait_for_function('cuiGallery.exports.gallery_root_stats(7)===1')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===9&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Notifications")')
            click_semantic('Open root dialog', 1)
            page.wait_for_function('cuiGallery.exports.gallery_root_stats(8)===1')
            assert semantic_index('Enable plugin option', 2) is not None
            click_semantic('Enable plugin option', 2)
            click_semantic('Apply root dialog', 1)
            page.wait_for_function('cuiGallery.exports.gallery_root_stats(8)===0')
            click_semantic('Open root sheet', 1)
            page.wait_for_function('cuiGallery.exports.gallery_root_stats(9)===1')
            assert semantic_index('Close root sheet', 1) is not None
            click_semantic('Close root sheet', 1)
            page.wait_for_function('cuiGallery.exports.gallery_root_stats(9)===0')
            control_change('disabled', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,5)', semantic_index('Open root dialog', 1)) == 1
            click_semantic('Open root dialog', 1)
            assert page.evaluate('cuiGallery.exports.gallery_root_stats(8)') == 0
            control_change('disabled', False)
            page.evaluate('location.hash="TextView"')
            page.wait_for_function('cuiGallery.renderedComponent==="TextView"')
            # Fenced code must be visible in the initial viewport, not just parsed below it.
            page.wait_for_function("()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===2&&e.gallery_command(i,24)===1&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))).includes('cui_text_view'))}")
            code_bounds = page.evaluate("()=>{const e=cuiGallery.exports;const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))).includes('cui_text_view'));return [e.gallery_command(i,2),e.gallery_command(i,4)]}")
            assert code_bounds[0] >= 0 and sum(code_bounds) < 320, code_bounds

            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(5)') == 0
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(0)') > 100
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(1)') >= 7
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(7)') == 1
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===2&&cuiGallery.exports.gallery_command(i,22)===3)')
            assert semantic_index('CUI guide', 36) is not None
            click_semantic('CUI guide', 36)
            page.wait_for_function('cuiGallery.exports.gallery_text_view_stats(4)===1')
            text_view_group = page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,0)===9&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i))).startsWith("Project notes"))')
            assert text_view_group is not None
            page.evaluate('(index)=>cuiGallery.exports.gallery_focus(index)', text_view_group)
            canvas.focus()
            page.keyboard.press('Control+a')
            page.wait_for_function('cuiGallery.exports.gallery_text_view_stats(2)===cuiGallery.exports.gallery_text_view_stats(0)&&cuiGallery.exports.gallery_text_view_stats(3)===0')
            heading = page.evaluate("()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='Project notes');}")
            assert heading is not None
            heading_bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_command(i,f+1))', heading)
            canvas.scroll_into_view_if_needed()
            rectangle = canvas.bounding_box()
            for clicks, end in ((2, 7), (3, 13)):
                page.mouse.click(rectangle['x']+heading_bounds[0]+2, rectangle['y']+heading_bounds[1]+heading_bounds[3]/2, click_count=clicks)
                page.wait_for_function('end=>cuiGallery.exports.gallery_text_view_stats(3)===0&&cuiGallery.exports.gallery_text_view_stats(2)===end', arg=end)
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(4)') == 1
            control_change('text-view-format', '1')
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(5)') == 0
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(1)') >= 3
            control_change('text-view-format', '2')
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(5)') == 0
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(7)') == 0
            control_change('text-view-format', '0')
            control_change('text-view-scroll', True)
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(5)') == 0
            control_change('text-view-fade', True)
            text_before = page.evaluate('cuiGallery.exports.gallery_text_view_stats(0)')
            click_semantic('Append update', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_text_view_stats(0)>before', arg=text_before)
            assert page.evaluate('cuiGallery.exports.gallery_text_view_stats(5)') == 0
            control_change('text-view-scroll', False)
            page.evaluate('location.hash="Chart"')
            page.wait_for_function('cuiGallery.renderedComponent==="Chart"')
            assert semantic_index('Project activity chart', 20) is not None
            assert page.evaluate('cuiGallery.exports.gallery_chart_stats(0)') == 0
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===5&&cuiGallery.exports.gallery_bitmap_pixels(i)>0)')
            page.screenshot(path='/tmp/cui-web-chart-line.png')
            chart_signatures = []
            for kind in range(7):
                control_change('chart-kind', str(kind))
                assert page.evaluate('cuiGallery.exports.gallery_chart_stats(0)') == 0
                chart_signatures.append(page.evaluate('()=>{const data=document.querySelector("canvas").getContext("2d").getImageData(24,24,Math.min(600,document.querySelector("canvas").clientWidth-48),280).data;let hash=2166136261;for(let i=0;i<data.length;i+=32){hash=Math.imul(hash^data[i],16777619);}return hash>>>0;}'))
            assert len(set(chart_signatures)) == 7, chart_signatures
            control_change('chart-kind', '2')
            control_change('chart-labels', True)
            assert page.evaluate('cuiGallery.exports.gallery_chart_stats(0)') == 0
            page.screenshot(path='/tmp/cui-web-chart-bar.png')
            chart_bounds = page.evaluate('(index)=>Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(index,i+1))', semantic_index('Project activity chart', 20))
            chart_canvas = canvas.bounding_box()
            page.mouse.move(chart_canvas['x']+chart_bounds[0]+chart_bounds[2]/12, chart_canvas['y']+chart_bounds[1]+chart_bounds[3]*.8)
            page.wait_for_function('cuiGallery.exports.gallery_chart_stats(1)<6')
            control_change('chart-kind', '0')
            control_change('chart-curve', '2')
            control_change('chart-dots', True)
            assert page.evaluate('cuiGallery.exports.gallery_chart_stats(0)') == 0
            page.evaluate('location.hash="Progress"')
            page.wait_for_function('cuiGallery.renderedComponent==="Progress"')
            control_change('progress-mode', '1')
            progress_probe = '''()=>{const e=cuiGallery.exports;
                const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>
                    e.gallery_command(i,0)===0&&e.gallery_command(i,3)>0&&e.gallery_command(i,3)<300&&e.gallery_command(i,4)===8);
                return i===undefined?null:e.gallery_command(i,1);}'''
            page.wait_for_function('(%s)()!==null' % progress_probe)
            progress_x = page.evaluate(progress_probe)
            assert progress_x is not None
            page.wait_for_function('''(before)=>{const probe=(%s);return Math.abs(probe()-before)>5;}''' % progress_probe, arg=progress_x)
            progress_frame = page.evaluate('cuiGallery.frame')
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('(before)=>cuiGallery.frame>before&&cuiGallery.renderedReducedMotion===true', arg=progress_frame)
            progress_x = page.evaluate(progress_probe)
            assert page.locator('#accessible [role=progressbar][aria-busy=true]').count() == 1
            page.wait_for_timeout(150)
            assert page.evaluate(progress_probe) == progress_x
            control_change('progress-mode', '0')
            assert page.locator('#accessible [role=progressbar][aria-busy=true]').count() == 0
            page.emulate_media(reduced_motion='no-preference')
            control_change('progress-shape', '1')
            for size, diameter in [('0',32),('1',24),('2',40),('3',20)]:
                control_change('control-size', size)
                circle = page.evaluate('''diameter=>{const e=cuiGallery.exports;
                    const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>
                        e.gallery_command(i,0)===5&&e.gallery_command(i,3)===diameter);
                    if(i===undefined)return null;
                    const w=e.gallery_bitmap(i,0),stride=e.gallery_bitmap(i,2);
                    const pixels=new Uint8Array(e.memory.buffer,e.gallery_bitmap_pixels(i),stride*w);
                    return {w,center:pixels[Math.floor(w/2)*stride+Math.floor(w/2)*4+3],
                        painted:Array.from(pixels).filter((v,j)=>j%4===3&&v>0).length};
                }''', diameter)
                assert circle and circle['w']==diameter*2 and circle['center']==0 and circle['painted']>0
            control_change('control-size','0')
            control_change('progress-shape', '2')
            assert page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>
                e.gallery_command(i,0)===5&&e.gallery_command(i,3)===64);}''')
            assert page.locator('#accessible [role=progressbar]').count()==1
            control_change('control-size','0')
            control_change('progress-shape','0')
            page.evaluate('location.hash="Speech"')
            page.wait_for_function('cuiGallery.renderedComponent==="Speech"')
            assert semantic_index('Start dictation', 1) is not None
            assert semantic_index('Emit interim', 1) is not None
            click_semantic('Start dictation', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===2&&cuiGallery.exports.gallery_speech_stats(3)===1')
            click_semantic('Emit interim', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(4)===1&&cuiGallery.exports.gallery_speech_stats(1)===11')
            speech_commands_before_audio = page.evaluate('cuiGallery.exports.gallery_count()')
            click_semantic('Emit PCM', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(2)===1&&cuiGallery.exports.gallery_speech_stats(8)===1280')
            for _ in range(7):
                click_semantic('Emit PCM', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(2)===8&&cuiGallery.exports.gallery_speech_stats(8)===10240')
            assert page.evaluate('cuiGallery.exports.gallery_count()') > speech_commands_before_audio
            page.screenshot(path='/tmp/cui-web-speech-recording.png')
            speech_frame = page.evaluate('cuiGallery.frame')
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('(before)=>cuiGallery.frame>before&&cuiGallery.renderedReducedMotion===true', arg=speech_frame)
            waveform_bounds = page.evaluate('()=>Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_command(i,0)===0).map(i=>Array.from({length:4},(_,field)=>cuiGallery.exports.gallery_command(i,field+1)))')
            speech_frame = page.evaluate('cuiGallery.frame')
            speech_canvas = canvas.bounding_box()
            page.mouse.move(speech_canvas['x']+5, speech_canvas['y']+350)
            page.wait_for_function('(before)=>cuiGallery.frame>before', arg=speech_frame)
            assert page.evaluate('()=>Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_command(i,0)===0).map(i=>Array.from({length:4},(_,field)=>cuiGallery.exports.gallery_command(i,field+1)))') == waveform_bounds
            page.emulate_media(reduced_motion='no-preference')
            click_semantic('Emit phrase', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(1)===14')
            assert page.evaluate('new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_speech_text(),14))') == 'Meeting notes '
            click_semantic('Stop dictation', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===3&&cuiGallery.exports.gallery_speech_stats(9)===1&&cuiGallery.exports.gallery_speech_stats(11)===1')
            click_semantic('Deliver final', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===0&&cuiGallery.exports.gallery_speech_stats(5)===1&&cuiGallery.exports.gallery_speech_stats(10)===1')
            assert page.evaluate('cuiGallery.exports.gallery_speech_stats(1)') == 14
            wait_semantic('Start dictation', 1)
            click_semantic('Start dictation', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===2')
            click_semantic('Cancel session', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===0&&cuiGallery.exports.gallery_speech_stats(6)===1&&cuiGallery.exports.gallery_speech_stats(1)===0')
            wait_semantic('Start dictation', 1)
            click_semantic('Start dictation', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===2')
            click_semantic('Report error', 1)
            page.wait_for_function('cuiGallery.exports.gallery_speech_stats(0)===0&&cuiGallery.exports.gallery_speech_stats(7)===1&&cuiGallery.exports.gallery_speech_stats(12)===4')
            speech_heights = []
            for size in range(1, 6):
                control_change('design-size', str(size))
                speech_heights.append(page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,4)', semantic_index('Start dictation', 1)))
            assert speech_heights == [20, 24, 32, 32, 40], speech_heights
            control_change('speech-unavailable', True)
            assert semantic_index('Speech unavailable', 1) is not None
            assert page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,5)', semantic_index('Speech unavailable', 1)) == 1
            control_change('speech-unavailable', False)
            page.evaluate('location.hash="Sidebar"')
            page.wait_for_function('cuiGallery.renderedComponent==="Sidebar"')
            assert semantic_index('Workspace sidebar', 9) is not None
            assert semantic_index('Overview', 23) is not None
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===5)')
            page.screenshot(path='/tmp/cui-web-sidebar-expanded.png')
            click_semantic('Files', 23)
            page.wait_for_function('cuiGallery.exports.gallery_sidebar_stats(3)===1&&cuiGallery.exports.gallery_sidebar_stats(4)===1')
            click_semantic('Toggle sidebar', 1)
            page.wait_for_function('cuiGallery.exports.gallery_sidebar_stats(0)===1&&Math.abs(cuiGallery.exports.gallery_sidebar_stats(1)-48)<.2')
            assert page.locator('#sidebar-collapsed').is_checked()
            page.screenshot(path='/tmp/cui-web-sidebar-collapsed.png')
            control_change('sidebar-mode', '1')
            page.wait_for_function('cuiGallery.exports.gallery_sidebar_stats(1)===0&&cuiGallery.exports.gallery_sidebar_stats(5)===0')
            control_change('sidebar-mode', '2')
            page.wait_for_function('cuiGallery.exports.gallery_sidebar_stats(1)===250&&cuiGallery.exports.gallery_sidebar_stats(5)===1')
            control_change('sidebar-collapsed', False)
            control_change('sidebar-mode', '0')
            control_change('sidebar-side', '1')
            right_x = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('Workspace sidebar', 9))
            assert right_x > 300, right_x
            control_change('sidebar-side', '0')
            viewport = semantic_index('Scrollable content', 9)
            bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', viewport)
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+bounds[0]+bounds[2]/2,rect['y']+bounds[1]+bounds[3]/2)
            sidebar_scroll_before = page.evaluate('cuiGallery.exports.gallery_sidebar_stats(2)')
            files_before = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,2)', semantic_index('Files', 23))
            page.evaluate('delete window.__sidebarWheelPixels;document.querySelector("canvas").addEventListener("wheel",e=>window.__sidebarWheelPixels=e.deltaY,{once:true})')
            page.mouse.wheel(0,17.5)
            page.wait_for_function('(before)=>window.__sidebarWheelPixels!==undefined&&Math.abs(cuiGallery.exports.gallery_sidebar_stats(2)-before-__sidebarWheelPixels)<.1', arg=sidebar_scroll_before)
            sidebar_delta = page.evaluate('__sidebarWheelPixels')
            files_after = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,2)', semantic_index('Files', 23))
            assert abs(files_after-files_before+sidebar_delta) < .1, (files_before, files_after, sidebar_delta)
            page.mouse.wheel(0,240)
            page.wait_for_function('cuiGallery.exports.gallery_sidebar_stats(2)>0')
            page.evaluate('location.hash="Textarea"')
            page.wait_for_function('cuiGallery.renderedComponent==="Textarea"')
            assert page.locator('#accessible [role=textbox][aria-label="Project notes"][aria-multiline=true]').count() == 1
            page.screenshot(path='/tmp/cui-web-textarea.png')
            length = page.evaluate('cuiGallery.exports.gallery_textarea_stats(0)')
            click_semantic('Project notes', 6)
            page.keyboard.press('Control+End')
            page.keyboard.press('Enter')
            page.keyboard.type('more')
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length+5', arg=length)
            assert page.evaluate('()=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_textarea_text(),cuiGallery.exports.gallery_textarea_stats(0))).endsWith(String.fromCharCode(10)+"more")')
            page.keyboard.press('Home')
            page.keyboard.press('Tab')
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length+7', arg=length)
            indented = page.evaluate('()=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_textarea_text(),cuiGallery.exports.gallery_textarea_stats(0)))')
            assert indented.endswith('\n  more'), indented
            page.keyboard.press('Control+z')
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length+5', arg=length)
            page.keyboard.press('Control+Shift+z')
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length+7', arg=length)
            page.keyboard.press('Shift+Tab')
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length+5', arg=length)
            assert page.evaluate('()=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_textarea_text(),cuiGallery.exports.gallery_textarea_stats(0))).endsWith(String.fromCharCode(10)+"more")')
            assert page.locator('canvas').evaluate('(node)=>document.activeElement===node||document.activeElement.id==="cui-ime-input"')
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===6&&cuiGallery.exports.gallery_semantic(i,7))')
            control_change('textarea-readonly', True)
            page.keyboard.type('X')
            assert page.evaluate('cuiGallery.exports.gallery_textarea_stats(0)') == length+5
            control_change('textarea-readonly', False)
            control_change('textarea-rows', '1')
            normal_height = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Project notes', 6))
            control_change('textarea-grow', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Project notes', 6)) > normal_height
            wrapped = page.evaluate('cuiGallery.exports.gallery_textarea_stats(1)')
            control_change('textarea-nowrap', True)
            assert page.evaluate('cuiGallery.exports.gallery_textarea_stats(1)') < wrapped
            heights = []
            for size in (3,1,0,2):
                control_change('control-size', size)
                heights.append(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Project notes', 6)))
            assert heights[-1] > heights[0], heights
            # Repeated Down must leave the last rows visible, then Home restores the first.
            textarea_original = page.evaluate('()=>{const e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_textarea_text(),e.gallery_textarea_stats(0)));}')
            control_change('textarea-grow', False)
            control_change('textarea-rows', '2')
            control_change('control-size', '1')
            click_semantic('Project notes', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('\n'.join(f'Row {i:02d}' for i in range(1,11)))
            page.wait_for_function('cuiGallery.exports.gallery_textarea_stats(1)===10')
            page.keyboard.press('Control+Home')
            page.wait_for_function('cuiGallery.exports.gallery_textarea_stats(2)===0&&cuiGallery.exports.gallery_textarea_stats(4)===0')
            for _ in range(20):
                page.keyboard.press('ArrowDown')
            page.wait_for_function('cuiGallery.exports.gallery_textarea_stats(2)===63')
            textarea_bottom = page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                const row=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&
                    d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='Row 10');
                const box=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,0)===6&&
                    d.decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==='Project notes');
                return [e.gallery_command(row,2),e.gallery_command(row,4),e.gallery_semantic(box,2),e.gallery_semantic(box,4)];}''')
            assert textarea_bottom[0]>=textarea_bottom[2] and textarea_bottom[0]+textarea_bottom[1]<=textarea_bottom[2]+textarea_bottom[3], textarea_bottom
            page.screenshot(path='/tmp/cui-web-textarea-down.png')
            page.keyboard.press('Control+Home')
            page.wait_for_function('cuiGallery.exports.gallery_textarea_stats(4)===0')
            page.keyboard.press('Control+a')
            page.keyboard.type(textarea_original)
            page.wait_for_function('(length)=>cuiGallery.exports.gallery_textarea_stats(0)===length', arg=len(textarea_original.encode()))
            character_flags = page.evaluate('''() => {
                const e=cuiGallery.exports, canvas=document.querySelector('canvas');
                const result=[];
                for(const modifier of ['ctrlKey','metaKey','altKey'])for(const key of ['z','a','v']){
                    const event=new KeyboardEvent('keydown',{key,[modifier]:true,bubbles:false});
                    canvas.dispatchEvent(event);
                    result.push(e.gallery_key_stats(5));
                }
                const plain=new KeyboardEvent('keydown',{key:'q',bubbles:false});
                canvas.dispatchEvent(plain);
                result.push(e.gallery_key_stats(5));
                return result;
            }''')
            assert character_flags == [0]*9+[1], character_flags
            for name, accessible_name in (('Input','Display name'),('NumberInput','Quantity')):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>cuiGallery.renderedComponent===name', arg=name)
                assert page.locator('#control-size').is_visible() or page.locator('#design-size').is_visible(), name
                measured=[]
                for size, height in ((3,20),(1,24),(0,32),(2,40)):
                    control_change('control-size', size)
                    index=semantic_index(accessible_name)
                    assert index is not None, (name,size)
                    actual=page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,4)', index)
                    assert abs(actual-(height if name=='Input' else height-2))<0.4, (name,size,actual,height)
                    measured.append(actual)
                assert measured==sorted(measured), (name,measured)
                if name=='Input':
                    painted=page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from({length:e.gallery_count()},(_,i)=>d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))));}''')
                    assert 'Display name' not in painted, 'Semantic Input label must not paint as another row'
                    assert page.locator('#accessible [role=textbox][aria-label="Display name"]').count()==1
                else:
                    assert page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>e.gallery_command(i,0)).filter(type=>type===5).length;}''')>=2, 'Number step icons must be actual SVG bitmaps'
                    before_value=page.evaluate('cuiGallery.exports.gallery_semantic(0,8)')
                    click_semantic('Increment')
                    page.wait_for_function('(value)=>cuiGallery.exports.gallery_semantic(0,8)===value+1', arg=before_value)
                    click_semantic('Decrement')
                    page.wait_for_function('(value)=>cuiGallery.exports.gallery_semantic(0,8)===value', arg=before_value)
                    page.screenshot(path='/tmp/cui-web-number-input-sizes.png')
            for name in ('Checkbox','Radio','Switch','Toggle','Form','Input Group','OtpInput','Tag','Attachment'):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>cuiGallery.renderedComponent===name', arg=name)
                assert page.locator('#control-size').is_visible() or page.locator('#design-size').is_visible(), name
                layouts = []
                for size in (3,1,0,2):
                    control_change('control-size', size)
                    layouts.append(page.evaluate('''()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).slice(0,40).map(i=>[0,1,2,3,4,11].map(f=>e.gallery_command(i,f)));}'''))
                assert layouts[0] != layouts[-1], name
                if name in ('Checkbox','Radio'):
                    control_change('control-size', '0')
                    for theme in ('0','1'):
                        control_change('theme', theme)
                        page.screenshot(path=f'/tmp/cui-web-{name.lower()}-{"light" if theme == "0" else "dark"}.png')
            for name, trigger, option in (('Select','Delivery','Standard'),):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>cuiGallery.renderedComponent===name', arg=name)
                heights=[]
                for size in (3,2):
                    control_change('control-size', size)
                    click_semantic(trigger)
                    page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
                    item=semantic_index(option)
                    assert item is not None, (name,size)
                    heights.append(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', item))
                    page.keyboard.press('Escape')
                    page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
                assert heights[1] > heights[0], (name,heights)
            page.evaluate('location.hash="DescriptionList"')
            page.wait_for_function('cuiGallery.renderedComponent==="DescriptionList"')
            owner = semantic_index('Owner', 7)
            team = semantic_index('Team', 7)
            assert owner is not None and team is not None
            owner_y = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,2)', owner)
            assert abs(owner_y-page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,2)', team)) < 1
            control_change('description-columns', '1')
            page.wait_for_function('()=>{const e=cuiGallery.exports,items=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).filter(i=>e.gallery_semantic(i,0)===7);return items.length===8&&e.gallery_semantic(items[2],2)>e.gallery_semantic(items[0],2);}')
            control_change('description-vertical', True)
            page.wait_for_function('()=>{const e=cuiGallery.exports,items=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).filter(i=>e.gallery_semantic(i,0)===7);return e.gallery_semantic(items[1],2)>e.gallery_semantic(items[0],2);}')
            base_height = page.evaluate('cuiGallery.exports.gallery_semantic(0,4)')
            control_change('design-size', '5')
            assert page.evaluate('cuiGallery.exports.gallery_semantic(0,4)') > base_height
            control_change('description-plain', True)
            assert page.evaluate('cuiGallery.exports.gallery_semantic(0,4)') > 0
            page.evaluate('location.hash="StatusBar"')
            page.wait_for_function('cuiGallery.renderedComponent==="StatusBar"')
            assert all(semantic_index(name, 7) is not None for name in ('main', 'gallery.c', 'Ln 42, Col 8'))
            center = semantic_index('gallery.c', 7)
            middle_x = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', center)
            control_change('status-right', False)
            assert semantic_index('Ln 42, Col 8', 7) is None
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('gallery.c', 7)) > middle_x
            control_change('status-custom', True)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,9)===8)')
            page.evaluate('location.hash="Resizable"')
            page.wait_for_function('cuiGallery.renderedComponent==="Resizable"')
            separator = page.locator('#accessible [role=separator][aria-label="Resize panels"]')
            assert separator.get_attribute('aria-orientation') == 'vertical'
            assert float(separator.get_attribute('aria-valuenow')) >= 80
            initial_panel = page.evaluate('cuiGallery.exports.gallery_resizable_size(0)')
            explorer_bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Explorer panel', 9))
            editor_bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Editor panel', 9))
            assert abs(explorer_bounds[2]-initial_panel) < 1
            click_semantic('layout.c', 1)
            page.wait_for_function('''()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from(
                {length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===2&&d.decode(new Uint8Array(
                    e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='cui_begin_box(ui, panel_id,');}''')
            click_semantic('Resize panels', 40)
            page.keyboard.press('ArrowRight')
            page.wait_for_function('(size)=>cuiGallery.exports.gallery_resizable_size(0)>size', arg=initial_panel)
            keyboard_panel = page.evaluate('cuiGallery.exports.gallery_resizable_size(0)')
            handle = semantic_index('Resize panels', 40)
            handle_bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', handle)
            canvas_bounds = canvas.bounding_box()
            handle_x = canvas_bounds['x']+handle_bounds[0]+handle_bounds[2]/2
            handle_y = canvas_bounds['y']+handle_bounds[1]+handle_bounds[3]/2
            page.mouse.move(handle_x, handle_y)
            page.mouse.down()
            page.mouse.move(handle_x+24, handle_y, steps=4)
            page.mouse.up()
            page.wait_for_function('(size)=>cuiGallery.exports.gallery_resizable_size(0)>size+15', arg=keyboard_panel)
            resized_explorer = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Explorer panel', 9))
            resized_editor = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Editor panel', 9))
            assert abs(resized_explorer[2]-page.evaluate('cuiGallery.exports.gallery_resizable_size(0)')) < 1
            assert resized_explorer[2] > explorer_bounds[2]+15
            assert abs(resized_editor[0]-editor_bounds[0]-resized_explorer[2]+explorer_bounds[2]) < 1
            control_change('resizable-disabled', True)
            locked_panel = page.evaluate('cuiGallery.exports.gallery_resizable_size(0)')
            page.keyboard.press('ArrowRight')
            assert page.evaluate('cuiGallery.exports.gallery_resizable_size(0)') == locked_panel
            control_change('resizable-disabled', False)
            control_change('resizable-vertical', True)
            assert separator.get_attribute('aria-orientation') == 'horizontal'
            assert abs(sum(page.evaluate('[0,1].map(i=>cuiGallery.exports.gallery_resizable_size(i))'))-210) < 1
            page.evaluate('location.hash="Icon"')
            page.wait_for_function('cuiGallery.renderedComponent==="Icon"')
            def icon_bitmap():
                return page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_command(i,0)===5)')
            bitmap = icon_bitmap()
            assert bitmap is not None
            assert page.evaluate('cuiGallery.exports.gallery_icon_stats(3)') == 0
            first_parse = page.evaluate('cuiGallery.exports.gallery_icon_stats(0)')
            control_change('icon-choice', '1')
            assert page.evaluate('cuiGallery.exports.gallery_icon_stats(0)') == first_parse+1
            assert icon_bitmap() is not None
            control_change('design-size', '7')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,3)', icon_bitmap()) >= 24
            control_change('icon-color', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_bitmap(i,9)', icon_bitmap()) == 1
            tinted = page.evaluate('(i)=>[10,11,12,13].map(f=>cuiGallery.exports.gallery_bitmap(i,f))', icon_bitmap())
            assert tinted[3] == 255 and tinted[:3] != [0, 0, 0]
            control_change('icon-rotate', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,3)', icon_bitmap()) > 24
            assert page.locator('#accessible [role=img]').count() == 0
            control_change('icon-rotate', False)
            control_change('icon-color', False)
            scaled_width = page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,3)', icon_bitmap())
            control_change('icon-layout', '4')
            assert page.locator('#design-size').is_hidden()
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,3)', icon_bitmap()) == 28
            assert page.evaluate('''(i)=>{
                const e=cuiGallery.exports;
                const label=Array.from({length:e.gallery_count()},(_,j)=>j)
                    .find(j=>e.gallery_command(j,0)===2&&e.gallery_command(j,11)===28);
                return [5,6,7,8].every((f)=>e.gallery_command(label,f)===e.gallery_bitmap(i,f+5));
            }''', icon_bitmap())
            scoped_code = page.locator('#snippet').inner_text()
            assert 'cui_set_text_defaults' in scoped_code
            page.locator('#copy-snippet').click()
            page.wait_for_function("document.querySelector('#copy-snippet').textContent==='Copied'")
            assert page.evaluate('navigator.clipboard.readText()') == scoped_code
            control_change('icon-layout', '0')
            assert not page.locator('#design-size').is_hidden()
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,3)', icon_bitmap()) == scaled_width
            page.evaluate('location.hash="Toolbar"')
            page.wait_for_function('cuiGallery.renderedComponent==="Toolbar"')
            toolbar = page.locator('#accessible [role=toolbar][aria-label="Editing toolbar"]')
            assert toolbar.get_attribute('aria-orientation') == 'horizontal'
            assert page.locator('#accessible [role=group][aria-label="Formatting"]').count() == 1
            assert all(semantic_index(name, 1) is not None for name in ('Save', 'Undo', 'Bold', 'Italic'))
            bar = semantic_index('Editing toolbar', 39)
            assert abs(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', bar)-40) < 1
            saved = page.evaluate('cuiGallery.exports.gallery_toolbar_activations(0)')
            click_semantic('Save', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_toolbar_activations(0)===n+1', arg=saved)
            page.keyboard.press('ArrowRight')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('Undo', 1))
            control_change('toolbar-input', False)
            assert semantic_index('Find', 6) is None
            click_semantic('Italic', 1)
            page.keyboard.press('ArrowRight')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('Save', 1))
            control_change('toolbar-grouped', False)
            assert page.locator('#accessible [role=group][aria-label="Formatting"]').count() == 0
            assert semantic_index('Bold', 1) is not None
            control_change('design-size', '2')
            assert abs(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Editing toolbar', 39))-28) < 1
            control_change('design-size', '1')
            assert abs(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Editing toolbar', 39))-24) < 1
            control_change('design-size', '5')
            assert abs(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Editing toolbar', 39))-52) < 1
            control_change('design-size', '3')
            control_change('toolbar-input', True)
            click_semantic('Find', 6)
            page.keyboard.press('Home')
            page.wait_for_function('cuiGallery.exports.gallery_toolbar_cursor()===0')
            page.keyboard.press('ArrowRight')
            page.wait_for_function('cuiGallery.exports.gallery_toolbar_cursor()===1')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', semantic_index('Find', 6)) == 1
            control_change('disabled', True)
            assert page.locator('#accessible [role=button][aria-label="Save"]').is_disabled()
            control_change('disabled', False)
            page.evaluate('location.hash="TitleBar"')
            page.wait_for_function('cuiGallery.renderedComponent==="TitleBar"')
            title = semantic_index('Window title bar', 9)
            assert title is not None
            assert abs(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', title)-34) < 1
            assert page.locator('#accessible [role=button]').count() == 0
            gradient = page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_command(i,0)===5&&cuiGallery.exports.gallery_bitmap(i,1)===34)')
            assert gradient is not None
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_bitmap(i,0)', gradient) == 1
            control_change('title-decoration', '2')
            assert all(semantic_index(name, 1) is not None for name in ('Minimize window', 'Maximize window', 'Close window'))
            click_semantic('Minimize window', 1)
            page.wait_for_function('cuiGallery.exports.gallery_title_action(1)===1')
            click_semantic('Maximize window', 1)
            page.wait_for_function('cuiGallery.exports.gallery_title_action(2)===1&&cuiGallery.exports.gallery_title_action(8)===1')
            page.wait_for_function('document.querySelector(`#accessible [role=button][aria-label="Restore window"]`)!==null')
            click_semantic('Restore window', 1)
            page.wait_for_function('cuiGallery.exports.gallery_title_action(3)===1&&cuiGallery.exports.gallery_title_action(8)===0')
            close_actions = page.evaluate('cuiGallery.exports.gallery_title_action(4)')
            control_change('title-close', True)
            click_semantic('Close window', 1)
            page.wait_for_function('cuiGallery.exports.gallery_title_action(7)===1')
            assert page.evaluate('cuiGallery.exports.gallery_title_action(4)') == close_actions
            canvas.scroll_into_view_if_needed()
            page.evaluate('y=>{const rect=document.querySelector("canvas").getBoundingClientRect(),header=document.querySelector("header").getBoundingClientRect(),target=rect.top+y;if(target<header.bottom+8)window.scrollBy(0,target-header.bottom-8);}', 41)
            title_rect = canvas.bounding_box()
            blank_x, blank_y = title_rect['x']+350, title_rect['y']+41
            assert page.evaluate('({x,y})=>document.elementFromPoint(x,y)===document.querySelector("canvas")', {'x':blank_x,'y':blank_y})
            moves = page.evaluate('cuiGallery.exports.gallery_title_action(0)')
            page.mouse.move(blank_x, blank_y)
            page.mouse.down()
            page.mouse.move(blank_x+20, blank_y, steps=3)
            page.mouse.up()
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(0)===n+1', arg=moves)
            menus = page.evaluate('cuiGallery.exports.gallery_title_action(5)')
            page.mouse.click(blank_x, blank_y, button='right')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(5)===n+1', arg=menus)
            doubles = page.evaluate('cuiGallery.exports.gallery_title_action(6)')
            page.mouse.click(blank_x, blank_y)
            page.mouse.click(blank_x+1, blank_y)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_title_action(6)===n+1', arg=doubles)
            client_title_x = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('CUI workspace', 7))
            control_change('title-decoration', '3')
            assert page.locator('#accessible [role=button]').count() == 3
            native_title_x = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('CUI workspace', 7))
            assert native_title_x > client_title_x+60
            control_change('title-fullscreen', True)
            assert page.locator('#accessible [role=button]').count() == 0
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('CUI workspace', 7)) > native_title_x+10
            control_change('title-decoration', '0')
            assert page.locator('#accessible [role=button]').count() == 0
            page.evaluate('location.hash="Notification"')
            page.wait_for_function('cuiGallery.renderedComponent==="Notification"')
            control_change('notification-autohide', False)
            close_count = page.evaluate('cuiGallery.exports.gallery_notification_stats(3)')
            click_semantic('Add notification', 1)
            page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===1&&cuiGallery.exports.gallery_notification_entry(0,0)===1')
            def notification_bounds(index=0):
                return page.evaluate('(i)=>[2,3,4,5].map(f=>cuiGallery.exports.gallery_notification_entry(i,f))', index)
            for anchor in range(8):
                control_change('notification-anchor', str(anchor))
                page.wait_for_function('anchor=>{const e=cuiGallery.exports,c=document.querySelector("canvas"),x=e.gallery_notification_entry(0,2),y=e.gallery_notification_entry(0,3),w=e.gallery_notification_entry(0,4),h=e.gallery_notification_entry(0,5);const expectedX=[0,3,6].includes(anchor)?16:[1,4].includes(anchor)?(c.clientWidth-w)/2:c.clientWidth-w-16;const expectedY=anchor<3?164:anchor<6?c.clientHeight-h-16:(c.clientHeight-h)/2;return Math.abs(x-expectedX)<.2&&Math.abs(y-expectedY)<.2;}', arg=anchor)
            control_change('notification-anchor', '2')
            page.wait_for_function('cuiGallery.exports.gallery_notification_entry(0,3)===164')
            action_count = page.evaluate('cuiGallery.exports.gallery_notification_stats(2)')
            click_semantic('Review', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_notification_stats(2)===n+1', arg=action_count)
            assert page.evaluate('cuiGallery.exports.gallery_notification_stats(0)') == 1
            b = notification_bounds()
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+b[0]+18,rect['y']+b[1]+18)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Close"]`)!==null')
            action = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Review', 1))
            close = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Close', 1))
            assert (action[0]+action[2] <= close[0] or close[0]+close[2] <= action[0]
                    or action[1]+action[3] <= close[1] or close[1]+close[3] <= action[1]), (action, close)
            click_semantic('Close', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_notification_stats(0)===0&&cuiGallery.exports.gallery_notification_stats(3)===n+1', arg=close_count)
            click_semantic('Add three alerts', 1)
            page.mouse.move(0,0)
            page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===3&&[0,1,2].every(i=>cuiGallery.exports.gallery_notification_entry(i,0)===1)')
            newest = notification_bounds(2)
            oldest = notification_bounds(0)
            assert abs(oldest[1]-newest[1]-28) < 1, (oldest,newest)
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+newest[0]+18,rect['y']+newest[1]+18)
            page.wait_for_function('()=>{const e=cuiGallery.exports;return e.gallery_notification_entry(0,3)-e.gallery_notification_entry(2,3)>2*e.gallery_notification_entry(2,5)+20;}')
            assert page.locator('#accessible button[aria-label="Close"]').count() == 3
            click_semantic('Dismiss alerts', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_notification_stats(0)===0&&cuiGallery.exports.gallery_notification_stats(3)===n+4', arg=close_count)
            control_change('notification-autohide', True)
            click_semantic('Add notification', 1)
            page.wait_for_function('cuiGallery.exports.gallery_notification_entry(0,0)===1')
            b = notification_bounds()
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+b[0]+18,rect['y']+b[1]+18)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Close"]`)!==null')
            remaining = page.evaluate('cuiGallery.exports.gallery_notification_entry(0,1)')
            page.wait_for_timeout(600)
            assert abs(page.evaluate('cuiGallery.exports.gallery_notification_entry(0,1)')-remaining) < .02
            click_semantic('Pin alert', 2)
            pin_index = semantic_index('Pin alert', 2)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=pin_index)
            page.mouse.move(0,0)
            remaining = page.evaluate('cuiGallery.exports.gallery_notification_entry(0,1)')
            page.wait_for_timeout(600)
            assert abs(page.evaluate('cuiGallery.exports.gallery_notification_entry(0,1)')-remaining) < .02
            # Leaving the Canvas clears native focus and permits real five-second expiry.
            page.locator('#notification-anchor').focus()
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===0', arg=pin_index)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_notification_stats(0)===0&&cuiGallery.exports.gallery_notification_stats(3)===n+5', arg=close_count, timeout=10000)
            control_change('notification-autohide', False)
            click_count = page.evaluate('cuiGallery.exports.gallery_notification_stats(1)')
            for button in ['left','middle']:
                click_semantic('Add notification', 1)
                page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===1&&cuiGallery.exports.gallery_notification_entry(0,0)===1')
                b = notification_bounds()
                rect = canvas.bounding_box()
                page.mouse.click(rect['x']+b[0]+18,rect['y']+b[1]+18,button=button)
                page.wait_for_function('cuiGallery.exports.gallery_notification_stats(0)===0')
            assert page.evaluate('cuiGallery.exports.gallery_notification_stats(1)') == click_count + 1
            assert page.evaluate('cuiGallery.exports.gallery_notification_stats(3)') == close_count + 7
            page.evaluate('location.hash="Shimmer"')
            page.wait_for_function('cuiGallery.renderedComponent==="Shimmer"')
            assert page.locator('#accessible [role=status][aria-label="Preparing your workspace"]').count() == 1
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            control_change('shimmer-mode', '1')
            page.wait_for_function('cuiGallery.exports.gallery_shimmer_phase()>.8')
            phase = page.evaluate('cuiGallery.exports.gallery_shimmer_phase()')
            page.wait_for_function('(p)=>cuiGallery.exports.gallery_shimmer_phase()<p-.05', arg=phase)
            control_change('shimmer-mode', '2')
            page.wait_for_function('cuiGallery.exports.gallery_shimmer_phase()===1&&cuiGallery.exports.gallery_next_wake()===0&&cuiGallery.exports.gallery_redraw()===0')
            page.emulate_media(reduced_motion='reduce')
            control_change('shimmer-mode', '3')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()===0&&cuiGallery.exports.gallery_redraw()===0')
            page.emulate_media(reduced_motion='no-preference')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            page.evaluate('location.hash="Message"')
            page.wait_for_function('cuiGallery.renderedComponent==="Message"')
            assert page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap(i,0)===96&&e.gallery_bitmap(i,1)===96).length===2;}')
            page.evaluate('cuiGallery.exports.gallery_renderer_fixture(1);cuiGallery.render()')
            bitmap = page.evaluate('''()=>{const e=cuiGallery.exports,c=document.querySelector('canvas'),
                ctx=c.getContext('2d'),i=Array.from({length:e.gallery_count()},(_,i)=>i)
                .find(i=>e.gallery_command(i,0)===5&&e.gallery_bitmap(i,0)===4&&e.gallery_bitmap(i,1)===4),f=n=>e.gallery_command(i,n),scale=c.width/c.clientWidth;
                const pixel=(dx,dy)=>Array.from(ctx.getImageData(Math.round((f(1)+dx)*scale),
                    Math.round((f(2)+dy)*scale),1,1).data);
                return {source:Array.from({length:14},(_,n)=>e.gallery_bitmap(i,n)),
                    samples:[pixel(2,2),pixel(15,15),pixel(31,15),pixel(36,15)]};}''')
            assert bitmap['source'] == [4,4,20,1,1,2,2,.5,1,1,255,128,0,128]
            corner, center, clipped_edge, outside = bitmap['samples']
            assert all(abs(a-b) <= 1 for a,b in zip(corner,outside)) and all(abs(a-b) <= 2 for a,b in zip(center,clipped_edge)), bitmap
            assert center != corner and center[0] > center[1] > center[2] and center[3] == 255
            page.evaluate('cuiGallery.exports.gallery_renderer_fixture(0);cuiGallery.render()')
            assert page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).every(i=>e.gallery_command(i,0)!==5||e.gallery_bitmap(i,0)!==4||e.gallery_bitmap(i,1)!==4);}')
            assert page.locator('#accessible [role=listitem][aria-label="Workspace conversation"]').count() == 1
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,9)', semantic_index('Workspace conversation', 37)) == -1
            click_semantic('Acknowledge message', 2)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,6)===1', arg=semantic_index('Acknowledge message', 2))
            actions = page.evaluate('cuiGallery.exports.gallery_message_actions()')
            click_semantic('Like message', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_message_actions()===n+1', arg=actions)
            def message_text_x(text):
                return page.evaluate('(text)=>{const e=cuiGallery.exports;let i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))===text);return e.gallery_command(i,1);}', text)
            control_change('message-avatar', False)
            control_change('message-inset', '2')
            start_x = message_text_x('Alex Morgan')
            control_change('message-inset', '1')
            assert abs(message_text_x('Alex Morgan')-start_x-12) < .2
            frame = page.evaluate('cuiGallery.frame')
            control_change('message-alignment', '1')
            page.wait_for_function('(f)=>cuiGallery.frame>f', arg=frame)
            assert message_text_x('Alex Morgan') > start_x+100
            for variant in map(str,range(7)):
                frame = page.evaluate('cuiGallery.frame')
                control_change('message-variant', variant)
                page.wait_for_function('(f)=>cuiGallery.frame>f', arg=frame)
                assert page.evaluate('cuiGallery.exports.gallery_error()') == 0
            page.evaluate('location.hash="MessageScroller"')
            page.wait_for_function('cuiGallery.renderedComponent==="MessageScroller"&&cuiGallery.exports.gallery_conversation(3)===1')
            assert page.evaluate('cuiGallery.exports.gallery_conversation(0)') == 80
            assert 0 < page.evaluate('cuiGallery.exports.gallery_conversation(7)') < 32
            log = semantic_index('Conversation', 38)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,33)', log) == 1
            control_change('message-scrollbar', False)
            page.wait_for_function('!document.querySelector(`#accessible [role=scrollbar]`)')
            log = semantic_index('Conversation', 38)
            # Programmatic focus enters the real native Log; keyboard behavior remains in CUI.
            page.locator('#accessible [role=log]').focus()
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=log)
            page.keyboard.press('Home')
            page.wait_for_function('cuiGallery.exports.gallery_conversation(1)===0&&cuiGallery.exports.gallery_conversation(4)===1')
            page.wait_for_function('cuiGallery.exports.gallery_conversation(5)===1&&cuiGallery.exports.gallery_conversation(6)===1')
            scroll_before = page.evaluate('cuiGallery.exports.gallery_conversation(1)')
            click_semantic('Add message', 1)
            page.wait_for_function('cuiGallery.exports.gallery_conversation(0)===81')
            assert page.evaluate('cuiGallery.exports.gallery_conversation(3)') == 0
            assert abs(page.evaluate('cuiGallery.exports.gallery_conversation(1)')-scroll_before) < .2
            click_semantic('Jump to latest', 1)
            page.wait_for_function('cuiGallery.exports.gallery_conversation(3)===1&&cuiGallery.exports.gallery_conversation(4)===0')
            click_semantic('Add message', 1)
            page.wait_for_function('cuiGallery.exports.gallery_conversation(0)===82&&cuiGallery.exports.gallery_conversation(3)===1')
            page.locator('#accessible [role=log]').focus()
            page.keyboard.press('Home')
            page.wait_for_function('cuiGallery.exports.gallery_conversation(1)===0')
            page.keyboard.press('PageDown')
            page.wait_for_function('cuiGallery.exports.gallery_conversation(1)>0')
            scroll_before = page.evaluate('cuiGallery.exports.gallery_conversation(1)')
            visible_message = '''()=>{const e=cuiGallery.exports,log=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,0)===38&&e.gallery_semantic(i,33));
                const top=e.gallery_semantic(log,2),bottom=top+e.gallery_semantic(log,4);
                const row=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,0)===37&&e.gallery_semantic(i,2)>=top&&e.gallery_semantic(i,2)<bottom);
                return [new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(row),e.gallery_semantic_length(row))),e.gallery_semantic(row,2)-top];}'''
            anchored = page.evaluate(visible_message)
            click_semantic('Prepend earlier', 1)
            page.wait_for_function('(before)=>cuiGallery.exports.gallery_conversation(0)===83&&cuiGallery.exports.gallery_conversation(1)>before', arg=scroll_before)
            assert page.evaluate('cuiGallery.exports.gallery_conversation(1)') > scroll_before
            page.wait_for_function('({id,y})=>{const e=cuiGallery.exports,log=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,0)===38&&e.gallery_semantic(i,33)),top=e.gallery_semantic(log,2),bottom=top+e.gallery_semantic(log,4),row=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>e.gallery_semantic(i,0)===37&&e.gallery_semantic(i,2)>=top&&e.gallery_semantic(i,2)<bottom);return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(row),e.gallery_semantic_length(row)))===id&&Math.abs(e.gallery_semantic(row,2)-top-y)<=2;}', arg={'id': anchored[0], 'y': anchored[1]}, timeout=2000)
            settled = page.evaluate(visible_message)
            assert settled[0] == anchored[0] and abs(settled[1]-anchored[1]) <= 2, (anchored,settled)
            click_semantic('Remove first', 1)
            page.wait_for_function('cuiGallery.exports.gallery_conversation(0)===82')
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()===0&&cuiGallery.exports.gallery_redraw()===0')
            page.emulate_media(reduced_motion='no-preference')
            page.evaluate('location.hash="Image"')
            page.wait_for_function('cuiGallery.renderedComponent==="Image"&&cuiGallery.exports.gallery_image_stats(1)===1')
            image_command = lambda: page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_command(i,0)===5)')
            assert image_command() is not None
            assert page.evaluate('cuiGallery.exports.gallery_image_stats(3)') == 0
            assert page.evaluate('(i)=>[0,1].map(n=>cuiGallery.exports.gallery_bitmap(i,n))', image_command()) == [256,144]
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_bitmap_revision(i,0)', image_command()) == 1
            page.emulate_media(reduced_motion='reduce')
            control_change('image-state', '1')
            page.wait_for_function('cuiGallery.exports.gallery_image_stats(1)===0')
            control_change('image-state', '0')
            page.wait_for_function('()=>{const e=cuiGallery.exports,i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===5);return e.gallery_image_stats(1)===1&&e.gallery_image_stats(3)===0&&i!==undefined&&e.gallery_bitmap_revision(i,0)===1;}')
            image_height = page.evaluate('(i)=>cuiGallery.exports.gallery_command(i,4)', image_command())
            control_change('image-fit', '1')
            page.wait_for_function('(w)=>{const e=cuiGallery.exports,i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===5);return e.gallery_command(i,4)>w;}', arg=image_height)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_bitmap(i,5)', image_command()) < 256
            for fit in ('2','3','4','0'):
                control_change('image-fit', fit)
                page.wait_for_function('cuiGallery.exports.gallery_error()===0')
            control_change('image-grayscale', True)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_bitmap(i,8)===1', arg=image_command())
            def image_sample():
                return page.evaluate('''()=>{const e=cuiGallery.exports,c=document.querySelector('canvas'),ctx=c.getContext('2d'),i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===5),scale=c.width/c.clientWidth,x=e.gallery_command(i,1)+e.gallery_command(i,3)/2,y=e.gallery_command(i,2)+e.gallery_command(i,4)/2;return [Array.from(ctx.getImageData(Math.round(x*scale),Math.round(y*scale),1,1).data),Array.from(ctx.getImageData(2,2,1,1).data)];}''')
            opaque, background = image_sample()
            assert max(opaque[:3])-min(opaque[:3]) <= 2, opaque
            control_change('image-opacity', True)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_bitmap(i,7)===.5', arg=image_command())
            half, _ = image_sample()
            assert all(abs(value-(opaque[channel]+background[channel])/2)<=3 for channel,value in enumerate(half[:3])), (opaque,half,background)
            control_change('image-state', '1')
            page.wait_for_function('cuiGallery.exports.gallery_image_stats(1)===0&&cuiGallery.exports.gallery_image_stats(2)===1')
            assert page.locator('#accessible [aria-label="Workspace preview image"]').count() == 1
            control_change('image-state', '2')
            page.wait_for_function('cuiGallery.exports.gallery_image_stats(1)===2')
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))==="Image failed")')
            page.emulate_media(reduced_motion='no-preference')
            page.evaluate('location.hash="Attachment"')
            page.wait_for_function('cuiGallery.renderedComponent==="Attachment"&&cuiGallery.exports.gallery_attachment_stats(5)>0')
            assert page.locator('#accessible [role=group]').evaluate_all('(nodes)=>nodes.filter(node=>/^Attachment [1-6]$/.test(node.getAttribute("aria-label"))).length') == 6
            actions = page.evaluate('cuiGallery.exports.gallery_attachment_stats(3)')
            click_semantic('Open', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_attachment_stats(3)===n+1', arg=actions)
            clicks = page.evaluate('cuiGallery.exports.gallery_attachment_stats(0)')
            click_semantic('Attachment 1', 9)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_attachment_stats(0)===n+1', arg=clicks)
            for status in ('0','1','2','3','4'):
                control_change('attachment-status', status)
                page.wait_for_function('(status)=>cuiGallery.exports.gallery_attachment_stats(9)===Number(status)', arg=status)
            control_change('attachment-vertical', True)
            page.wait_for_function('cuiGallery.exports.gallery_error()===0')
            control_change('attachment-vertical', False)
            control_change('attachment-status', '3')
            page.wait_for_function('document.querySelectorAll(`#accessible [aria-label="Retry attachment"]`).length>0')
            retries = page.evaluate('cuiGallery.exports.gallery_attachment_stats(2)')
            click_semantic('Retry attachment', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_attachment_stats(2)===n+1&&cuiGallery.exports.gallery_attachment_stats(9)===1', arg=retries)
            card = semantic_index('Attachment 1', 9)
            bounds = page.evaluate('(i)=>Array.from({length:4},(_,j)=>cuiGallery.exports.gallery_semantic(i,j+1))', card)
            canvas_box = canvas.bounding_box()
            page.mouse.move(canvas_box['x']+bounds[0]+bounds[2]/2,canvas_box['y']+bounds[1]+bounds[3]/2)
            page.wait_for_function('document.querySelector(`#accessible [aria-label="Remove attachment"]`)')
            removals = page.evaluate('cuiGallery.exports.gallery_attachment_stats(1)')
            click_semantic('Remove attachment', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_attachment_stats(1)===n+1&&cuiGallery.exports.gallery_attachment_stats(4)===1', arg=removals)
            page.wait_for_function('Array.from(document.querySelectorAll(`#accessible [role=group]`)).filter(node=>/^Attachment [1-6]$/.test(node.getAttribute("aria-label"))).length===5')
            page.mouse.move(canvas_box['x']+bounds[0]+60,canvas_box['y']+bounds[1]+40)
            page.mouse.wheel(400,0)
            page.wait_for_function('cuiGallery.exports.gallery_attachment_stats(6)>0')
            page.evaluate('location.hash="Accordion"')
            page.wait_for_function('cuiGallery.renderedComponent==="Accordion"')
            started = page.locator('#accessible button[aria-label="Getting started"]')
            config = page.locator('#accessible button[aria-label="Configuration"]')
            details = page.locator('#accessible button[aria-label="More details"]')
            assert started.get_attribute('aria-expanded') == 'true'
            click_semantic('Configuration', 1)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Configuration"]`)?.getAttribute("aria-expanded")==="true"')
            assert started.get_attribute('aria-expanded') == 'false'
            panel = page.locator('#accessible [role=group][aria-label="Configuration"]')
            assert panel.count() == 1
            assert config.get_attribute('aria-controls') == panel.get_attribute('id')
            assert panel.get_attribute('aria-labelledby') == config.get_attribute('id')
            page.keyboard.press('End')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('More details', 1))
            page.keyboard.press('Enter')
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="More details"]`)?.getAttribute("aria-expanded")==="true"')
            assert config.get_attribute('aria-expanded') == 'false'
            page.keyboard.press('Home')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('Getting started', 1))
            page.keyboard.press('Space')
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Getting started"]`)?.getAttribute("aria-expanded")==="true"')
            assert details.get_attribute('aria-expanded') == 'false'
            control_change('disabled', True)
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible button")).every(e=>e.disabled)')
            click_semantic('Getting started', 1)
            page.wait_for_timeout(40)
            assert started.get_attribute('aria-expanded') == 'true'
            control_change('disabled', False)
            page.evaluate('location.hash="Collapsible"')
            page.wait_for_function('cuiGallery.renderedComponent==="Collapsible"')
            trigger = page.locator('#accessible button[aria-label="Show details"]')
            assert trigger.get_attribute('aria-expanded') == 'false'
            click_semantic('Show details', 1)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Show details"]`)?.getAttribute("aria-expanded")==="true"')
            panel = page.locator('#accessible [role=group][aria-label="Show details"]')
            assert trigger.get_attribute('aria-controls') == panel.get_attribute('id')
            assert panel.get_attribute('aria-labelledby') == trigger.get_attribute('id')
            page.keyboard.press('Space')
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Show details"]`)?.getAttribute("aria-expanded")==="false"')
            assert panel.count() == 0
            control_change('disclosure-mode', '1')
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===0')
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)>0&&cuiGallery.exports.gallery_disclosure_progress(0)<1')
            click_semantic('Show details', 1)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Show details"]`)?.getAttribute("aria-expanded")==="false"')
            # Reversal uses the retained spring state rather than restarting a transition.
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===1')
            apply_index = semantic_index('Apply panel', 1)
            apply_bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', apply_index)
            actions = page.evaluate('cuiGallery.exports.gallery_disclosure_actions()')
            click_semantic('Apply panel', 1)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_disclosure_actions()===n+1', arg=actions)
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)>0&&document.querySelector(`#accessible button[aria-label="Apply panel"]`)===null')
            texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
            assert page.evaluate(texts+'.includes("Apply panel")')
            rect = canvas.bounding_box()
            frame = page.evaluate('cuiGallery.frame')
            page.mouse.click(rect['x']+apply_bounds[0]+apply_bounds[2]/2,rect['y']+apply_bounds[1]+apply_bounds[3]/2)
            page.wait_for_function('(f)=>cuiGallery.frame>f', arg=frame)
            assert page.evaluate('cuiGallery.exports.gallery_disclosure_actions()') == actions + 1
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===0&&cuiGallery.exports.gallery_redraw()===0')
            frame = page.evaluate('cuiGallery.frame')
            page.wait_for_timeout(100)
            assert page.evaluate('cuiGallery.frame') == frame
            page.emulate_media(reduced_motion='reduce')
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===1')
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===0')
            assert page.locator('#accessible button[aria-label="Apply panel"]').count() == 0
            page.emulate_media(reduced_motion='no-preference')
            closed_icon = '''()=>{const e=cuiGallery.exports;
                const i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===5);
                return i===undefined?null:Array.from(new Uint8Array(e.memory.buffer,
                    e.gallery_bitmap_pixels(i),e.gallery_bitmap(i,1)*e.gallery_bitmap(i,2))).join();}'''
            chevron = page.evaluate(closed_icon)
            assert chevron
            control_change('disclosure-mode', '2')
            page.wait_for_function(f'(before)=>({closed_icon})()!==null&&({closed_icon})()!==before', arg=chevron)
            click_semantic('Show details', 1)
            page.wait_for_function('cuiGallery.exports.gallery_disclosure_progress(0)===1')
            page.evaluate('location.hash="Accordion"')
            page.wait_for_function('cuiGallery.renderedComponent==="Accordion"')
            control_change('disclosure-mode', '2')
            control_change('disclosure-multiple', True)
            click_semantic('Configuration', 1)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Getting started"]`)?.getAttribute("aria-expanded")==="true"&&document.querySelector(`#accessible button[aria-label="Configuration"]`)?.getAttribute("aria-expanded")==="true"')
            assert page.locator('#accessible [role=group][aria-label="Getting started"]').count() == 1
            assert page.locator('#accessible [role=group][aria-label="Configuration"]').count() == 1
            verify_joined_accordion(page)
            verify_disclosure_accessibility(page, 'Accordion')
            verify_disclosure_accessibility(page, 'Collapsible')
            verify_disclosure_heading_appearance(page)
            verify_scoped_disclosure_headings(page)
            verify_interactive_disclosure_headings(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            control_change('theme', '0')
            page.evaluate('location.hash="Tag"')
            page.wait_for_function('cuiGallery.renderedComponent==="Tag"')
            page.mouse.move(0,0)
            tag_index = semantic_index('Workspace', 7)
            assert tag_index is not None
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,9)', tag_index) == -1
            assert page.locator('#accessible button[aria-label="Workspace"]').count() == 0
            assert page.locator('#tag-color option').count() == 21
            tag_draw = """({index,kind})=>{const e=cuiGallery.exports;for(let i=0;i<e.gallery_count();i++){if(e.gallery_command(i,0)!==kind)continue;if([1,2,3,4].every(f=>Math.abs(e.gallery_command(i,f)-e.gallery_semantic(index,f))<.01))return {rgba:[5,6,7,8].map(f=>e.gallery_command(i,f)),radius:e.gallery_command(i,13),height:e.gallery_command(i,4)};}return null;}"""
            control_change('tag-variant', '7')
            page.wait_for_function('args=>('+tag_draw+')(args)?.rgba.join(",")==="239,246,255,255"', arg={'index':tag_index,'kind':0})
            tag_bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', tag_index)
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+tag_bounds[0]+tag_bounds[2]/2,rect['y']+tag_bounds[1]+tag_bounds[3]/2)
            page.wait_for_function('args=>('+tag_draw+')(args)?.rgba[3]===229', arg={'index':tag_index,'kind':0})
            page.mouse.move(0,0)
            control_change('tag-outline', True)
            page.wait_for_function('args=>('+tag_draw+')(args)===null', arg={'index':tag_index,'kind':0})
            assert page.evaluate(tag_draw, {'index':tag_index,'kind':1})['rgba'] == [191,219,254,255]
            control_change('tag-outline', False)
            control_change('tag-pill', True)
            page.wait_for_function('args=>{const c=('+tag_draw+')(args);return c&&c.radius>=c.height/2;}', arg={'index':tag_index,'kind':0})
            control_change('theme', '1')
            page.wait_for_function('args=>('+tag_draw+')(args)?.rgba.join(",")==="23,37,84,127"', arg={'index':tag_index,'kind':0})
            control_change('theme', '0')
            page.evaluate('location.hash="Marker"')
            page.wait_for_function('cuiGallery.renderedComponent==="Marker"')
            assert page.locator('#accessible [role=status][aria-label="Workspace synchronization"]').count() == 1
            marker_lines = '()=>Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_command(i,0)===0&&cuiGallery.exports.gallery_command(i,4)===1&&cuiGallery.exports.gallery_command(i,3)>20).length'
            control_change('marker-variant', '1')
            page.wait_for_function('('+marker_lines+')()===2')
            control_change('marker-alignment', '1')
            page.wait_for_function('('+marker_lines+')()===1')
            control_change('marker-variant', '2')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>{let e=cuiGallery.exports;return e.gallery_command(i,0)===1&&e.gallery_command(i,17)===1&&e.gallery_command(i,21)===1&&[18,19,20].every(f=>e.gallery_command(i,f)===0);})')
            control_change('marker-loading', '1')
            page.wait_for_function('document.querySelector(`#accessible [role=status][aria-label="Loading"]`)!==null')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            control_change('marker-icon', True)
            page.wait_for_function('document.querySelector(`#accessible [role=status][aria-label="Loading"]`)===null&&cuiGallery.exports.gallery_next_wake()===0')
            control_change('marker-loading', '2')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===3)')
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()===0&&cuiGallery.exports.gallery_redraw()===0')
            frame = page.evaluate('cuiGallery.frame')
            page.wait_for_timeout(100)
            assert page.evaluate('cuiGallery.frame') == frame
            page.emulate_media(reduced_motion='no-preference')
            control_change('marker-loading', '0')
            page.evaluate('location.hash="OtpInput"')
            page.wait_for_function('cuiGallery.renderedComponent==="OtpInput"')
            otp = page.locator('#accessible [role=textbox][aria-label="Verification code"]')
            assert otp.count() == 1
            def otp_cells():
                return page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>{const e=cuiGallery.exports;return e.gallery_command(i,0)===0&&e.gallery_command(i,3)===32&&e.gallery_command(i,4)===32;}).map(i=>cuiGallery.exports.gallery_command(i,1))')
            cells = otp_cells()
            assert len(cells) == 6, cells
            assert [round(cells[i+1]-cells[i]) for i in range(5)] == [38,38,50,38,38]
            control_change('otp-groups', '3')
            page.wait_for_timeout(40)
            cells = otp_cells()
            assert [round(cells[i+1]-cells[i]) for i in range(5)] == [38,50,38,50,38]
            click_semantic('Verification code', 6)
            page.wait_for_function('cuiGallery.exports.gallery_next_wake()>0')
            page.wait_for_timeout(80)
            visible = page.evaluate('cuiGallery.exports.gallery_otp_cursor()')
            frame = page.evaluate('cuiGallery.frame')
            page.wait_for_timeout(100)
            assert page.evaluate('cuiGallery.frame') == frame
            page.wait_for_function('(v)=>cuiGallery.exports.gallery_otp_cursor()!==v', arg=visible)
            assert page.evaluate('cuiGallery.frame') <= frame + 3
            before = page.evaluate('cuiGallery.exports.gallery_otp_completions()')
            page.keyboard.type('a1')
            # Chromium's key dispatcher supplies the fullwidth layout key.
            key_session = page.context.new_cdp_session(page)
            key_session.send('Input.dispatchKeyEvent', {'type':'keyDown','key':'２','code':'Digit2','text':'２'})
            key_session.send('Input.dispatchKeyEvent', {'type':'keyUp','key':'２','code':'Digit2'})
            key_session.detach()
            page.keyboard.type('3456')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_otp_completions()===n+1', arg=before)
            index = semantic_index('Verification code', 6)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', index) == 6
            assert '6 of 6 digits' in page.locator('#accessible [role=status]').get_attribute('aria-label')
            assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
            page.keyboard.type('7')
            page.wait_for_timeout(40)
            assert page.evaluate('cuiGallery.exports.gallery_otp_completions()') == before + 1
            control_change('otp-mask', True)
            page.wait_for_timeout(40)
            texts = page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i))))')
            assert texts.count('*') == 6 and not any(t in ['1','2','3','4','5','6'] for t in texts), texts
            click_semantic('Verification code', 6)
            page.keyboard.press('Backspace')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===5', arg=index)
            control_change('disabled', True)
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="Verification code"]`)?.disabled===true')
            click_semantic('Verification code', 6)
            page.keyboard.type('9')
            page.wait_for_timeout(40)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', index) == 5
            assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
            control_change('disabled', False)
            click_semantic('Clear code')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===0', arg=index)
            page.evaluate('location.hash="Input Group"')
            page.wait_for_function('cuiGallery.renderedComponent==="Input Group"')
            assert page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==="Open")}')
            group_input = page.locator('#accessible [role=textbox][aria-label="Workspace address"]')
            assert group_input.count() == 1
            def inline_group_bounds():
                return page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                    return [['https://',9],['Workspace address',6],['.example.com',9],['Open address',1]]
                    .map(([name,role])=>{const i=Array.from({length:e.gallery_semantic_count()},(_,i)=>i)
                        .find(i=>e.gallery_semantic(i,0)===role&&d.decode(new Uint8Array(
                            e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name);
                        return [1,2,3,4].map(f=>e.gallery_semantic(i,f));});}''')
            for viewport in [{'width':390,'height':900}, {'width':1280,'height':900}]:
                page.set_viewport_size(viewport)
                page.wait_for_timeout(100)
                inline = inline_group_bounds()
                assert inline[1][2] > 0
                assert all(abs(b[1]+b[3]/2-inline[1][1]-inline[1][3]/2) < 1 for b in inline), inline
                assert all(inline[i][0]+inline[i][2] <= inline[i+1][0]+1 for i in range(3)), inline
            control_change('group-mode', '4')
            page.wait_for_function('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===2&&
                    d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='Workspace address');}''')
            control_change('group-mode', '0')
            action_count = page.evaluate('cuiGallery.exports.gallery_group_actions()')
            # Hold one host frame so pointer focus and all keyboard events route together.
            # No intermediate native focus wait: the prefix must proxy focus during routing.
            page.evaluate('(()=>{window.__cuiHeldFrames=[];window.__cuiOriginalRAF=requestAnimationFrame;window.requestAnimationFrame=cb=>{__cuiHeldFrames.push(cb);return 0;};})()')
            try:
                click_semantic('https://')
                page.keyboard.press('Control+a')
                page.keyboard.type('batch')
                assert page.evaluate('__cuiHeldFrames.length') > 0
            finally:
                page.evaluate('window.requestAnimationFrame=__cuiOriginalRAF;for(const cb of __cuiHeldFrames)requestAnimationFrame(cb);delete window.__cuiHeldFrames;delete window.__cuiOriginalRAF;')
            page.wait_for_function('document.querySelector("#accessible [role=status]")?.getAttribute("aria-label")?.includes("https://batch.example.com")')
            click_semantic('https://')
            # Passive addon focus is applied by the C reducer on its next frame.
            # Await that focus before sending keyboard events, including on slow CI hosts.
            group_index = semantic_index('Workspace address', 6)
            page.wait_for_function('(i)=>(document.activeElement===document.querySelector("canvas")||document.activeElement.id==="cui-ime-input") && cuiGallery.exports.gallery_semantic(i,0)===6 && cuiGallery.exports.gallery_semantic(i,7)===1', arg=group_index)
            page.keyboard.press('Control+a')
            page.keyboard.type('studio')
            page.wait_for_function('document.querySelector("#accessible [role=status]")?.getAttribute("aria-label")?.includes("https://studio.example.com")')
            click_semantic('Open address')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_group_actions()===n+1', arg=action_count)
            control_change('group-mode', '1')
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="Workspace address"]`)?.getAttribute("aria-readonly")==="true"')
            click_semantic('Workspace address', 6)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=group_index)
            page.keyboard.press('Control+a')
            page.keyboard.type('blocked')
            page.wait_for_timeout(40)
            assert 'https://studio.example.com' in page.locator('#accessible [role=status]').get_attribute('aria-label')
            # Read-only editors leave application actions available.
            click_semantic('Open address')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_group_actions()===n+2', arg=action_count)
            control_change('group-mode', '3')
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Open address"]`)?.disabled===true')
            assert page.locator('#accessible button[aria-label="Open address"]').get_attribute('aria-busy') == 'true'
            click_semantic('Open address')
            page.wait_for_timeout(40)
            assert page.evaluate('cuiGallery.exports.gallery_group_actions()') == action_count + 2
            control_change('group-mode', '2')
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="Workspace address"]`)?.disabled===true')
            assert page.locator('#accessible button[aria-label="Open address"]').is_disabled()
            control_change('group-mode', '0')
            page.evaluate('location.hash="Form"')
            page.wait_for_function('cuiGallery.renderedComponent==="Form"')
            assert page.locator('#accessible [role=textbox]').count() == 2
            for name in ['Name','Work email']:
                field = page.locator(f'#accessible [role=textbox][aria-label="{name}"]')
                assert field.get_attribute('aria-required') == 'true'
                label_id = field.get_attribute('aria-labelledby')
                assert label_id and page.locator(f'#{label_id}').get_attribute('aria-label') == name
                assert field.get_attribute('aria-description')
            count = page.evaluate('cuiGallery.exports.gallery_form_submissions()')
            click_semantic('Save profile')
            page.wait_for_function('(count)=>cuiGallery.exports.gallery_form_submissions()===count+1', arg=count)
            assert 'Profile saved' in page.locator('#accessible [role=status]').get_attribute('aria-label')
            control_change('form-mode', '1')
            email = page.locator('#accessible [role=textbox][aria-label="Work email"]')
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="Work email"]`)?.getAttribute("aria-invalid")==="true"')
            assert 'containing @' in email.get_attribute('aria-description')
            click_semantic('Save profile')
            page.wait_for_function('document.querySelector("#accessible [role=status]")?.getAttribute("aria-label")==="Correct the highlighted fields."')
            assert page.evaluate('cuiGallery.exports.gallery_form_submissions()') == count + 1
            click_semantic('Work email', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('grace@example.com')
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="Work email"]`)?.getAttribute("aria-invalid")==="false"')
            click_semantic('Save profile')
            page.wait_for_function('(count)=>cuiGallery.exports.gallery_form_submissions()===count+2', arg=count)
            control_change('form-mode', '2')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=textbox]")).every(e=>e.getAttribute("aria-readonly")==="true")')
            email_index = semantic_index('Work email', 6)
            email_length = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', email_index)
            click_semantic('Work email', 6)
            page.keyboard.press('Control+a')
            page.keyboard.type('invalid')
            page.wait_for_timeout(40)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', email_index) == email_length
            assert email.get_attribute('aria-invalid') == 'false'
            control_change('form-mode', '0')
            click_semantic('Save profile')
            page.wait_for_function('(count)=>cuiGallery.exports.gallery_form_submissions()===count+3', arg=count)
            control_change('form-mode', '3')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=textbox]")).every(e=>e.disabled)')
            assert page.locator('#accessible button[aria-label="Save profile"]').is_disabled()
            page.evaluate('location.hash="Dialog"')
            page.wait_for_function('cuiGallery.renderedComponent==="Dialog"')
            def backdrop_count(color):
                return page.evaluate('''(color) => {
                    const e = cuiGallery.exports, canvas = document.querySelector('canvas');
                    return Array.from({length: e.gallery_count()}, (_, i) => i).filter(i =>
                        e.gallery_command(i, 0) === 0 &&
                        [0, 0, canvas.clientWidth, canvas.clientHeight].every(
                            (value, field) => e.gallery_command(i, field + 1) === value) &&
                        color.every((value, field) => e.gallery_command(i, field + 5) === value)
                    ).length;
                }''', color)
            dim_backdrop = [0, 0, 0, 100]
            tinted_backdrop = [16, 27, 46, 120]
            first_dialog = open_surface_first_frame('Edit preferences', 0, 17, 'Save changes')
            assert first_dialog['panel'] and first_dialog['footer'] and first_dialog['body'], first_dialog
            assert first_dialog['body']['maximum'] == 0, first_dialog
            assert first_dialog['panel']['bounds'][3] < 448, first_dialog
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===1')
            assert page.locator('#accessible [role=dialog][aria-modal=true]').count() == 1
            assert page.locator('#accessible [role=dialog]').get_attribute('aria-labelledby')
            assert backdrop_count(dim_backdrop) == 1
            control_change('dialog-backdrop', '1')
            assert backdrop_count(tinted_backdrop) == 1 and backdrop_count(dim_backdrop) == 0
            assert '16, 27, 46, 120' in page.locator('#snippet').inner_text()
            control_change('dialog-backdrop', '2')
            assert not backdrop_count(tinted_backdrop) and not backdrop_count(dim_backdrop)
            assert page.locator('#accessible [role=dialog][aria-modal=true]').count() == 1
            dialog_bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', semantic_index('Notification preferences'))
            footer_bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', semantic_index('Save changes'))
            assert footer_bounds[1] + footer_bounds[3] <= dialog_bounds[1] + dialog_bounds[3]
            control_change('dialog-long-body', True)
            footer_bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', semantic_index('Save changes'))
            body = semantic_index('Dialog body')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,21)>0', arg=body)
            body_bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', body)
            rectangle = canvas.bounding_box()
            page.mouse.move(rectangle['x']+body_bounds[0]+body_bounds[2]/2,rectangle['y']+body_bounds[1]+body_bounds[3]/2)
            page.mouse.wheel(0,160)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,19)>0', arg=body)
            assert page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', semantic_index('Save changes')) == footer_bounds
            page.wait_for_function('cuiGallery.exports.gallery_redraw()===0')
            frame = page.evaluate('cuiGallery.frame')
            page.wait_for_timeout(100)
            assert page.evaluate('cuiGallery.frame') == frame
            click_semantic('Save changes')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===0')
            index = semantic_index('Edit preferences')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', index) == 1
            click_semantic('Edit preferences')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===1')
            body = semantic_index('Dialog body')
            rectangle = canvas.bounding_box()
            page.mouse.move(rectangle['x']+body_bounds[0]+body_bounds[2]/2,rectangle['y']+body_bounds[1]+body_bounds[3]/2)
            page.mouse.wheel(0,-1000)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,19)===0', arg=body)
            click_semantic('Advanced preferences')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(4)===1')
            assert page.locator('#accessible [role=dialog][aria-modal=true]').count() == 1
            assert page.get_by_role('dialog', name='Advanced preferences', exact=True).count() == 1
            assert page.get_by_role('dialog', name='Notification preferences', exact=True).count() == 0
            for _ in range(5):
                page.keyboard.press('Tab')
                page.wait_for_timeout(20)
                assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_semantic(i,7)).every(i=>{const e=cuiGallery.exports;const name=new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)));return ["Close","Preview releases"].includes(name);})')
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(4)===0')
            assert page.evaluate('cuiGallery.exports.gallery_surface_open(0)') == 1
            index = semantic_index('Advanced preferences')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', index) == 1
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===0')
            page.evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))')
            frame = page.evaluate('cuiGallery.frame')
            page.evaluate('(()=>{window.__cuiHeldFrames=[];window.__cuiOriginalRAF=requestAnimationFrame;window.requestAnimationFrame=cb=>{__cuiHeldFrames.push(cb);return 0;};})()')
            try:
                click_semantic('Edit preferences')
                rectangle = canvas.bounding_box()
                page.mouse.click(rectangle['x']+4, rectangle['y']+rectangle['height']-4)
                assert page.evaluate('__cuiHeldFrames.length') > 0
                assert page.evaluate('cuiGallery.exports.gallery_surface_open(0)') == 0
                assert page.evaluate('cuiGallery.frame') == frame
            finally:
                page.evaluate('(()=>{window.requestAnimationFrame=__cuiOriginalRAF;for(const cb of __cuiHeldFrames)requestAnimationFrame(cb);delete window.__cuiOriginalRAF;delete window.__cuiHeldFrames;})()')
            # Both clicks targeted the old layout. Dismiss the modal only after it is rendered.
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===1&&document.querySelector(`#accessible [role=dialog][aria-modal=true]`)')
            modal = semantic_index('Notification preferences', 17)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,3)>0&&cuiGallery.exports.gallery_semantic(i,4)>0', arg=modal)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 1
            rectangle = canvas.bounding_box()
            page.mouse.click(rectangle['x']+4, rectangle['y']+rectangle['height']-4)
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(0)===0')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('Edit preferences', 1))
            page.evaluate('location.hash="AlertDialog"')
            page.wait_for_function('cuiGallery.renderedComponent==="AlertDialog"')
            assert page.locator('#dialog-backdrop').input_value() == '0'
            control_change('dialog-backdrop', '1')
            first_alert = open_surface_first_frame('Delete workspace', 1, 35, 'Delete')
            assert first_alert['panel'] and first_alert['footer'] and first_alert['body'] is None, first_alert
            assert first_alert['panel']['bounds'][3] < 288, first_alert
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(1)===1')
            assert page.locator('#accessible [role=alertdialog][aria-modal=true]').count() == 1
            assert backdrop_count(tinted_backdrop) == 1 and backdrop_count(dim_backdrop) == 0
            control_change('dialog-backdrop', '2')
            assert not backdrop_count(tinted_backdrop) and not backdrop_count(dim_backdrop)
            assert page.locator('#accessible [role=alertdialog][aria-modal=true]').count() == 1
            alert_panel = first_alert['panel']['bounds']
            alert_action = first_alert['footer']['bounds']
            assert alert_action[1] >= alert_panel[1], first_alert
            assert alert_action[1]+alert_action[3] <= alert_panel[1]+alert_panel[3], first_alert
            click_semantic('Delete')
            page.wait_for_function('cuiGallery.exports.gallery_alert_attempts()===1')
            assert page.evaluate('cuiGallery.exports.gallery_surface_open(1)') == 1
            page.wait_for_function('document.querySelector("#accessible [role=alertdialog]")?.getAttribute("aria-description")?.includes("rejected once")')
            # The changed description and Footer use the current tree; there
            # is no measured-height correction-frame protocol on this route.
            rejected_bounds = page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                const sem=Array.from({length:e.gallery_semantic_count()},(_,i)=>i);
                const panel=sem.find(i=>e.gallery_semantic(i,0)===35);
                const action=sem.find(i=>e.gallery_semantic(i,0)===1&&d.decode(new Uint8Array(
                    e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==='Delete');
                return [panel,action].map(i=>[1,2,3,4].map(f=>e.gallery_semantic(i,f)));}''')
            for axis in (0,1):
                assert rejected_bounds[1][axis] >= rejected_bounds[0][axis], rejected_bounds
                assert rejected_bounds[1][axis]+rejected_bounds[1][axis+2] <= rejected_bounds[0][axis]+rejected_bounds[0][axis+2]+.1, rejected_bounds
            click_semantic('Delete')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(1)===0')
            index = semantic_index('Delete workspace')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', index) == 1
            click_semantic('Delete workspace')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(1)===1')
            click_semantic('Keep workspace')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(1)===0')
            assert page.evaluate('cuiGallery.exports.gallery_alert_attempts()') == 0
            page.evaluate('location.hash="Sheet"')
            page.wait_for_function('cuiGallery.renderedComponent==="Sheet"')
            page.evaluate('''()=>{window.__sheetSamples=[];window.__observeSheets=true;const sample=()=>{if(!window.__observeSheets)return;window.__sheetSamples.push([cuiGallery.exports.gallery_surface_open(2),cuiGallery.exports.gallery_sheet_motion(0),cuiGallery.exports.gallery_sheet_motion(1)]);requestAnimationFrame(sample)};requestAnimationFrame(sample)}''')
            for edge in range(4):
                control_change('surface-variant', str(edge))
                click_semantic('Open settings sheet')
                page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===1')
                page.wait_for_function('cuiGallery.exports.gallery_sheet_motion(0)===1')
                dialog = page.locator('#accessible [role=dialog]')
                assert dialog.get_attribute('aria-modal') == 'true'
                index = semantic_index('Workspace settings')
                bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', index)
                canvas_width = page.evaluate('document.querySelector("canvas").clientWidth')
                canvas_height = page.evaluate('document.querySelector("canvas").clientHeight')
                if edge == 0:
                    assert abs(bounds[0]) < 1
                elif edge == 1:
                    assert abs(bounds[0] + bounds[2] - canvas_width) < 1
                elif edge == 2:
                    assert abs(bounds[1]) < 1 and abs(bounds[2] - canvas_width) < 1
                else:
                    assert abs(bounds[1] + bounds[3] - canvas_height) < 1
                handle_name = 'Sheet width' if edge < 2 else 'Sheet height'
                handle = semantic_index(handle_name)
                handle_mirror = page.locator('#accessible').get_by_role('slider', name=handle_name)
                assert handle_mirror.get_attribute('aria-orientation') == ('horizontal' if edge < 2 else 'vertical')
                click_semantic(handle_name)
                page.keyboard.press('End')
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===cuiGallery.exports.gallery_semantic(i,13)', arg=handle)
                page.keyboard.press('Home')
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===100', arg=handle)
                # Home moves the handle; recheck viewport visibility and DOM occlusion
                # before dragging, as toolbar height varies with relevant controls.
                x, y = semantic_point(handle_name)
                delta = 26 if edge in (0,2) else -26
                page.mouse.move(x,y)
                page.mouse.down()
                page.mouse.move(x + (delta if edge < 2 else 0),y + (delta if edge >= 2 else 0),steps=5)
                page.mouse.up()
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)>120', arg=handle)
                page.keyboard.press('Escape')
                page.wait_for_function('cuiGallery.exports.gallery_sheet_motion(1)===1 && cuiGallery.exports.gallery_surface_open(2)===1')
                page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0')
                index = semantic_index('Open settings sheet')
                assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', index) == 1
            page.evaluate('window.__observeSheets=false')
            assert page.evaluate('window.__sheetSamples.some(([open,progress,closing])=>open && progress>0 && progress<1 && !closing)')
            assert page.evaluate('window.__sheetSamples.some(([open,progress,closing])=>open && progress>0 && progress<1 && closing)')
            page.emulate_media(reduced_motion='reduce')
            click_semantic('Open settings sheet')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===1 && cuiGallery.exports.gallery_sheet_motion(0)===1')
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(2)===0 && cuiGallery.exports.gallery_sheet_motion(1)===0')
            page.emulate_media(reduced_motion='no-preference')
            page.evaluate('location.hash="Popover"')
            page.wait_for_function('cuiGallery.renderedComponent==="Popover"')
            click_semantic('Open account card')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(3)===1')
            assert page.locator('#accessible [role=dialog][aria-modal=false]').count() == 1
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            click_semantic('Notify me about releases')
            page.wait_for_function('''document.querySelector(
                '#accessible [role=checkbox][aria-label="Notify me about releases"]'
            )?.getAttribute('aria-checked') === 'true' ''')
            rectangle = canvas.bounding_box()
            page.mouse.click(rectangle['x']+rectangle['width']-4, rectangle['y']+rectangle['height']-4)
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(3)===0')
            click_semantic('Open account card')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(3)===1')
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_surface_open(3)===0')
            page.evaluate('location.hash="DropdownButton"')
            page.wait_for_function('cuiGallery.renderedComponent==="DropdownButton"')
            assert page.locator('#dropdown-variant').input_value() == '0'
            assert page.locator('#dropdown-variant option:checked').inner_text() == 'Default'
            default_colors = page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===0).map(i=>[5,6,7,8].map(f=>e.gallery_command(i,f)).join()).join("|")}')
            dropdown_select('variant', '1')
            assert page.locator('#dropdown-variant option:checked').inner_text() == 'Primary'
            primary_colors = page.evaluate('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>e.gallery_command(i,0)===0).map(i=>[5,6,7,8].map(f=>e.gallery_command(i,f)).join()).join("|")}')
            assert default_colors != primary_colors
            dropdown_select('variant', '0')
            count = page.evaluate('cuiGallery.exports.gallery_clicks()')
            click_semantic('Export workspace')
            page.wait_for_function('(count)=>cuiGallery.exports.gallery_clicks()===count+1', arg=count)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            page.keyboard.press('Tab')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            click_semantic('Priority')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            assert page.evaluate('cuiGallery.exports.gallery_clicks()') == count + 1
            index = semantic_index('Export options')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', index) == 1
            control_change('disabled', True)
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible button")).filter(e=>["Export workspace","Export options"].includes(e.textContent)).every(e=>e.disabled)')
            click_semantic('Export workspace')
            click_semantic('Export options')
            page.wait_for_timeout(40)
            assert page.evaluate('cuiGallery.exports.gallery_clicks()') == count + 1
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            control_change('disabled', False)
            for variant in map(str, range(12)):
                frame = page.evaluate('cuiGallery.frame')
                dropdown_select('variant', variant)
                role = 36 if variant == '9' else 1
                page.wait_for_function('({frame,role})=>cuiGallery.frame>frame&&Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===role&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Export options")', arg={'frame': frame, 'role': role})
                assert semantic_index('Export workspace', role) is not None
                click_semantic('Export options', role)
                page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
                page.keyboard.press('Escape')
                page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            dropdown_select('variant', '9')
            frame = page.evaluate('cuiGallery.frame')
            page.wait_for_function('document.querySelector(`#accessible [role=link][aria-label="Export workspace"]`)')
            action_count = page.evaluate('cuiGallery.exports.gallery_clicks()')
            click_semantic('Export workspace', 36)
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_clicks()===n+1', arg=action_count)
            page.keyboard.press('Enter')
            page.wait_for_function('(n)=>cuiGallery.exports.gallery_clicks()===n+2', arg=action_count)
            frame = page.evaluate('cuiGallery.frame')
            dropdown_select('variant', '0')
            page.wait_for_function('(frame)=>cuiGallery.frame>frame&&Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===1&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Export options")', arg=frame)
            for anchor in map(str, range(4)):
                frame = page.evaluate('cuiGallery.frame')
                dropdown_select('anchor', anchor)
                page.wait_for_function('(frame)=>cuiGallery.frame>frame&&Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===1&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_semantic_name(i),cuiGallery.exports.gallery_semantic_length(i)))==="Export options")', arg=frame)
                click_semantic('Export options', 1)
                page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
                menu = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Export options', 15))
                assert menu[0] >= 0 and menu[1] >= 0 and menu[0]+menu[2] <= canvas.bounding_box()['width']+.2 and menu[1]+menu[3] <= canvas.bounding_box()['height']+.2
                trigger = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Export options', 1))
                expected_x = trigger[0]+trigger[2]-menu[2] if anchor in ['0','2'] else trigger[0]
                expected_x = max(0,min(canvas.bounding_box()['width']-menu[2],expected_x))
                assert abs(menu[0]-expected_x) < .2
                page.keyboard.press('Escape')
                page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            heights = []
            for size in ['1','2','3','5']:
                frame = page.evaluate('cuiGallery.frame')
                control_change('design-size', size)
                page.wait_for_function('(f)=>cuiGallery.frame>f', arg=frame)
                heights.append(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Export workspace', 1)))
            assert heights == sorted(heights) and heights[0] < heights[-1], heights
            control_change('design-size', '3')
            def dropdown_label_alpha():
                return page.evaluate('()=>{const e=cuiGallery.exports,i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==="Export workspace");return i===undefined?-1:e.gallery_command(i,8)}')
            normal_alpha = dropdown_label_alpha()
            assert normal_alpha > 0
            for state in ['1','2']:
                dropdown_select('action', state)
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,5)===1', arg=semantic_index('Export workspace', 1))
                if state == '2':
                    assert abs(dropdown_label_alpha()-normal_alpha*.8) <= 1
                action_count = page.evaluate('cuiGallery.exports.gallery_clicks()')
                click_semantic('Export workspace', 1)
                click_semantic('Export options', 1)
                page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
                assert page.evaluate('cuiGallery.exports.gallery_clicks()') == action_count
                page.keyboard.press('Escape')
                page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            dropdown_select('action', '0')
            for halves, absent, present in [('1','Export workspace','Export options'),('2','Export options','Export workspace')]:
                dropdown_select('halves', halves)
                page.wait_for_function('(name)=>!Array.from(document.querySelectorAll("#accessible [aria-label]")).some(e=>e.getAttribute("aria-label")===name)', arg=absent)
                click_semantic(present, 1)
                if halves == '1':
                    page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
                    page.keyboard.press('Escape')
                    page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
                else:
                    page.wait_for_function('(n)=>cuiGallery.exports.gallery_clicks()>n', arg=action_count)
            dropdown_select('halves', '0')
            dropdown_select('variant', '11')
            page.mouse.move(0,0)
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,5)===0', arg=semantic_index('Export workspace', 1))
            def dropdown_background():
                return page.evaluate('''(i)=>{const e=cuiGallery.exports,b=[1,2,3,4].map(f=>e.gallery_semantic(i,f));return Array.from({length:e.gallery_count()},(_,n)=>n).filter(n=>e.gallery_command(n,0)===0&&[1,2,3,4].every((f,k)=>Math.abs(e.gallery_command(n,f)-b[k])<.2)).map(n=>[5,6,7,8,12,13,14,15,16].map(f=>e.gallery_command(n,f)));}''', semantic_index('Export workspace', 1))
            page.wait_for_function('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>[5,6,7,8].map(f=>e.gallery_command(i,f)).join()).includes("65,40,160,51");}')
            background = dropdown_background()
            assert background and background[0][:4] == [65,40,160,51]
            assert background[0][4] == 1 and background[0][5] > 0 and background[0][6] == 0 and background[0][7] > 0 and background[0][8] == 0
            bounds = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Export workspace', 1))
            rect = canvas.bounding_box()
            page.mouse.move(rect['x']+bounds[0]+bounds[2]/2,rect['y']+bounds[1]+bounds[3]/2)
            page.mouse.down()
            page.wait_for_function('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>[5,6,7,8].map(f=>e.gallery_command(i,f)).join()).includes("40,20,120,255");}')
            page.mouse.up()
            dropdown_check('outline')
            dropdown_check('selected')
            page.mouse.move(0,0)
            page.wait_for_function('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>[5,6,7,8].map(f=>e.gallery_command(i,f)).join()).includes("40,20,120,255");}')
            page.wait_for_function('()=>{const e=cuiGallery.exports;return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>e.gallery_command(i,0)===1&&[5,6,7,8].map(f=>e.gallery_command(i,f)).join()==="65,40,160,102");}')
            page.evaluate('location.hash="Menu"')
            page.wait_for_function('cuiGallery.renderedComponent==="Menu"')
            click_semantic('Actions')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            page.keyboard.press('Home')
            page.keyboard.press('ArrowDown')
            page.keyboard.press('ArrowDown')
            page.keyboard.press('ArrowRight')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=menuitem]")).some(e=>e.textContent==="JSON")')
            assert page.locator('#accessible [role=menu]').count() == 2
            page.keyboard.press('ArrowLeft')
            page.wait_for_function('document.querySelectorAll("#accessible [role=menu]").length===1')
            click_semantic('Show hidden')
            page.wait_for_function('document.querySelector("#accessible [role=menuitemcheckbox]")?.getAttribute("aria-checked")==="true"')
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 1
            page.keyboard.press('End')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=menuitemradio]")).some(e=>e.textContent==="Compact")')
            click_semantic('Compact')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=menuitemradio]")).some(e=>e.textContent==="Compact"&&e.getAttribute("aria-checked")==="true")')
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            control_change('menu-kind', '1')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=button]")).some(e=>e.getAttribute("aria-label")==="Right-click this area")')
            click_semantic('Right-click this area')
            page.wait_for_timeout(50)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            index = semantic_index('Right-click this area')
            bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', index)
            rectangle = canvas.bounding_box()
            page.mouse.click(rectangle['x']+bounds[0]+50,rectangle['y']+bounds[1]+bounds[3]/2,button='right')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            click_semantic('Priority')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            page.mouse.click(rectangle['x']+rectangle['width']-5,rectangle['y']+rectangle['height']-5,button='right')
            page.wait_for_timeout(50)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 0
            page.evaluate('location.hash="Scrollable"')
            page.wait_for_function('cuiGallery.renderedComponent==="Scrollable"')
            assert page.locator('#accessible [role=scrollbar]').count() == 2
            canvas.scroll_into_view_if_needed()
            rectangle = canvas.bounding_box()
            page.mouse.move(rectangle['x']+100,rectangle['y']+100)
            scroll_owner = semantic_index('Scrollable content', 9)
            precise_before = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,19)', scroll_owner)
            page.evaluate('delete window.__scrollWheelPixels;document.querySelector("canvas").addEventListener("wheel",e=>window.__scrollWheelPixels=e.deltaY,{once:true})')
            page.mouse.wheel(0,17.5)
            page.wait_for_function('({i,before})=>window.__scrollWheelPixels!==undefined&&Math.abs(cuiGallery.exports.gallery_semantic(i,19)-before-__scrollWheelPixels)<.1', arg={'i':scroll_owner,'before':precise_before})
            page.mouse.wheel(0,160)
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===32&&cuiGallery.exports.gallery_semantic(i,8)>0)')
            click_semantic('Vertical scroll')
            page.keyboard.press('End')
            index = semantic_index('Vertical scroll')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===cuiGallery.exports.gallery_semantic(i,13)', arg=index)
            page.keyboard.press('Home')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,8)===0', arg=index)
            page.evaluate('location.hash="DataTable"')
            page.wait_for_function('cuiGallery.renderedComponent==="DataTable"')
            assert page.locator('#accessible [role=grid]').get_attribute('aria-rowcount') == '1000'
            assert 0 < page.locator('#accessible [role=gridcell]').count() < 40
            click_semantic('File 0001')
            page.keyboard.press('ArrowDown')
            page.wait_for_function('document.querySelector("#accessible [role=gridcell][aria-selected=true]")?.textContent==="File 0002"')
            page.keyboard.press('End')
            page.wait_for_function('document.querySelector("#accessible [role=gridcell][aria-selected=true]")?.getAttribute("aria-colindex")==="3"')
            assert page.locator('#accessible [role=gridcell][aria-selected=true]').get_attribute('aria-rowindex') == '2'
            page.keyboard.press('Home')
            page.wait_for_function('document.querySelector("#accessible [role=gridcell][aria-selected=true]")?.textContent==="File 0002"')
            control_change('table-selection', '0')
            canvas.focus()
            page.keyboard.press('End')
            page.wait_for_function('document.querySelector("#accessible [role=row][aria-selected=true]")?.getAttribute("aria-rowindex")==="1000"')
            assert page.locator('#accessible [role=gridcell]').filter(has_text='File 1000').count() == 1
            page.keyboard.press('Home')
            page.wait_for_function('document.querySelector("#accessible [role=row][aria-selected=true]")?.getAttribute("aria-rowindex")==="1"')
            page.keyboard.press('Escape')
            page.wait_for_function('!document.querySelector("#accessible [aria-selected=true]")')
            control_change('table-selection', '2')
            click_semantic('Name')
            page.wait_for_function('document.querySelector("#accessible [role=columnheader]")?.getAttribute("aria-sort")==="descending"')
            page.wait_for_function('document.querySelector(`#accessible [role=gridcell][aria-colindex="1"]`)?.textContent==="File 1000"')
            for expected_sort, first_file in [('ascending','File 0001'), ('none','File 0001'), ('descending','File 1000'), ('ascending','File 0001')]:
                click_semantic('Name')
                page.wait_for_function('(sort)=>document.querySelector("#accessible [role=columnheader]")?.getAttribute("aria-sort")===sort', arg=expected_sort)
                page.wait_for_function('(label)=>document.querySelector(`#accessible [role=gridcell][aria-colindex="1"]`)?.textContent===label', arg=first_file)
            assert page.evaluate('''()=>{const e=cuiGallery.exports,d=new TextDecoder();
                const commands=Array.from({length:e.gallery_count()},(_,i)=>i);
                return commands.filter(i=>e.gallery_command(i,0)===5).length>=3&&
                    !commands.some(i=>e.gallery_command(i,0)===2&&['^','v'].includes(d.decode(new Uint8Array(
                        e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i))))); }''')
            page.keyboard.press('ArrowRight')
            page.keyboard.press('Enter')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=columnheader]")).some(e=>e.getAttribute("aria-label")==="Status"&&e.getAttribute("aria-sort")==="descending")')
            # Native column movement preserves the key while changing visible order.
            page.keyboard.press('Control+ArrowRight')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=columnheader]")).map(e=>e.getAttribute("aria-label")).join(",")==="Name,Size,Status"')
            page.keyboard.press('Control+ArrowLeft')
            page.wait_for_function('Array.from(document.querySelectorAll("#accessible [role=columnheader]")).map(e=>e.getAttribute("aria-label")).join(",")==="Name,Status,Size"')
            index = semantic_index('Column width')
            width_before = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', index)
            bounds = page.evaluate('(i)=>Array.from({length:4},(_,f)=>cuiGallery.exports.gallery_semantic(i,f+1))', index)
            rectangle = canvas.bounding_box()
            x,y = rectangle['x']+bounds[0]+bounds[2]/2,rectangle['y']+bounds[1]+bounds[3]/2
            page.mouse.move(x,y)
            page.mouse.down()
            page.mouse.move(x+24,y,steps=6)
            page.mouse.up()
            page.wait_for_function('(before)=>Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,0)===5&&cuiGallery.exports.gallery_semantic(i,8)>before)', arg=width_before)
            control_change('selection-mode', '1')
            page.wait_for_function('document.querySelector("#accessible [role=grid]")?.getAttribute("aria-multiselectable")==="true"')
            click_semantic('File 0001')
            page.keyboard.press('Shift+ArrowDown')
            page.wait_for_function('document.querySelectorAll("#accessible [role=gridcell][aria-selected=true]").length===2')
            page.keyboard.down('Control')
            click_semantic('File 0004')
            page.keyboard.up('Control')
            page.wait_for_function('document.querySelectorAll("#accessible [role=gridcell][aria-selected=true]").length===3')
            control_change('selection-mode', '0')
            canvas.scroll_into_view_if_needed()
            rectangle = canvas.bounding_box()
            page.mouse.move(rectangle['x']+100,rectangle['y']+140)
            page.mouse.wheel(0,160)
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,17)&&cuiGallery.exports.gallery_semantic(i,19)>0)')
            control_change('table-mode', '1')
            page.wait_for_function('document.querySelectorAll("#accessible [role=rowheader]").length>0')
            assert page.locator('#accessible [role=rowgroup]').count() > 0
            assert page.locator('#accessible [role=scrollbar]').count() > 0
            table_texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{const e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
            page.wait_for_function(table_texts + '.some(s=>s==="File details")')
            page.wait_for_function(table_texts + '.some(s=>s==="Storage")')
            hooks = next(text for text in page.evaluate(table_texts) if text.startswith('Visible row hooks:'))
            assert 0 < int(hooks.split(':')[1].split('/')[0]) < 20, hooks
            click_semantic('Inspect')
            page.wait_for_function(table_texts + '.some(s=>s.includes("inspections: 1"))')
            click_semantic('File 0001')
            page.wait_for_function('document.querySelector("#table-selection").value==="0"')
            page.wait_for_function('document.querySelector("#accessible [role=rowheader][aria-selected=true]")?.getAttribute("aria-rowindex")==="1"')
            control_change('table-mode', '2')
            page.wait_for_function(table_texts + '.some(s=>s.includes("Loading file metadata"))')
            assert page.locator('#accessible [role=gridcell]').count() == 0
            control_change('table-mode', '3')
            page.wait_for_function('document.querySelector("#accessible [role=grid]")?.getAttribute("aria-rowcount")==="0"')
            page.wait_for_function(table_texts + '.some(s=>s==="No files in this table.")')
            assert page.locator('#accessible [role=gridcell]').count() == 0
            page.evaluate('location.hash="Table"')
            page.wait_for_function('cuiGallery.renderedComponent==="Table"')
            table = page.locator('#accessible [role=table][aria-label="Recent workspace files"]')
            groups = table.locator(':scope > [role=rowgroup]')
            assert groups.count() == 3
            assert groups.nth(0).get_by_role('columnheader').count() == 3
            assert groups.nth(1).get_by_role('cell').count() == 9
            footer = groups.nth(2).get_by_role('cell', name='3 files in this view')
            assert footer.get_attribute('aria-colspan') == '3'
            assert footer.get_by_role('button', name='Review files').count() == 1
            page.evaluate('location.hash="Tree"')
            page.wait_for_function('cuiGallery.renderedComponent==="Tree"')
            assert page.locator('#accessible [role=treeitem]').count() == 5
            verify_tree_expansion(page)
            click_semantic('src')
            page.keyboard.press('ArrowLeft')
            page.wait_for_function('document.querySelectorAll("#accessible [role=treeitem]").length===3')
            page.keyboard.press('ArrowRight')
            page.wait_for_function('document.querySelectorAll("#accessible [role=treeitem]").length===5')
            page.keyboard.press('ArrowDown')
            page.wait_for_function('document.querySelector("#accessible [role=treeitem][aria-selected=true]")?.getAttribute("aria-label")==="core.c"')
            assert page.locator('#accessible [role=treeitem][aria-label="core.c"]').get_attribute('aria-level') == '3'
            page.keyboard.type('d')
            page.wait_for_function('document.querySelector("#accessible [role=treeitem][aria-selected=true]")?.getAttribute("aria-label")==="docs"')
            assert page.locator('#accessible button button').count() == 0
            page.evaluate('location.hash="Calendar"')
            page.wait_for_function('document.querySelector("#name").textContent==="Calendar" && cuiGallery.renderedComponent==="Calendar"')
            page.wait_for_timeout(80)
            click_semantic('2026-10-13')
            page.wait_for_function('cuiGallery.exports.gallery_semantic_count()>30')
            page.keyboard.press('ArrowRight')
            page.keyboard.press('Enter')
            texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
            page.wait_for_function(texts + '.some(s=>s.includes("Selected: 2026-10-14"))')
            page.evaluate('location.hash="DatePicker"')
            page.wait_for_function('document.querySelector("#name").textContent==="DatePicker" && cuiGallery.renderedComponent==="DatePicker"')
            page.wait_for_timeout(80)
            click_semantic('Date')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            click_semantic('2026-10-20')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            page.wait_for_function(texts + '.some(s=>s.includes("2026-10-20"))')
            # DatePicker now has action-option controls before its trigger. Verify
            # restored trigger focus by semantic identity, not submission position.
            date_trigger = semantic_index('Date')
            assert date_trigger is not None
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', date_trigger) == 1
            page.evaluate('location.hash="TimeField"')
            page.wait_for_function('document.querySelector("#name").textContent==="TimeField" && cuiGallery.renderedComponent==="TimeField"')
            page.wait_for_timeout(80)
            click_semantic('Hour')
            page.keyboard.press('ArrowUp')
            page.wait_for_function(texts + '.some(s=>s.includes("10:30:00"))')
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(16)') == 103000
            callbacks = page.evaluate('cuiGallery.exports.gallery_control_stats(17)')
            assert callbacks == 1
            click_semantic('12-hour', 2)
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="AM/PM"]`)')
            click_semantic('Arabic', 2)
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="ساعة"]`)')
            click_semantic('Read only', 2)
            page.wait_for_function('document.querySelector(`#accessible [role=textbox][aria-label="ساعة"]`)?.getAttribute("aria-readonly")==="true"')
            click_semantic('ساعة', 6)
            page.keyboard.press('ArrowUp')
            page.wait_for_timeout(40)
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(16)') == 103000
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(17)') == callbacks
            click_semantic('Read only', 2)
            click_semantic('12-hour', 2)
            click_semantic('Bounds', 2)
            click_semantic('ساعة', 6)
            page.keyboard.press('Home')
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(18)===5')
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(16)') == 103000
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(17)') == callbacks
            click_semantic('Clear validation', 1)
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(18)===0')
            click_semantic('Arabic', 2)
            click_semantic('Bounds', 2)
            page.evaluate('location.hash="ColorPicker"')
            page.wait_for_function('document.querySelector("#name").textContent==="ColorPicker" && cuiGallery.renderedComponent==="ColorPicker"')
            page.wait_for_timeout(80)
            # Stub only the host screen provider; exercise trusted clicks, WASM RGBA,
            # model synchronization, cancellation, malformed results and availability.
            page.evaluate("()=>{window.__originalEyeDropper=window.EyeDropper; window.__screenOpens=0; window.EyeDropper=class {open(){window.__screenOpens++; return Promise.resolve({sRGBHex:'#1A8F64'});}};}")
            page.locator('#disabled').check()
            assert page.locator('#screen-color').is_disabled()
            page.locator('#disabled').uncheck()
            alpha = page.evaluate('cuiGallery.exports.gallery_color_rgba() & 255')
            page.locator('#screen-color').click()
            page.wait_for_function("document.querySelector('#screen-color-status').textContent==='Selected #1A8F64.'")
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba() >>> 8') == 0x1A8F64
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba() & 255') == alpha
            page.wait_for_function("Array.from(document.querySelectorAll('#accessible [role=slider]')).some(e=>e.getAttribute('aria-label')==='Red' && Number(e.getAttribute('aria-valuenow'))===26)")
            sampled = page.evaluate('cuiGallery.exports.gallery_color_rgba()')
            page.evaluate("()=>{window.EyeDropper=class {open(){return Promise.reject(new DOMException('Cancelled','AbortError'));}};}")
            page.locator('#screen-color').click()
            page.wait_for_function("document.querySelector('#screen-color-status').textContent==='Color picking cancelled.'")
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()') == sampled
            page.evaluate("()=>{window.EyeDropper=class {open(){return Promise.resolve({sRGBHex:'#nope'});}};}")
            page.locator('#screen-color').click()
            page.wait_for_function("document.querySelector('#screen-color-status').textContent==='Unable to pick a screen color.'")
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()') == sampled
            page.evaluate("()=>{window.EyeDropper=class {open({signal}){window.__screenSignal=signal; return new Promise(resolve=>window.__screenResolve=resolve);}};}")
            page.locator('#screen-color').click()
            assert page.locator('#screen-color').is_disabled()
            page.locator('#disabled').check()
            assert page.evaluate('window.__screenSignal.aborted')
            page.evaluate("window.__screenResolve({sRGBHex:'#FF0000'})")
            page.wait_for_timeout(50)
            assert page.evaluate('cuiGallery.exports.gallery_color_rgba()') == sampled
            page.locator('#disabled').uncheck()
            page.evaluate('()=>{window.EyeDropper=undefined;}')
            page.locator('#disabled').check()
            page.locator('#disabled').uncheck()
            assert page.locator('#screen-color').is_disabled()
            assert 'unavailable' in page.locator('#screen-color-status').inner_text()
            page.evaluate('()=>{window.EyeDropper=window.__originalEyeDropper;}')
            page.locator('#disabled').check()
            page.locator('#disabled').uncheck()
            # The popup trigger precedes the inline sliders in Tab order.
            click_semantic('Hue', 5)
            index = semantic_index('Hue', 5)
            page.wait_for_function('(index)=>cuiGallery.exports.gallery_semantic(index,7)===1', arg=index)
            hue = page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,8)', index)
            page.keyboard.press('ArrowRight')
            page.wait_for_function('(args)=>cuiGallery.exports.gallery_semantic(args.index,8)>args.hue', arg={'index':index,'hue':hue})
            page.evaluate('location.hash="Select"')
            page.wait_for_function('document.querySelector("#name").textContent==="Select" && cuiGallery.renderedComponent==="Select"')
            page.wait_for_timeout(80)
            control_change('selection-mode', '1')
            page.wait_for_timeout(60)
            click_semantic('Delivery')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            assert page.locator('#accessible [role=listbox][aria-multiselectable=true]').count() >= 1, page.locator('#accessible').inner_html()
            click_semantic('Standard')
            page.wait_for_timeout(60)
            assert page.evaluate('cuiGallery.exports.gallery_modal()') == 1
            assert page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,11)', semantic_index('Standard')) == 1
            click_semantic('Priority')
            page.wait_for_timeout(60)
            assert page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,11)', semantic_index('Priority')) == 1
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            page.evaluate('location.hash="Skeleton"')
            page.wait_for_function('document.querySelector("#name").textContent==="Skeleton" && cuiGallery.renderedComponent==="Skeleton"')
            signature = 'JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))'
            before = page.evaluate('''()=>({frame:cuiGallery.frame,signature:JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))})''')
            page.wait_for_function('''before=>cuiGallery.frame>before.frame&&JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))!==before.signature''', arg=before)
            before_reduce = page.evaluate('cuiGallery.frame')
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('(frame)=>cuiGallery.frame>frame&&cuiGallery.renderedReducedMotion===true&&cuiGallery.exports.gallery_redraw()===0&&cuiGallery.exports.gallery_next_wake()===0', arg=before_reduce)
            settled = page.evaluate('''()=>({frame:cuiGallery.frame,signature:JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))})''')
            after = page.evaluate('''async()=>{for(let i=0;i<4;i++)await new Promise(resolve=>requestAnimationFrame(resolve));return {frame:cuiGallery.frame,signature:JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))};}''')
            assert after == settled, (settled, after)
            before_resume = page.evaluate('''()=>({frame:cuiGallery.frame,signature:JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))})''')
            page.emulate_media(reduced_motion='no-preference')
            # Loading motion is scheduled by next_wake, with no continuous redraw.
            # Require a completed host-preference frame and actual changed paint.
            page.wait_for_function('''before=>cuiGallery.frame>before.frame&&cuiGallery.renderedReducedMotion===false&&cuiGallery.exports.gallery_next_wake()>0&&JSON.stringify(Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>Array.from({length:12},(_,f)=>cuiGallery.exports.gallery_command(i,f))))!==before.signature''', arg=before_resume)
            page.evaluate('location.hash="Clipboard"')
            page.wait_for_function('document.querySelector("#name").textContent==="Clipboard" && cuiGallery.renderedComponent==="Clipboard"')
            page.wait_for_timeout(80)
            box = canvas.bounding_box()
            for index, expected in [(0, 'Copied: Hello from CUI'), (1, 'Read: Hello from CUI')]:
                bounds = page.evaluate('(index)=>Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(index,i+1))', index)
                page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
                texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
                page.wait_for_function('(expected)=>' + texts + '.some(s=>s.includes(expected))', arg=expected)
            page.evaluate('navigator.clipboard.writeText("é".repeat(100))')
            bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(1,i+1))')
            page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
            page.wait_for_function(texts + '.some(s=>s.includes("Read: é"))')
            assert page.evaluate(texts + '.every(s=>!s.includes("�"))')
            page.evaluate('location.hash="Focus%20Trap"')
            page.wait_for_function('document.querySelector("#name").textContent==="Focus Trap" && cuiGallery.renderedComponent==="Focus Trap"')
            page.wait_for_timeout(80)
            bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(0,i+1))')
            page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
            page.wait_for_function('cuiGallery.exports.gallery_modal()===1')
            initial_focus = page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,7))')
            page.keyboard.press('Tab')
            page.keyboard.press('Tab')
            page.wait_for_timeout(60)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).find(i=>cuiGallery.exports.gallery_semantic(i,7))') == initial_focus
            assert page.evaluate('document.activeElement.id') == 'preview'
            page.keyboard.press('Escape')
            page.wait_for_function('cuiGallery.exports.gallery_modal()===0')
            assert page.evaluate('cuiGallery.exports.gallery_semantic(0,7)') == 1
            for name, initial, key, expected in [('NumberInput', 42, 'ArrowUp', 43), ('Rating', 3, 'ArrowRight', 4)]:
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>document.querySelector("#name").textContent===name && cuiGallery.renderedComponent===name', arg=name)
                page.wait_for_timeout(80)
                assert page.evaluate('cuiGallery.exports.gallery_semantic(0,8)') == initial
                canvas.focus()
                page.keyboard.press('Tab')
                page.keyboard.press(key)
                page.wait_for_function('(expected)=>cuiGallery.exports.gallery_semantic(0,8)===expected', arg=expected)
            page.evaluate('location.hash="Stepper"')
            page.wait_for_function('cuiGallery.renderedComponent==="Stepper"')
            # This assertion exercises the legacy Current label. The Fill layout
            # has its own geometry, state and input checks.
            frame = page.evaluate('cuiGallery.frame')
            page.locator('#stepper-mode').select_option('0')
            page.locator('#stepper-axis').select_option('1')
            page.wait_for_function('frame=>cuiGallery.frame>frame', arg=frame)
            # This demo now asks the owner to validate navigation. Confirm through
            # the real checkbox before exercising accepted navigation geometry.
            wait_semantic('Details confirmed', 2)
            details_index = semantic_index('Details confirmed', 2)
            if not page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,6)', details_index):
                canvas.scroll_into_view_if_needed()
                canvas.focus()
                page.evaluate('(i)=>cuiGallery.exports.gallery_focus(i)', details_index)
                page.keyboard.press('Space')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,6)===1', arg=details_index)
            for step_name, selected in [('Finish', 2), ('Details', 0)]:
                bounds = page.evaluate('''(name)=>{const e=cuiGallery.exports;
                    const i=Array.from({length:e.gallery_semantic_count()},(_,i)=>i).find(i=>
                        new TextDecoder().decode(new Uint8Array(e.memory.buffer,
                            e.gallery_semantic_name(i),e.gallery_semantic_length(i)))===name);
                    return [1,2,3,4].map(f=>e.gallery_semantic(i,f));}''', step_name)
                box = canvas.bounding_box()
                page.mouse.click(box['x']+bounds[0]+bounds[2]/2, box['y']+bounds[1]+bounds[3]/2)
                page.wait_for_function('({i,value})=>cuiGallery.exports.gallery_semantic(i,8)===value',
                                       arg={'i': semantic_index('Steps'), 'value': selected})
                current = page.evaluate('''()=>{const e=cuiGallery.exports;
                    return Array.from({length:e.gallery_count()},(_,i)=>i).filter(i=>
                        e.gallery_command(i,0)===2 && new TextDecoder().decode(new Uint8Array(
                            e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==='Current')
                        .map(i=>[1,2,3,4].map(f=>e.gallery_command(i,f)));}''')
                assert len(current) == 1
                assert bounds[1] < current[0][1] < bounds[1] + bounds[3] + 40
            page.evaluate('location.hash="Combobox"')
            page.wait_for_function('document.querySelector("#name").textContent==="Combobox" && cuiGallery.renderedComponent==="Combobox"')
            page.wait_for_timeout(80)
            canvas.focus()
            page.keyboard.press('Tab')
            page.keyboard.type('Ban')
            page.wait_for_function('cuiGallery.exports.gallery_modal() === 1')
            texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
            page.wait_for_function(texts + '.some(s=>s.includes("1 matching options"))')
            widths = page.evaluate('''()=>{const e=cuiGallery.exports;
                const rows=Array.from({length:e.gallery_semantic_count()},(_,i)=>i);
                return [Math.max(...rows.filter(i=>e.gallery_semantic(i,0)===13).map(i=>e.gallery_semantic(i,3))),
                    ...rows.filter(i=>e.gallery_semantic(i,0)===14).map(i=>e.gallery_semantic(i,3))];}''')
            assert len(widths) > 1 and all(abs(w-widths[0]+8) < 1 for w in widths[1:]), widths
            page.keyboard.press('ArrowDown')
            page.keyboard.press('Enter')
            page.wait_for_function('cuiGallery.exports.gallery_modal() === 0')
            for name in ['Select', 'Menu']:
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>document.querySelector("#name").textContent===name && cuiGallery.renderedComponent===name', arg=name)
                page.wait_for_timeout(80)
                box = canvas.bounding_box()
                bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(0,i+1))')
                page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
                page.wait_for_function('cuiGallery.exports.gallery_modal() === 1')
                if name == 'Select':
                    widths = page.evaluate('''()=>{const e=cuiGallery.exports;
                        const rows=Array.from({length:e.gallery_semantic_count()},(_,i)=>i);
                        return [Math.max(...rows.filter(i=>e.gallery_semantic(i,0)===13).map(i=>e.gallery_semantic(i,3))),
                            ...rows.filter(i=>e.gallery_semantic(i,0)===14).map(i=>e.gallery_semantic(i,3))];}''')
                    assert len(widths) == 4 and all(abs(w-widths[0]+8) < 1 for w in widths[1:]), widths
                page.keyboard.press('Escape')
                page.wait_for_function('cuiGallery.exports.gallery_modal() === 0')
                assert page.evaluate('cuiGallery.exports.gallery_semantic(0,7)') == 1
                page.keyboard.press('Enter')
                page.wait_for_function('cuiGallery.exports.gallery_modal() === 1')
                page.keyboard.press('Tab')
                page.wait_for_timeout(50)
                assert page.evaluate('document.activeElement.id') == 'preview'
                page.keyboard.press('ArrowDown')
                page.keyboard.press('Enter')
                page.wait_for_function('cuiGallery.exports.gallery_modal() === 0')
                assert page.evaluate('cuiGallery.exports.gallery_semantic(0,7)') == 1
            page.evaluate('location.hash="Tabs"')
            page.wait_for_function('document.querySelector("#name").textContent==="Tabs" && cuiGallery.renderedComponent==="Tabs"')
            page.wait_for_timeout(80)
            canvas.focus()
            page.keyboard.press('Tab')
            page.keyboard.press('ArrowRight')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>{const e=cuiGallery.exports;return e.gallery_semantic(i,0)===8 && e.gallery_semantic(i,11) && new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_semantic_name(i),e.gallery_semantic_length(i)))==="Activity";}).some(Boolean)')
            control_change('tabs-manual', True)
            click_semantic('Overview', 8)
            page.keyboard.press('ArrowRight')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=semantic_index('Activity', 8))
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,11)', semantic_index('Overview', 8)) == 1
            page.keyboard.press('Enter')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,11)===1', arg=semantic_index('Activity', 8))
            control_change('tabs-manual', False)
            for variant in ['0','1','2','3','4']:
                control_change('tabs-variant', variant)
                heights = []
                for size in ['1','2','3','5']:
                    frame = page.evaluate('cuiGallery.frame')
                    control_change('design-size', size)
                    page.wait_for_function('(old)=>cuiGallery.frame>old', arg=frame)
                    heights.append(page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Overview', 8)))
                assert heights == sorted(heights) and heights[0] < heights[-1], (variant, heights)
            control_change('tabs-variant', '1')
            control_change('design-size', '3')
            for mode in ['1','2']:
                control_change('tabs-mode', mode)
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(1)>0')
                click_semantic('Reveal last tab', 1)
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,11)===1', arg=semantic_index('Audit history', 8))
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)>0')
                e = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Audit history', 8))
                viewport = page.evaluate('[2,3,4,5].map(f=>cuiGallery.exports.gallery_tabs_scroll(f))')
                axis = 1 if mode == '2' else 0
                assert e[axis] >= viewport[axis]-.2 and e[axis]+e[axis+2] <= viewport[axis]+viewport[axis+2]+.2
                click_semantic('Tab scrollbar', 32)
                page.keyboard.press('Home')
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)===0')
                page.keyboard.press('End')
                page.wait_for_function('Math.abs(cuiGallery.exports.gallery_tabs_scroll(0)-cuiGallery.exports.gallery_tabs_scroll(1))<.2')
                click_semantic('All tabs', 1)
                page.wait_for_function('document.querySelector(`#accessible [role=menu][aria-label="All tabs"]`)')
                page.keyboard.press('Home')
                page.keyboard.press('Enter')
                page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,11)===1', arg=semantic_index('Overview', 8))
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)===0')
                viewport = page.evaluate('[2,3,4,5].map(f=>cuiGallery.exports.gallery_tabs_scroll(f))')
                rect = canvas.bounding_box()
                page.mouse.move(rect['x']+viewport[0]+viewport[2]/2,rect['y']+viewport[1]+viewport[3]/2)
                page.mouse.wheel(120 if mode=='1' else 0,120 if mode=='2' else 0)
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)>0')
                click_semantic('Tab scrollbar', 32)
                page.keyboard.press('Home')
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)===0')
                bar = page.evaluate('(i)=>[1,2,3,4].map(f=>cuiGallery.exports.gallery_semantic(i,f))', semantic_index('Tab scrollbar', 32))
                page.mouse.move(rect['x']+bar[0]+min(bar[2]/2,3),rect['y']+bar[1]+min(bar[3]/2,3))
                page.mouse.down()
                page.mouse.move(rect['x']+bar[0]+bar[2]-2,rect['y']+bar[1]+bar[3]-2,steps=4)
                page.mouse.up()
                page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(0)>0')
            control_change('tabs-mode', '0')
            for name, expected in [('Dock', '2 tab regions'), ('Plot', '16.67')]:
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>document.querySelector("#name").textContent===name && cuiGallery.renderedComponent===name', arg=name)
                page.wait_for_timeout(80)
                box = canvas.bounding_box()
                bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(0,i+1))')
                page.mouse.click(box['x'] + bounds[0] + bounds[2]/2, box['y'] + bounds[1] + bounds[3]/2)
                texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
                page.wait_for_function('(expected)=>' + texts + '.some(s=>s.includes(expected))', arg=expected)
                assert 'base model' not in page.locator('#status').inner_text()
            page.evaluate('location.hash="Tooltip"')
            page.wait_for_function('document.querySelector("#name").textContent==="Tooltip" && cuiGallery.renderedComponent==="Tooltip"')
            page.mouse.move(*semantic_point('Hover or focus here', 1))
            texts = 'Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));})'
            page.wait_for_function(texts + '.some(s=>s.includes("floating tooltip"))')
            canvas.focus()
            page.keyboard.press('Escape')
            page.wait_for_function(texts + '.every(s=>!s.includes("floating tooltip"))')
            page.evaluate('location.hash="HoverCard"')
            page.wait_for_function('document.querySelector("#name").textContent==="HoverCard" && cuiGallery.renderedComponent==="HoverCard"')
            page.mouse.move(*semantic_point('Hover or focus here', 1))
            page.wait_for_function(texts + '.some(s=>s.includes("Alex Morgan"))')
            page.locator('header .brand').hover()
            page.locator('header .brand').focus()
            page.wait_for_function('cuiGallery.exports.gallery_hover_state(0)===0 && cuiGallery.exports.gallery_hover_state(1)===0')
            page.wait_for_function('cuiGallery.exports.gallery_hover_state(2)===0')
            page.wait_for_function(texts + '.every(s=>!s.includes("Alex Morgan"))')
            page.evaluate('location.hash="Checkbox"')
            page.wait_for_function('document.querySelector("#name").textContent==="Checkbox" && cuiGallery.renderedComponent==="Checkbox"')
            checkbox_index = lambda: semantic_index('Receive updates', 2)
            assert checkbox_index() is not None
            canvas.focus()
            # A keyboard-scrollable owner may precede the checkbox in tab order.
            for _ in range(3):
                before_tab = page.evaluate('cuiGallery.frame')
                page.keyboard.press('Tab')
                page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before_tab)
                if page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', checkbox_index()):
                    break
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,7)', checkbox_index()) == 1
            page.keyboard.press('Space')
            page.wait_for_function('(i)=>cuiGallery.exports.gallery_semantic(i,6) === 1', arg=checkbox_index())
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>cuiGallery.exports.gallery_command(i,0)).includes(5)')
            assert page.locator('#accessible [role=checkbox]').get_attribute('aria-checked') == 'true'
            control_change('checkbox-state', '2')
            page.wait_for_function('document.querySelector(`#accessible [role=checkbox]`).getAttribute("aria-checked")==="mixed"')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', checkbox_index()) == 2
            page.keyboard.press('Space')
            page.wait_for_function('document.querySelector(`#accessible [role=checkbox]`).getAttribute("aria-checked")==="true"')
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_command(i,0)===2).every(i=>!/[x✓]/.test(new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))))')
            glyph_widths = []
            for size in ['3','1','0','2']:
                control_change('control-size', size)
                assert page.locator('#accessible [role=checkbox]').count() == 1
                glyph_widths.append(page.evaluate('()=>{const e=cuiGallery.exports,i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===5);return i===undefined?0:e.gallery_command(i,3)}'))
            assert glyph_widths == sorted(glyph_widths) and len(set(glyph_widths)) == 4, glyph_widths
            control_change('choice-required', True)
            control_change('choice-invalid', True)
            assert page.locator('#accessible [role=checkbox]').get_attribute('aria-required') == 'true'
            assert page.locator('#accessible [role=checkbox]').get_attribute('aria-invalid') == 'true'
            control_change('choice-skip-tab', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,9)', checkbox_index()) == -1
            control_change('choice-skip-tab', False)
            control_change('disabled', True)
            before = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', checkbox_index())
            click_semantic('Receive updates', 2)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,8)', checkbox_index()) == before
            control_change('disabled', False)
            page.evaluate('location.hash="Radio"')
            page.wait_for_function('cuiGallery.renderedComponent==="Radio"')
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).filter(i=>cuiGallery.exports.gallery_command(i,0)===2).every(i=>!/[()*]/.test(new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))))')
            click_semantic('Priority', 4)
            page.wait_for_function('document.querySelector(`#accessible [role=radio][aria-label=Priority]`).getAttribute("aria-checked")==="true"')
            page.wait_for_function('document.querySelector(`#accessible [role=radio][aria-label=Standard]`).getAttribute("aria-checked")==="false"')
            assert page.locator('#accessible [role=radio][aria-checked=true]').count() == 1
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>cuiGallery.exports.gallery_command(i,0)).includes(5)')
            assert page.locator('#accessible [role=radio][aria-label=Priority]').get_attribute('aria-required') == 'true'
            assert page.locator('#accessible [role=radio][aria-label=Priority]').get_attribute('aria-invalid') == 'true'
            control_change('choice-skip-tab', True)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>cuiGallery.exports.gallery_semantic(i,9)).every(n=>n===-1)')
            control_change('choice-skip-tab', False)
            control_change('choice-required', False)
            control_change('choice-invalid', False)
            page.evaluate('location.hash="Switch"')
            page.wait_for_function('cuiGallery.renderedComponent==="Switch"')
            assert page.locator('#accessible [role=switch]').get_attribute('aria-checked') == 'true'
            control_change('switch-color', True)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>{const e=cuiGallery.exports;return e.gallery_command(i,0)===0&&[5,6,7].every((f,j)=>e.gallery_command(i,f)===[180,74,44][j]);})')
            assert page.evaluate('()=>{const e=cuiGallery.exports,c=document.querySelector("canvas"),s=c.width/c.clientWidth,i=Array.from({length:e.gallery_count()},(_,i)=>i).find(i=>e.gallery_command(i,0)===0&&[5,6,7].every((f,j)=>e.gallery_command(i,f)===[180,74,44][j]));if(i===undefined)return false;const x=Math.floor((e.gallery_command(i,1)+5)*s),y=Math.floor((e.gallery_command(i,2)+e.gallery_command(i,4)/2)*s),p=c.getContext("2d").getImageData(x,y,1,1).data;return Math.abs(p[0]-180)<3&&Math.abs(p[1]-74)<3&&Math.abs(p[2]-44)<3;}')
            control_change('switch-side', True)
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>{const e=cuiGallery.exports;return e.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))==="Notifications"&&e.gallery_command(i,1)<e.gallery_semantic(0,1)+e.gallery_semantic(0,3)/2;})')
            click_semantic('Notifications', 3)
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(1)===0')
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(0)===0')
            assert page.locator('#accessible [role=switch]').get_attribute('aria-checked') == 'false'
            page.emulate_media(reduced_motion='reduce')
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(2)===0')
            click_semantic('Notifications', 3)
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(1)>0')
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(0)') == page.evaluate('cuiGallery.exports.gallery_control_stats(1)')
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(2)') == 0
            page.emulate_media(reduced_motion='no-preference')
            page.evaluate('location.hash="Toggle"')
            page.wait_for_function('cuiGallery.renderedComponent==="Toggle"')
            assert page.locator('#accessible [role=toolbar][aria-label="Formatting options"]').count() == 1
            assert page.locator('#accessible [role=toolbar][aria-label="Formatting options"]').get_attribute('aria-orientation') == 'horizontal'
            assert page.evaluate('()=>document.querySelector("canvas").style.cursor===["default","pointer","text","ew-resize","ns-resize","move","not-allowed"][cuiGallery.exports.gallery_cursor()]')
            assert page.locator('#accessible button[aria-label="Bold"]').get_attribute('aria-pressed') == 'true'
            click_semantic('Pin this item', 1)
            page.wait_for_function('document.querySelector(`#accessible button[aria-label="Pin this item"]`).getAttribute("aria-pressed")==="true"')
            click_semantic('Italic', 1)
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(4)===0&&cuiGallery.exports.gallery_control_stats(5)===1')
            control_change('toggle-selection', '1')
            click_semantic('Underline', 1)
            page.wait_for_function('cuiGallery.exports.gallery_control_stats(5)===1&&cuiGallery.exports.gallery_control_stats(6)===1')
            control_change('toggle-segmented', True)
            control_change('toggle-variant', '1')
            assert page.locator('#accessible button[aria-label="Underline"]').get_attribute('aria-pressed') == 'true'
            control_change('disabled', True)
            click_semantic('Bold', 1)
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(4)') == 0
            control_change('disabled', False)
            control_change('toggle-selection', '0')
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(5)') == 1
            assert page.evaluate('cuiGallery.exports.gallery_control_stats(6)') == 0
            page.evaluate('location.hash="Slider"')
            page.wait_for_function('document.querySelector("#name").textContent==="Slider" && cuiGallery.renderedComponent==="Slider"')
            page.wait_for_timeout(60)
            canvas.focus()
            page.keyboard.press('Tab')
            # Typed Single has a Group before its thumb; assert the actual
            # controlled owner and rendered slider, rather than a semantic index.
            initial = page.evaluate('cuiGallery.exports.gallery_slider_stats(1)')
            thumb = page.locator('#accessible').get_by_role('slider', name='Selection end')
            rendered = float(thumb.input_value())
            page.keyboard.press('ArrowRight')
            page.wait_for_function("""([owner, painted]) => {
                const thumb = document.querySelector('#accessible input[type=range][aria-label="Selection end"]');
                return cuiGallery.exports.gallery_slider_stats(1) === owner + 1 && thumb &&
                    thumb.valueAsNumber > painted;
            }""", arg=[initial, rendered])
            page.evaluate('location.hash="Input"')
            page.wait_for_function('document.querySelector("#name").textContent==="Input" && cuiGallery.renderedComponent==="Input"')
            page.wait_for_timeout(60)
            canvas.focus()
            page.keyboard.press('Tab')
            page.keyboard.type('Z')
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>{let e=cuiGallery.exports;return new TextDecoder().decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));}).some(s=>s.includes("Z"))')
            page.keyboard.press('Control+a')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(0)===0')
            before_typing = page.evaluate('Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_input_selection(i))')
            page.keyboard.type('Selection test')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===14')
            page.keyboard.press('Control+z')
            # Adjacent interactive typing is one Undo group, including a replacement.
            page.wait_for_function('(before)=>before.every((value,i)=>cuiGallery.exports.gallery_input_selection(i)===value)', arg=before_typing)
            page.keyboard.press('Control+y')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===14')
            page.keyboard.press('Control+ArrowLeft')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===10')
            page.keyboard.press('Control+ArrowLeft')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(1)===0')
            page.keyboard.press('Control+Shift+ArrowRight')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(0)===0&&cuiGallery.exports.gallery_input_selection(1)===9')
            page.keyboard.press('Control+Home')
            page.keyboard.press('Control+Delete')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===5')
            page.keyboard.press('Control+z')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===14')
            page.keyboard.press('Control+End')
            page.keyboard.press('Control+Backspace')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===10')
            page.keyboard.press('Control+z')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(2)===14')
            page.keyboard.press('Control+Home')
            page.keyboard.press('Control+Shift+ArrowRight')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(0)===0&&cuiGallery.exports.gallery_input_selection(1)===9')
            # Source single-line Input consumes vertical keys without moving selection.
            vertical_selection = page.evaluate('Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_input_selection(i))')
            for key in ['Shift+ArrowDown', 'ArrowUp', 'ArrowDown']:
                before_vertical = page.evaluate('cuiGallery.frame')
                page.keyboard.press(key)
                page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before_vertical)
                assert page.evaluate('Array.from({length:3},(_,i)=>cuiGallery.exports.gallery_input_selection(i))') == vertical_selection, key
            bounds = page.evaluate('Array.from({length:4},(_,i)=>cuiGallery.exports.gallery_semantic(0,i+1))')
            rectangle = canvas.bounding_box()
            y = rectangle['y'] + bounds[1] + bounds[3] - 16
            page.mouse.move(rectangle['x']+bounds[0]+12, y)
            page.mouse.down()
            page.mouse.move(rectangle['x']+bounds[0]+100, y, steps=8)
            page.mouse.up()
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(0)!==cuiGallery.exports.gallery_input_selection(1)')
            page.keyboard.type('Q')
            page.wait_for_function('cuiGallery.exports.gallery_input_selection(0)===cuiGallery.exports.gallery_input_selection(1)')
            control_change('input-mode', '1')
            page.wait_for_function('document.querySelector("#accessible [role=textbox]")?.getAttribute("aria-readonly")==="true"')
            length = page.evaluate('cuiGallery.exports.gallery_input_selection(2)')
            canvas.focus()
            page.keyboard.type('R')
            page.wait_for_timeout(50)
            assert page.evaluate('cuiGallery.exports.gallery_input_selection(2)') == length
            control_change('input-mode', '2')
            page.wait_for_function('document.querySelector("#accessible [role=textbox]")?.getAttribute("aria-invalid")==="true"')
            assert page.locator('#accessible [role=textbox]').get_attribute('aria-required') == 'true'
            assert page.locator('#accessible [role=textbox]').get_attribute('aria-readonly') == 'false'
            page.evaluate('location.hash="Questionnaire"')
            page.wait_for_function('document.querySelector("#name").textContent==="Questionnaire" && cuiGallery.renderedComponent==="Questionnaire"')
            assert page.locator('#preview-card').is_visible()
            assert not page.locator('#pending').is_visible()
            wait_semantic('Question 1 of 2', 21)
            group = page.locator('#accessible [role="radiogroup"]')
            assert group.count() == 1
            assert group.locator('[role="radio"]').count() == 3
            assert group.locator('[role="radio"]').evaluate_all('(nodes)=>nodes.map(node=>[node.getAttribute("aria-posinset"),node.getAttribute("aria-setsize"),node.getAttribute("aria-description")])') == [
                ['1', '3', 'Portable desktop UI'], ['2', '3', 'Browse the CUI catalog'], ['3', '3', 'Try a focused example']]
            assert group.evaluate('(node)=>node.parentElement.getAttribute("role")') == 'group'
            control_change('questionnaire-custom', True)
            assert page.locator('#questionnaire-custom').is_checked()
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))).filter(text=>text==="Custom content slot").length') == 3
            assert page.evaluate('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>cuiGallery.exports.gallery_command(i,0)).filter(type=>type===5).length') >= 3
            assert group.locator('[role="radio"]').count() == 3
            assert group.locator('[role="radio"]').first.get_attribute('aria-label') == 'Build a native app'
            click_semantic('Build a native app', 4)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===1')
            wait_semantic('Question 2 of 2', 21)
            click_semantic('Start over', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===0&&cuiGallery.exports.gallery_questionnaire_stats(8)===0')
            control_change('questionnaire-custom', False)
            click_semantic('Next', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(7)===1')
            wait_semantic('This question is required', 18)
            click_semantic('Build a native app', 4)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===1')
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(8)') == 1
            wait_semantic('Question 2 of 2', 21)
            skip_before_error = page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,2)', semantic_index('Skip', 1))
            click_semantic('Submit', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(7)===2')
            wait_semantic('Answer or skip this question', 18)
            skip_after_error = page.evaluate('(index)=>cuiGallery.exports.gallery_semantic(index,2)', semantic_index('Skip', 1))
            assert skip_after_error > skip_before_error, (skip_before_error, skip_after_error)
            click_semantic('Skip', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(1)===1&&cuiGallery.exports.gallery_questionnaire_stats(6)===1')
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(5)') == 1
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(11)') == 2
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))).includes("Responses submitted")')
            click_semantic('Start over', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===0&&cuiGallery.exports.gallery_questionnaire_stats(1)===0')
            control_change('design-size', '1')
            xs = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Explore components', 4))
            control_change('design-size', '5')
            large = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,4)', semantic_index('Explore components', 4))
            assert large > xs, (xs, large)
            control_change('questionnaire-numbers', True)
            assert page.locator('#questionnaire-numbers').is_checked()
            canvas.focus()
            page.keyboard.press('Tab')
            page.keyboard.press('ArrowRight')
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(2)') == 0
            click_semantic('Explore components', 4)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===1')
            wait_semantic('Your note', 6)
            click_semantic('Your note', 6)
            page.wait_for_function('(index)=>cuiGallery.exports.gallery_semantic(index,7)===1', arg=semantic_index('Your note', 6))
            page.keyboard.type('Portable app')
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(12)===12')
            click_semantic('Submit', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(1)===1&&cuiGallery.exports.gallery_questionnaire_stats(6)===2')
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(11)') == 1
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_command(i,0)===2&&new TextDecoder().decode(new Uint8Array(cuiGallery.exports.memory.buffer,cuiGallery.exports.gallery_command_text(i),cuiGallery.exports.gallery_command_length(i)))==="Responses submitted")')
            click_semantic('Start over', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===0&&cuiGallery.exports.gallery_questionnaire_stats(9)===0&&cuiGallery.exports.gallery_questionnaire_stats(1)===0')
            wait_semantic('Question 1 of 2', 21)
            control_change('questionnaire-numbers', False)
            canvas.focus()
            page.evaluate('(i)=>cuiGallery.exports.gallery_focus(i)', semantic_index('Build a native app', 4))
            page.keyboard.press('b')
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(9)===1&&cuiGallery.exports.gallery_questionnaire_stats(0)===1')
            wait_semantic('Question 2 of 2', 21)
            click_semantic('Start over', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(0)===0&&cuiGallery.exports.gallery_questionnaire_stats(9)===0')
            wait_semantic('Question 1 of 2', 21)
            control_change('questionnaire-numbers', True)
            canvas.focus()
            page.evaluate('(i)=>cuiGallery.exports.gallery_focus(i)', semantic_index('Build a native app', 4))
            before_composition = page.evaluate('cuiGallery.frame')
            page.evaluate('document.querySelector("canvas").dispatchEvent(new KeyboardEvent("keydown",{key:"2",isComposing:true,bubbles:true}))')
            page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before_composition)
            assert page.evaluate('cuiGallery.exports.gallery_key_stats(4)') == 1
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(9)') == 0
            page.keyboard.press('2')
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(9)===1&&cuiGallery.exports.gallery_questionnaire_stats(0)===1')
            wait_semantic('Your note', 6)
            click_semantic('Your note', 6)
            page.wait_for_function('(index)=>cuiGallery.exports.gallery_semantic(index,7)===1', arg=semantic_index('Your note', 6))
            page.evaluate('document.querySelector("#cui-ime-input").dispatchEvent(new CompositionEvent("compositionstart",{bubbles:true}))')
            before_composition = page.evaluate('cuiGallery.frame')
            page.evaluate('document.querySelector("canvas").dispatchEvent(new KeyboardEvent("keydown",{key:"e",isComposing:true,bubbles:true}))')
            page.wait_for_function('(before)=>cuiGallery.frame>before', arg=before_composition)
            assert page.evaluate('cuiGallery.exports.gallery_questionnaire_stats(12)') == 0
            page.evaluate('document.querySelector("#cui-ime-input").dispatchEvent(new CompositionEvent("compositionend",{data:"é",bubbles:true}))')
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(12)===2')
            click_semantic('Submit', 1)
            page.wait_for_function('cuiGallery.exports.gallery_questionnaire_stats(1)===1&&cuiGallery.exports.gallery_questionnaire_stats(6)===3')
            click_semantic('Start over', 1)
            control_change('disabled', True)
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,5)', semantic_index('Build a native app', 4)) == 1
            control_change('disabled', False)
            page.screenshot(path='/tmp/cui-web-questionnaire.png')
            page.locator('#search').fill('button')
            assert 0 < page.locator('#catalog a').count() < len(baseline | extensions)
            page.locator('#search').fill('')
            page.set_viewport_size({'width': 390, 'height': 844})
            page.locator('#menu').click()
            assert page.locator('#sidebar').is_visible()
            page.locator('#catalog a', has_text='Button').first.click()
            page.wait_for_function('document.querySelector("#name").textContent==="Button" && cuiGallery.renderedComponent==="Button"')
            page.wait_for_timeout(100)
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
            overflow = []
            for name in page.evaluate('Object.keys(cuiGallery.stories)'):
                page.evaluate('(name)=>location.hash=name', name)
                page.wait_for_function('(name)=>document.querySelector("#name").textContent===name && cuiGallery.renderedComponent===name', arg=name)
                page.wait_for_timeout(40)
                bad = page.evaluate("""()=>{
                    const e=cuiGallery.exports,canvas=document.querySelector('canvas'),clips=[],bad=[];
                    const intersect=(a,b)=>[Math.max(a[0],b[0]),Math.max(a[1],b[1]),Math.min(a[2],b[2]),Math.min(a[3],b[3])];
                    for(let i=0;i<e.gallery_count();i++){
                        const type=e.gallery_command(i,0),x=e.gallery_command(i,1),y=e.gallery_command(i,2),w=e.gallery_command(i,3),h=e.gallery_command(i,4),rect=[x,y,x+w,y+h];
                        if(type===3){clips.push(clips.length?intersect(rect,clips.at(-1)):rect);continue;}
                        if(type===4){clips.pop();continue;}
                        if(type!==2)continue;
                        const visible=clips.length?intersect(rect,clips.at(-1)):rect;
                        if(visible[2]<=visible[0]||visible[3]<=visible[1])continue;
                        if(visible[0]<-1||visible[1]<-1||visible[2]>canvas.clientWidth+1||visible[3]>canvas.clientHeight+1)bad.push(visible);
                    }
                    return bad;
                }""")
                if bad:
                    overflow.append((name, bad))
                assert page.evaluate('document.documentElement.scrollWidth <= innerWidth'), name
            assert not overflow, overflow
            page.evaluate('location.hash="DataTable"')
            page.wait_for_function('cuiGallery.renderedComponent==="DataTable"')
            control_change('table-pin', '1')
            page.wait_for_timeout(50)
            index = semantic_index('Name')
            fixed_x = page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', index)
            canvas.scroll_into_view_if_needed()
            rectangle = canvas.bounding_box()
            page.mouse.move(rectangle['x']+200,rectangle['y']+120)
            page.mouse.wheel(120,0)
            page.wait_for_function('Array.from({length:cuiGallery.exports.gallery_semantic_count()},(_,i)=>i).some(i=>cuiGallery.exports.gallery_semantic(i,17)&&cuiGallery.exports.gallery_semantic(i,18)>0)')
            assert page.evaluate('(i)=>cuiGallery.exports.gallery_semantic(i,1)', semantic_index('Name')) == fixed_x
            page.evaluate('location.hash="Button"')
            page.wait_for_timeout(100)
            page.wait_for_function('document.querySelector("#name").textContent==="Button" && cuiGallery.renderedComponent==="Button"')
            page.wait_for_timeout(50)
            page.screenshot(path=str(root / 'browser-mobile.png'))
            page.evaluate('location.hash="%"')
            page.wait_for_timeout(60)
            assert page.locator('#name').inner_text() == 'Button'
            verify_pagination_custom_size(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_pagination_paint(browser, f'http://127.0.0.1:{server.server_port}/cui/')
            verify_pagination_tooltips(page)
            assert not errors, errors
            # Direct project-Pages URLs must initialize CUI, survive reloads and
            # expose accurate share metadata without relying on fragment rendering.
            shared = browser.new_page(viewport={'width':1280,'height':900})
            for path, name in [('components/checkbox/','Checkbox'),('components/root-view/','Root View')]:
                shared.goto(f'http://127.0.0.1:{server.server_port}/cui/{path}')
                shared.wait_for_function('name=>window.cuiGallery?.renderedComponent===name', arg=name)
                assert shared.locator('meta[property="og:title"]').get_attribute('content') == name+' · CUI'
                assert shared.locator('link[rel=canonical]').get_attribute('href').endswith('/cui/'+path)
                assert shared.evaluate("new URL('gallery.wasm',document.baseURI).pathname") == '/cui/gallery.wasm'
                shared.reload()
                shared.wait_for_function('name=>window.cuiGallery?.renderedComponent===name', arg=name)
            shared.goto(f'http://127.0.0.1:{server.server_port}/cui/docs/start-here/')
            shared.wait_for_function("document.querySelector('#docs-page').hidden===false && window.cuiGallery")
            assert shared.locator('link[rel=canonical]').get_attribute('href').endswith('/cui/docs/start-here/')
            shared.close()
            static_context = browser.new_context(java_script_enabled=False)
            static = static_context.new_page()
            static.goto(f'http://127.0.0.1:{server.server_port}/cui/components/checkbox/')
            assert static.locator('meta[property="og:title"]').get_attribute('content') == 'Checkbox · CUI'
            assert static.locator('noscript').get_by_role('heading', name='Checkbox', exact=True).is_visible()
            static.locator('noscript').get_by_role('link', name='Full site index').click()
            site_index = static.locator('noscript #static-index')
            site_index.locator('summary').click()
            site_index.get_by_role('link', name='Radio', exact=True).click()
            assert static.locator('noscript').get_by_role('heading', name='Radio', exact=True).is_visible()
            static.goto(f'http://127.0.0.1:{server.server_port}/cui/docs/start-here/')
            assert static.locator('noscript pre code').count() > 0
            static_context.close()
            browser.close()
            print('PASS: 78 baseline catalog entries plus Video extension, complete real WASM stories, Speech/Chart/TextView/Root/Command/Settings/Carousel interactions, Sidebar/Textarea interactions, controlled form validation, surface focus/dismissal, split-button actions, table interactions, themes, search, 390px layout, /cui/ hosting')
    finally:
        server.shutdown()
        server.server_close()

if __name__ == '__main__':
    main()
