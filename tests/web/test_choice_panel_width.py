#!/usr/bin/env -S uv run --script
# /// script
# dependencies = ["playwright==1.58.0"]
# ///
"""Verify choice geometry, input and targeted accessibility in the WASM gallery."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading

from playwright.sync_api import expect, sync_playwright
from test_questionnaire_progress_gallery import compile_usage
from test_touch_components import Audit, SNAPSHOT, tree_touch_scroll


class Handler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def press(audit, target, touch, rx=.5):
    point = audit.point(target, rx=rx)
    if touch:
        audit.dispatch('touchStart', [point])
        audit.dispatch('touchEnd', [])
    else:
        audit.page.mouse.click(point['x'], point['y'])
        audit.page.wait_for_function('!cuiGallery.exports.gallery_error()')


def modal(audit, visible):
    audit.page.wait_for_function('(visible)=>cuiGallery.exports.gallery_modal()===visible',
                                 arg=int(visible))


def row_span(row, panel, left, right):
    x, _, width, _ = row['f'][1:5]
    px, _, panel_width, _ = panel['f'][1:5]
    assert abs(x - px - left) < 1 and abs(px + panel_width - x - width - right) < 1, (
        row['name'], row['f'][1:5], panel['f'][1:5], left, right)


def row_paint(audit, row):
    audit.page.wait_for_function('''bounds=>{
        const e=cuiGallery.exports;
        return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>
            e.gallery_command(i,0)===0 && bounds.every((edge,j)=>
                Math.abs(e.gallery_command(i,j+1)-edge)<.5));
    }''', arg=row['f'][1:5])


def drawn_label(audit, label):
    audit.page.wait_for_function(r'''label=>{
        const e=cuiGallery.exports,d=new TextDecoder();
        const painted=Array.from({length:e.gallery_count()},(_,i)=>i)
            .filter(i=>e.gallery_command(i,0)===2)
            .map(i=>d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                         e.gallery_command_length(i))))
            .join(' ').trim().replace(/\s+/g,' ');
        return (' '+painted+' ').includes(' '+label+' ');
    }''', arg=label)


def invoke_option(audit, name):
    option = audit.page.locator('#accessible').get_by_role('option', name=name, exact=True)
    option.evaluate('(option) => option.click()')
    modal(audit, False)


def select(audit, touch):
    audit.route('Select')
    trigger = audit.target('Delivery', 1)
    assert audit.page.evaluate('''([top,height])=>{
        const e=cuiGallery.exports,d=new TextDecoder();
        return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>
            e.gallery_command(i,0)===2 &&
            d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                   e.gallery_command_length(i)))==='Select a service' &&
            Math.abs(e.gallery_command(i,2)+e.gallery_command(i,4)/2-top-height/2)<1);
    }''', [trigger['f'][2], trigger['f'][4]])
    press(audit, trigger, touch)
    modal(audit, True)
    panel = audit.target('Delivery', 13)
    standard = audit.target('Standard', 14)
    priority = audit.target('Priority', 14)
    row_span(standard, panel, 4, 4)
    row_span(priority, panel, 4, 4)
    row_paint(audit, standard)
    if touch:
        press(audit, priority, touch, rx=.97)
    else:
        audit.page.keyboard.press('ArrowDown')
        row_paint(audit, priority)
        audit.page.keyboard.press('Enter')
    modal(audit, False)
    drawn_label(audit, 'Priority')
    press(audit, audit.target('Delivery', 1), touch)
    modal(audit, True)
    assert audit.target('Priority', 14)['f'][11] == 1
    if touch:
        audit.page.keyboard.press('Escape')
        modal(audit, False)
    else:
        unavailable = audit.page.locator('#accessible').get_by_role(
            'option', name='Unavailable', exact=True)
        assert unavailable.is_disabled()
        unavailable.evaluate('(option) => option.click()')
        modal(audit, True)
        index = audit.target('Standard', 14)['i']
        standard = audit.page.locator('#accessible').get_by_role('option', name='Standard', exact=True)
        standard.evaluate('(option) => option.focus()')
        audit.page.wait_for_function('i => cuiGallery.exports.gallery_semantic(i,7) === 1',
                                     arg=index)
        assert audit.target('Priority', 14)['f'][11] == 1
        audit.page.keyboard.press('Enter')
        modal(audit, False)
        drawn_label(audit, 'Standard')
        press(audit, audit.target('Delivery', 1), touch)
        modal(audit, True)
        invoke_option(audit, 'Priority')
        drawn_label(audit, 'Priority')


def combobox(audit, touch):
    audit.route('Combobox')
    field = audit.target('Find a fruit', 6)
    press(audit, field, touch, rx=.1)
    modal(audit, True)
    page = audit.page
    proxy = page.locator('#cui-ime-input')
    mirror = page.locator('#accessible')
    apple = mirror.get_by_role('option', name='Apple', exact=True)
    apricot = mirror.get_by_role('option', name='Apricot', exact=True)
    expect(proxy).to_be_focused()
    expect(proxy).to_have_role('combobox')
    expect(proxy).to_have_accessible_name('Find a fruit')
    expect(proxy).to_have_attribute('aria-autocomplete', 'list')
    expect(proxy).to_have_attribute('aria-expanded', 'true')
    expect(proxy).to_have_attribute('aria-activedescendant', apple.get_attribute('id'))
    assert proxy.evaluate('element => document.getElementById(element.getAttribute("aria-controls")).contains(document.getElementById(element.getAttribute("aria-activedescendant")))')
    expect(mirror.locator('[role="combobox"][aria-hidden="true"]')).to_have_count(1)
    panel = audit.target('Find a fruit', 13)
    first = audit.target('Apple', 14)
    second = audit.target('Apricot', 14)
    row_span(first, panel, 4, 4)
    row_span(second, panel, 4, 4)
    row_paint(audit, first)
    if touch:
        press(audit, second, touch, rx=.97)
    else:
        audit.page.keyboard.press('ArrowDown')
        row_paint(audit, second)
        expect(proxy).to_have_attribute('aria-activedescendant', apricot.get_attribute('id'))
        audit.page.keyboard.press('Enter')
    modal(audit, False)
    press(audit, audit.target('Find a fruit', 6), touch, rx=.1)
    modal(audit, True)
    assert audit.target('Apricot', 14)['f'][11] == 1
    if touch:
        audit.page.keyboard.press('Escape')
        modal(audit, False)
    else:
        invoke_option(audit, 'Apple')
        press(audit, audit.target('Find a fruit', 6), touch, rx=.1)
        modal(audit, True)
        assert audit.target('Apple', 14)['f'][11] == 1
        audit.page.keyboard.press('Escape')
        modal(audit, False)

    expect(proxy).to_be_focused()
    expect(proxy).to_have_attribute('aria-expanded', 'false')
    assert proxy.get_attribute('aria-controls') is None
    assert proxy.get_attribute('aria-activedescendant') is None
    page.keyboard.type('ap')
    expect(proxy).to_have_value('ap')
    expect(proxy).to_have_attribute('aria-expanded', 'true')
    page.keyboard.type('zz')
    expect(proxy).to_have_value('apzz')
    expect(apple).to_have_count(0)
    assert proxy.get_attribute('aria-activedescendant') is None
    page.keyboard.press('Escape')
    expect(proxy).to_have_attribute('aria-expanded', 'false')
    expect(proxy).to_have_value('apzz')
    page.keyboard.press('Control+a')
    page.keyboard.type('ban')
    expect(proxy).to_have_value('ban')
    page.keyboard.press('Control+a')
    page.keyboard.insert_text('Pêche')
    expect(proxy).to_have_value('Pêche')
    option = mirror.get_by_role('option', name='Pêche blanche', exact=True)
    expect(option).to_have_attribute('aria-posinset', '1')
    expect(option).to_have_attribute('aria-setsize', '1')
    expect(proxy).to_have_attribute('aria-activedescendant', option.get_attribute('id'))
    document = audit.session.send('DOM.getDocument')['root']['nodeId']
    node = audit.session.send('DOM.querySelector', {'nodeId': document, 'selector': '#cui-ime-input'})
    combo = audit.session.send('Accessibility.getPartialAXTree', node)['nodes'][0]
    props = {prop['name']: prop['value'] for prop in combo['properties']}
    assert combo['role']['value'] == 'combobox' and combo['value']['value'] == 'Pêche'
    assert props['activedescendant']['relatedNodes'][0]['idref'] == option.get_attribute('id')


def list_keyboard_pages(audit, touch):
    audit.route('List')
    page = audit.page
    expect(page.locator('#scrollbar-policy')).to_be_hidden()
    audit.configure('list-bounded', True)
    expect(page.locator('#scrollbar-policy')).to_be_visible()
    audit.configure('scrollbar-policy', 2)  # Hidden
    mirror = page.locator('#accessible')
    expect(mirror.get_by_role('scrollbar')).to_have_count(0)
    standard = mirror.get_by_role('option', name='Standard', exact=True)
    weekend = mirror.get_by_role('option', name='Weekend', exact=True)
    expect(weekend).to_have_count(0)
    press(audit, audit.target('Standard', 14), touch)
    expect(standard).to_have_attribute('aria-selected', 'true')
    page.keyboard.press('PageDown')
    expect(standard).to_have_count(0)
    expect(weekend).to_have_attribute('aria-posinset', '5')
    expect(weekend).to_have_attribute('aria-setsize', '12')
    expect(weekend).to_have_attribute('aria-selected', 'false')
    assert audit.target('Weekend', 14)['f'][7]
    page.keyboard.press('PageUp')
    expect(standard).to_have_attribute('aria-selected', 'true')
    assert audit.target('Standard', 14)['f'][7]
    audit.configure('list-bounded', False)
    expect(page.locator('#scrollbar-policy')).to_be_hidden()
    audit.configure('scrollbar-policy', 0)


def choice_scoped_rows(audit, touch):
    page = audit.page
    examples = [('List', None, 'Standard', 'Priority'),
                ('Select', 'Delivery', 'Standard', 'Priority'),
                ('Combobox', 'Find a fruit', 'Apple', 'Apricot')]
    for component, trigger, first, second in examples:
        audit.route(component)
        trigger_role = 6 if component == 'Combobox' else 1
        caption = None
        if component == 'Select':
            button = page.locator('#accessible').get_by_role('button', name=trigger)
            caption = button.get_attribute('aria-description')
            assert caption
        if trigger:
            press(audit, audit.target(trigger, trigger_role), touch, rx=.2)
            modal(audit, True)
        before = audit.target(first, 14)['f']
        trigger_height = audit.target(trigger, trigger_role)['f'][4] if trigger else 0
        audit.configure('choice-typography', True)
        row = audit.target(first, 14)['f']
        assert row[3] == before[3] and row[4] > before[4] * 1.35, (component, before, row)
        assert 'cui_set_text_defaults_v2' in page.locator('#snippet').inner_text()
        labels = [first, caption] if caption else [first]
        typography = page.evaluate('''labels=>{
            const e=cuiGallery.exports, decoder=new TextDecoder();
            const styles = {};
            for(let i=0;i<e.gallery_count();i++){
                if(e.gallery_command(i,0)!==2)continue;
                const text=decoder.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                         e.gallery_command_length(i)));
                if(labels.includes(text))styles[text]=[e.gallery_command_family(i),e.gallery_command(i,11),
                                                      e.gallery_command(i,4),e.gallery_command(i,22)];
            }
            return styles;
        }''', labels)
        # The gallery starts with the named base token, which keeps its font size.
        assert typography == {label: [2, 16, 40, 2] for label in labels}, (component, typography)
        if trigger:
            assert audit.target(trigger, trigger_role)['f'][4] > trigger_height
        press(audit, audit.target(second, 14), touch)
        if trigger:
            modal(audit, False)
            press(audit, audit.target(trigger, trigger_role), touch, rx=.2)
            modal(audit, True)
        option = page.locator('#accessible').get_by_role('option', name=second, exact=True)
        expect(option).to_have_attribute('aria-selected', 'true')
        expect(option).to_have_attribute('aria-posinset', '2')
        if component in ('List', 'Select'):
            expect(option).to_have_attribute('aria-setsize', '3')
        if component == 'Combobox':
            proxy = page.locator('#cui-ime-input')
            page.keyboard.press('Control+a')
            page.keyboard.type('ii')
            expect(proxy).to_have_value('ii')
            query = page.evaluate('''() => {
                const e = cuiGallery.exports, decoder = new TextDecoder();
                for (let i = 0; i < e.gallery_count(); i++) {
                    if (e.gallery_command(i, 0) !== 2) continue;
                    const text = decoder.decode(new Uint8Array(e.memory.buffer,
                        e.gallery_command_text(i), e.gallery_command_length(i)));
                    if (text === 'ii') return {
                        name: text, f: Array.from({length: 5}, (_, j) => e.gallery_command(i, j)),
                        family: e.gallery_command_family(i), size: e.gallery_command(i, 11),
                        weight: e.gallery_command(i, 22)
                    };
                }
                return null;
            }''')
            assert (query['family'], query['size'], query['f'][4], query['weight']) == (2, 16, 40, 2)
            press(audit, query, touch)
            page.wait_for_function('cuiGallery.exports.gallery_combobox_query_selection(1) === 1')
            page.keyboard.type('X')
            expect(proxy).to_have_value('iXi')
            page.keyboard.press('Control+a')
            page.keyboard.press('Backspace')
            expect(proxy).to_have_value('')
        audit.configure('choice-typography', False)
        assert audit.target(first, 14)['f'][4] == before[4]
        if trigger:
            page.keyboard.press('Escape')
            modal(audit, False)


def combobox_in_dialog(audit, touch):
    audit.route('Combobox')
    audit.configure('combobox-dialog', True)
    mirror = audit.page.locator('#accessible')
    dialog = mirror.get_by_role('dialog', name='Fruit selection')
    for multiple in (False, True):
        audit.configure('selection-mode', int(multiple))
        compile_usage(audit.page.locator('#snippet').inner_text())
        opener = 'Choose fruit in a dialog'
        press(audit, audit.target(opener, 1), touch)
        expect(dialog).to_have_attribute('aria-modal', 'true')
        field = 'Find fruits' if multiple else 'Find a fruit'
        panel = mirror.get_by_role('listbox', name=field, exact=True)
        press(audit, audit.target(field, 6), touch)
        expect(panel).to_have_count(1)
        expect(dialog).to_have_attribute('aria-modal', 'true')
        expect(mirror.get_by_role('button', name=opener, exact=True)).to_have_count(0)
        assert audit.target(field, 6)['f'][7]
        proxy = dialog.get_by_role('combobox', name=field, exact=True)
        expect(proxy).to_be_focused()
        audit.page.keyboard.press('Control+a')
        audit.page.keyboard.type('Ap')
        expect(panel.get_by_role('option', name='Apricot')).to_have_count(1)
        expect(panel.get_by_role('option', name='Banana')).to_have_count(0)

        audit.page.keyboard.press('Escape')
        expect(panel).to_have_count(0)
        expect(dialog).to_have_count(1)
        assert audit.target(field, 6)['f'][7]
        expect(proxy).to_have_value('Ap')
        audit.page.keyboard.press('Escape')
        expect(dialog).to_have_count(0)
        expect(audit.page.locator('canvas')).to_be_focused()
        assert audit.target(opener, 1)['f'][7]
    audit.configure('combobox-dialog', False)


def command(audit, touch):
    audit.route('Command')
    drawn_label(audit, 'Alt+O')
    if not touch:
        compile_usage(audit.page.locator('#snippet').inner_text())
    audit.configure('command-modal', True)
    # Capture the first accessible frame. Typing into the palette would otherwise
    # trigger another layout and conceal a stale opening width.
    audit.page.evaluate('''()=>{
        window.commandOpening = null;
        const e=cuiGallery.exports;
        const observer=new MutationObserver(()=>{
            if(e.gallery_command_palette_stats(8)!==1)return;
            const ids=Array.from({length:e.gallery_semantic_count()},(_,i)=>i);
            const width=role=>e.gallery_semantic(ids.find(i=>e.gallery_semantic(i,0)===role),3);
            window.commandOpening={dialog:width(17),list:width(13),row:width(14)};
            observer.disconnect();
        });
        observer.observe(document.querySelector('#accessible'),{childList:true,subtree:true});
    }''')
    press(audit, audit.target('Open command palette', 1), touch)
    audit.page.wait_for_function('window.commandOpening !== null')
    opening = audit.page.evaluate('window.commandOpening')
    assert opening['dialog'] > 0 and abs(opening['dialog'] - opening['list'] - 22) < 1, opening
    assert opening['row'] > 0 and abs(opening['list'] - opening['row'] - 18) < 1, opening
    drawn_label(audit, 'Alt+Shift+O')
    dialog = audit.target('Command palette', 17)
    field = audit.target('Command palette', 6)
    audit.page.keyboard.insert_text('\u00a0ACCÈS\u3000')
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(1)===1')
    audit.target('Copy path', 14)  # The French alias is a keyword, not the row label.
    audit.page.keyboard.press('Escape')
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===0')
    audit.page.keyboard.type('sw')
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(1)===1')
    row = audit.target('Switch workspace', 14)
    panel = audit.target(role=13)
    assert abs(dialog['f'][3] - panel['f'][3] -
               2 * (panel['f'][1] - dialog['f'][1])) < 1, (dialog, panel)
    assert field['f'][1] + field['f'][3] <= panel['f'][1] + panel['f'][3] + 1
    row_span(row, panel, 4, 14)
    row_paint(audit, row)
    if touch:
        press(audit, row, touch, rx=.97)
    else:
        audit.page.keyboard.press('Enter')
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(2)===1')
    audit.page.keyboard.press('Escape')  # Clear the query first.
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===0')
    if touch:
        audit.page.keyboard.type('open')
        audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(1)===1')
        drawn_label(audit, 'Alt+Shift+O')
        press(audit, audit.target('Open file', 14), touch)
    else:
        audit.page.keyboard.press('Enter')
    audit.page.wait_for_function('''cuiGallery.exports.gallery_command_palette_stats(2)===2 &&
        cuiGallery.exports.gallery_command_palette_stats(3)===1''')
    if not touch:
        audit.page.keyboard.press('Alt+Shift+O')
        audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(3)===2')
        assert audit.page.evaluate('cuiGallery.exports.gallery_command_palette_stats(2)') == 2
    else:
        audit.page.keyboard.press('Escape')
        audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(5)===0')
    audit.page.keyboard.press('Escape')
    audit.page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(8)===0')
    drawn_label(audit, 'Demo file opened')
    command_panes(audit, touch)
    command_owner_lifetime(audit, touch)
    command_scoped_text(audit, touch)
    command_surface_style(audit, touch)
    command_selection_semantics(audit, touch)


def command_panes(audit, touch):
    page = audit.page
    initial_viewport = page.viewport_size
    page.set_viewport_size({'width': 1280, 'height': 900})
    audit.configure('command-modal', False)
    stats = 'cuiGallery.exports.gallery_command_palette_stats(2)'
    confirmations = page.evaluate(stats)

    def first_layout(side_by_side, update, dialog=False):
        # Dimensions are not reflected in the mirror attributes. Observe its
        # synchronous update and read the C semantics from that same frame.
        page.evaluate(f'''([sideBySide,dialog])=>{{
            window.commandPaneLayout=null;
            const observer=new MutationObserver(()=>{{
                const nodes=({SNAPSHOT})();
                if(dialog && !nodes.some(node=>node.f[0]===17))return;
                const row=nodes.find(node=>node.f[0]===14 && node.name==='Switch workspace');
                const list=nodes.find(node=>node.f[0]===13);
                const details=nodes.find(node=>node.f[0]===9 && node.name==='Workspace details');
                if(!row||!list||!details)return;
                const beside=details.f[1]>list.f[1]+list.f[3];
                if(beside!==sideBySide)return;
                window.commandPaneLayout={{row:row.f,list:list.f,details:details.f}};
                observer.disconnect();
            }});
            observer.observe(document.querySelector('#accessible'),
                             {{attributes:true,childList:true,subtree:true}});
        }}''', [side_by_side, dialog])
        update()
        page.wait_for_function('window.commandPaneLayout !== null')
        return page.evaluate('window.commandPaneLayout')

    wide = first_layout(True, lambda: audit.configure('command-details', True))
    drawn_label(audit, 'Workspace details')
    if not touch:
        snippet = page.locator('#snippet').inner_text()
        assert 'cui_responsive_panes' in snippet
        compile_usage(snippet)
    narrow = first_layout(False, lambda: page.set_viewport_size({'width': 390, 'height': 844}))
    assert narrow['row'][4] > 1.2 * wide['row'][4], (wide, narrow)
    assert narrow['details'][2] >= narrow['list'][2] + narrow['list'][4], narrow
    # The List owns the inner geometry and the details card owns its outer box.
    list_inset = narrow['list'][1] - narrow['details'][1]
    assert 0 <= list_inset <= 2, narrow
    assert abs(narrow['details'][3] - narrow['list'][3] - 2 * list_inset) < 1, narrow
    assert page.evaluate(stats) == confirmations
    press(audit, audit.target('Switch workspace', 14), touch, rx=.85)
    page.wait_for_function(f'({stats})==={confirmations + 1}')
    restored = first_layout(True, lambda: page.set_viewport_size({'width': 1280, 'height': 900}))
    assert restored['row'][3:5] == wide['row'][3:5], (wide, restored)
    assert page.evaluate(stats) == confirmations + 1
    audit.configure('command-modal', True)
    trigger = audit.target('Open command palette', 1)
    opened = first_layout(True, lambda: press(audit, trigger, touch), dialog=True)
    dialog = audit.target('Command palette', 17)
    assert opened['row'][4] == wide['row'][4], (wide, opened)
    assert opened['details'][1] + opened['details'][3] < dialog['f'][1] + dialog['f'][3], opened
    page.keyboard.press('Escape')
    page.wait_for_function('cuiGallery.exports.gallery_command_palette_stats(8)===0')
    audit.configure('command-details', False)
    audit.configure('command-modal', False)
    page.set_viewport_size(initial_viewport)


def command_owner_lifetime(audit, touch):
    page = audit.page
    stats = 'cuiGallery.exports.gallery_command_palette_stats'
    confirms = page.evaluate(f'{stats}(2)')
    closes = page.evaluate(f'{stats}(9)')
    audit.configure('command-modal', True)
    if not touch:
        snippet = page.locator('#snippet').inner_text()
        assert 'cui_command_with_actions_v2' in snippet
        compile_usage(snippet)
    press(audit, audit.target('Open command palette', 1), touch)
    page.wait_for_function(f'{stats}(8)===1')
    page.keyboard.type('session')
    page.wait_for_function(f'{stats}(1)===1')
    if touch:
        press(audit, audit.target('Close palette session', 14), touch)
    else:
        page.keyboard.press('Enter')
    page.wait_for_function(f'{stats}(8)===0 && {stats}(9)==={closes + 1}')
    assert page.evaluate(f'{stats}(2)') == confirms
    drawn_label(audit, 'Palette session closed')

    press(audit, audit.target('Open command palette', 1), touch)
    page.wait_for_function(f'{stats}(8)===1 && {stats}(5)===0')
    page.locator('#accessible').get_by_role('option', name='Open file', exact=True).wait_for(
        state='attached')
    press(audit, audit.target('Open file', 14), touch)
    page.wait_for_function(f'{stats}(2)==={confirms + 1}')
    assert page.evaluate(f'{stats}(9)') == closes + 1
    page.keyboard.press('Escape')
    page.wait_for_function(f'{stats}(8)===0')
    audit.configure('command-modal', False)


def command_scoped_text(audit, touch):
    page = audit.page
    before = audit.target('Open file', 14)['f']
    input_before = audit.target('Command palette', 6)['f']
    stats = 'cuiGallery.exports.gallery_command_palette_stats(2)'
    confirms = page.evaluate(stats)
    audit.configure('command-large-text', True)
    if not touch:
        snippet = page.locator('#snippet').inner_text()
        assert 'cui_command_with_surfaces_v3' in snippet
        compile_usage(snippet)
    row = audit.target('Open file', 14)
    field = audit.target('Command palette', 6)['f']
    assert row['f'][3] == before[3] and row['f'][4] > before[4] * 1.35, (before, row)
    assert field[4] > input_before[4], (input_before, field)
    typography = page.evaluate('''() => {
        const e=cuiGallery.exports,d=new TextDecoder(),out={};
        for(let i=0;i<e.gallery_count();i++){
            if(e.gallery_command(i,0)!==2)continue;
            const text=d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                e.gallery_command_length(i)));
            if(['Open file','Workspace','Type a command or search...'].includes(text))
                out[text]=[e.gallery_command(i,11),e.gallery_command(i,4),
                           e.gallery_command_family(i)>>>0,e.gallery_command(i,22)];
        }
        return out;
    }''')
    assert typography == {
        'Open file': [24, 36, 2, 2],
        'Workspace': [15, 24, 0, 3],
        'Type a command or search...': [18, 29, 0, 0],
    }, typography
    assert page.evaluate(stats) == confirms
    point = audit.point(row, rx=.75, ry=.86)
    if touch:
        audit.dispatch('touchStart', [point])
        audit.dispatch('touchEnd', [])
    else:
        page.mouse.click(point['x'], point['y'])
    page.wait_for_function(f'({stats})==={confirms + 1}')
    # Search by the suffix that will disappear from the rendered mobile row.
    long_name = 'Copy workspace path to clipboard'
    query = 'clipboard'
    page.keyboard.type(query)
    # The unfiltered list may already expose this option outside the viewport.
    # Wait for the complete edit and its filtered frame before measuring paint.
    page.wait_for_function('''length => {
        const stats = cuiGallery.exports.gallery_command_palette_stats;
        return stats(5) === length && stats(1) === 1;
    }''', arg=len(query))
    option = page.locator('#accessible').get_by_role('option', name=long_name, exact=True)
    option.wait_for(state='attached')
    result = audit.target(long_name, 14)
    fitted = page.evaluate('''([x,y,width,height])=>{
        const e=cuiGallery.exports,d=new TextDecoder(),runs=[];
        for(let i=0;i<e.gallery_count();i++) {
            if(e.gallery_command(i,0)!==2 || e.gallery_command(i,11)!==24)continue;
            const top=e.gallery_command(i,2),left=e.gallery_command(i,1);
            if(top<y || top>=y+height || left<x || left>=x+width)continue;
            runs.push({text:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                                   e.gallery_command_length(i))),
                       top,
                       right:left+e.gallery_command(i,3)});
        }
        return runs;
    }''', result['f'][1:5])
    assert fitted and all(run['right'] <= result['f'][1] + result['f'][3] for run in fitted), fitted
    # The Canvas provider measures the natural line at 1.25 × 24px.
    centered_top = result['f'][2] + (result['f'][4] - 30) / 2
    assert all(abs(run['top'] - centered_top) < .01 for run in fitted), (fitted, result)
    displayed = ''.join(run['text'] for run in fitted)
    if touch:
        assert displayed.endswith('…') and long_name.startswith(displayed[:-1]), fitted
    else:
        assert displayed == long_name, fitted
    assert page.evaluate(stats) == confirms + 1
    page.keyboard.type(' nonexistent')
    page.wait_for_function('''() => {
        const e=cuiGallery.exports,d=new TextDecoder();
        if(e.gallery_command_palette_stats(1)!==0)return false;
        for(let i=0;i<e.gallery_count();i++){
            if(e.gallery_command(i,0)!==2 || e.gallery_command(i,11)!==18 ||
               e.gallery_command_family(i)!==2 || e.gallery_command(i,23)!==1)continue;
            if(d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                       e.gallery_command_length(i))).includes('No results'))return true;
        }
        return false;
    }''')
    page.keyboard.press('Escape')
    page.locator('#accessible').get_by_role('option', name='Open file', exact=True).wait_for(
        state='attached')
    audit.configure('command-large-text', False)
    assert audit.target('Open file', 14)['f'][3:5] == before[3:5]


def command_surface_style(audit, touch):
    page = audit.page
    before = audit.target('Open file', 14)['f'][1:5]
    audit.configure('command-surface-style', True)
    if not touch:
        snippet = page.locator('#snippet').inner_text()
        assert 'cui_command_with_surfaces_v2' in snippet
        compile_usage(snippet)
    paint = page.evaluate('''() => {
        const e=cuiGallery.exports;
        const commands=Array.from({length:e.gallery_count()},(_,i)=>i);
        const f=(i,a,b)=>Array.from({length:b-a},(_,j)=>e.gallery_command(i,a+j));
        const decoder = new TextDecoder();
        const title=i=>decoder.decode(new Uint8Array(
            e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)));
        return {
            fills:commands.filter(i=>e.gallery_command(i,0)===9).map(i=>f(i,1,5)),
            borders:commands.filter(i=>e.gallery_command(i,0)===1)
                .map(i=>({box:f(i,1,5),radii:f(i,13,17),edges:f(i,18,22)})),
            text:commands.filter(i=>e.gallery_command(i,0)===2&&e.gallery_command(i,25)===1)
                .map(i=>({title:title(i),axis:f(i,26,30),stops:f(i,30,41)}))
        };
    }''')
    fills = paint['fills']
    assert page.evaluate('cuiGallery.exports.gallery_draw_version()') == 2, audit.errors
    highlighted = audit.target(role=14, predicate=lambda s: s['f'][11])['f'][1:5]
    assert len(fills) == 3 and any(
        all(abs(a - b) < .5 for a, b in zip(box, highlighted)) for box in fills
    ), (fills, highlighted, audit.errors)
    assert paint['text'] and any(title['title'] for title in paint['text']), paint
    for title in paint['text']:
        x0, y0, x1, y1 = title['axis']
        assert x1 > x0 and y0 == y1 and title['stops'][0] == 2, title
        assert title['stops'][2:5] != title['stops'][7:10], title
    frame = next(border for border in paint['borders'] if border['edges'] == [2, 4, 2, 2])
    assert frame['radii'] == [14, 14, 10, 10]
    search = next(border['box'] for border in paint['borders']
                  if border['edges'] == [0, 0, 0, 2])
    panel = audit.target(role=13)['f'][1:5]
    assert abs(search[0] - frame['box'][0] - 2) < .5
    assert abs(search[2] - panel[2]) < .5 and search in fills
    assert page.evaluate('''([x,y,w]) => {
        const canvas=document.querySelector('canvas'), ctx=canvas.getContext('2d');
        const scale=canvas.width/canvas.getBoundingClientRect().width;
        const at=f=>Array.from(ctx.getImageData((x+w*f)*scale,(y+5)*scale,1,1).data);
        const left=at(.2),right=at(.8);
        return left[3]===255 && right[3]===255 &&
            left.slice(0,3).some((channel,i)=>Math.abs(channel-right[i])>=4);
    }''', search[:3]), fills
    stats = 'cuiGallery.exports.gallery_command_palette_stats(2)'
    confirms = page.evaluate(stats)
    press(audit, audit.target('Open file', 14), touch, rx=.94)
    page.wait_for_function(f'({stats})==={confirms + 1}')
    audit.configure('command-surface-style', False)
    assert page.evaluate('cuiGallery.exports.gallery_draw_version()') == 1
    assert audit.target('Open file', 14)['f'][1:5] == before


def command_selection_semantics(audit, touch):
    page = audit.page
    mirror = page.locator('#accessible')
    first = mirror.get_by_role('option', name='Open file', exact=True)
    second = mirror.get_by_role('option', name='Save file', exact=True)
    disabled = mirror.get_by_role('option', name='Disabled action', exact=True)
    selected = mirror.locator('[role="option"][aria-selected="true"]')
    proxy = page.locator('#cui-ime-input')

    def active_descendant(option):
        idref = option.get_attribute('id')
        expect(proxy).to_be_focused()
        expect(proxy).to_have_accessible_name('Command palette')
        expect(proxy).to_have_attribute('aria-activedescendant', idref)
        assert proxy.evaluate('''element => {
            const list = document.getElementById(element.getAttribute('aria-controls'));
            const active = document.getElementById(element.getAttribute('aria-activedescendant'));
            return list?.getAttribute('role') === 'listbox' && list.contains(active);
        }''')
        return idref

    expect(first).to_have_attribute('aria-selected', 'true')
    press(audit, audit.target('Command palette', 6), touch)
    active_descendant(first)
    page.keyboard.press('ArrowDown')
    expect(second).to_have_attribute('aria-selected', 'true')
    expect(first).to_have_attribute('aria-selected', 'false')
    expect(disabled).to_have_attribute('aria-selected', 'false')
    expect(selected).to_have_count(1)
    assert audit.target('Command palette', 6)['f'][7] == 1
    active = active_descendant(second)
    expect(mirror.locator('[role="textbox"][aria-hidden="true"]')).to_have_count(1)

    def ax_node(selector):
        document = audit.session.send('DOM.getDocument')['root']['nodeId']
        node = audit.session.send('DOM.querySelector', {'nodeId': document, 'selector': selector})
        return audit.session.send('Accessibility.getPartialAXTree', node)['nodes'][0]

    query = ax_node('#cui-ime-input')
    assert query['role']['value'] == 'textbox' and not query['ignored'], query
    props = {prop['name']: prop['value'] for prop in query['properties']}
    assert props['focused']['value'] and props['activedescendant']['relatedNodes'][0]['idref'] == active

    stats = 'cuiGallery.exports.gallery_command_palette_stats(2)'
    confirms = page.evaluate(stats)
    row = audit.target('Open file', 14)
    if touch:
        press(audit, row, True)
        page.wait_for_function(f'({stats})==={confirms + 1}')
    else:
        point = audit.point(row, rx=.25)
        page.mouse.move(point['x'], point['y'])
    expect(first).to_have_attribute('aria-selected', 'true')
    expect(second).to_have_attribute('aria-selected', 'false')
    expect(selected).to_have_count(1)
    active_descendant(first)
    assert page.evaluate(stats) == confirms + int(touch)

    page.keyboard.type('sw')
    expect(first).to_have_count(0)
    match = mirror.get_by_role('option', name='Switch workspace', exact=True)
    expect(match).to_have_attribute('aria-selected', 'true')
    expect(selected).to_have_count(1)
    active_descendant(match)
    expect(proxy).to_have_value('sw')
    page.keyboard.type('zz')
    expect(selected).to_have_count(0)
    expect(proxy).to_be_focused()
    expect(proxy).to_have_value('swzz')
    assert proxy.get_attribute('aria-activedescendant') is None
    page.keyboard.press('Escape')
    expect(first).to_have_attribute('aria-selected', 'true')
    expect(proxy).to_have_value('')
    active_descendant(first)
    page.locator('#disabled').focus()
    expect(proxy).to_have_count(0)
    assert mirror.locator('[aria-activedescendant]').count() == 0


def tabs_accessibility(audit):
    audit.route('Tabs')
    page = audit.page
    mirror = page.locator('#accessible')
    activity = mirror.get_by_role('tab', name='Activity', exact=True)
    overview = mirror.get_by_role('tab', name='Overview', exact=True)
    audit.configure('tabs-manual', True)
    target = audit.target('Activity', 8)
    activity.evaluate('e=>e.focus()')
    page.wait_for_function('i=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=target['i'])
    assert overview.get_attribute('aria-selected') == 'true'
    assert activity.get_attribute('aria-selected') == 'false'
    activity.evaluate('e=>e.click()')
    page.wait_for_function('i=>cuiGallery.exports.gallery_semantic(i,11)===1', arg=target['i'])
    assert 'Content for item 2' in audit.texts()

    audit.configure('tabs-manual', False)
    audit.configure('tabs-mode', 2)
    page.wait_for_function('cuiGallery.exports.gallery_tabs_scroll(1)>0')
    target = audit.target('Audit history', 8)
    viewport = audit.target('Tab viewport', 9)
    assert target['f'][2] >= viewport['f'][2] + viewport['f'][4]
    last = mirror.get_by_role('tab', name='Audit history', exact=True)
    last.evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="tab"][aria-label="Audit history"]'
    )?.getAttribute('aria-selected') === 'true' && cuiGallery.exports.gallery_tabs_scroll(0)>0''')
    panel = audit.target('Audit history', 11)
    canvas = page.locator('canvas').bounding_box()
    assert panel['f'][2] + panel['f'][4] <= canvas['height'], (panel, canvas)
    labels = audit.texts()
    assert 'Content for item 12' in labels, labels
    target = audit.target('Audit history', 8)
    assert target['f'][2] + target['f'][4] <= viewport['f'][2] + viewport['f'][4] + .5


def tabs_typography(audit):
    audit.route('Tabs')
    page = audit.page
    audit.configure('tabs-mode', 0)
    audit.configure('tabs-mode', 2)
    audit.configure('tabs-size', 0)
    audit.configure('tabs-variant', 1)
    initial = audit.target('Overview', 8)
    maximum = page.evaluate('cuiGallery.exports.gallery_tabs_scroll(1)')
    audit.configure('tabs-typography', True)
    styled = audit.target('Overview', 8)
    assert styled['id'] == initial['id'] and styled['f'][4] > initial['f'][4]
    assert page.evaluate('cuiGallery.exports.gallery_tabs_scroll(1)') > maximum
    assert styled['f'][11] == initial['f'][11]
    page.wait_for_function('''()=>{
        const e=cuiGallery.exports,d=new TextDecoder();
        return Array.from({length:e.gallery_count()},(_,i)=>i).some(i=>
            e.gallery_command(i,0)===2 &&
            d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                                   e.gallery_command_length(i)))==='Overview' &&
            e.gallery_command(i,4)===34 && e.gallery_command_family(i)===2 &&
            e.gallery_command(i,22)===2);
    }''')
    snippet = page.locator('#snippet')
    expect(snippet).to_contain_text('cui_set_text_defaults_v2')
    compile_usage(snippet.inner_text())
    audit.configure('tabs-typography', False)
    assert audit.target('Overview', 8)['f'][4] == initial['f'][4]
    assert page.evaluate('cuiGallery.exports.gallery_tabs_scroll(1)') == maximum


def tabs_reordering(audit):
    page = audit.page
    reorder = page.get_by_role('checkbox', name='Enable reordering')
    assert reorder.is_visible() and not reorder.is_checked()
    reorder.check()
    page.wait_for_function('document.querySelector("#snippet").textContent.includes("apply_workspace_tab_move")')
    compile_usage(page.locator('#snippet').inner_text())

    for mode in (0, 1, 2):
        audit.configure('tabs-mode', mode)
        activity = audit.target('Activity', 8)
        settings = audit.target('Settings', 8)
        axis = 2 if mode == 2 else 1
        assert activity['f'][axis] < settings['f'][axis]
        start = audit.point(activity)
        end = audit.point(settings, rx=.5 if mode == 2 else .75,
                          ry=.75 if mode == 2 else .5)
        page.mouse.click(start['x'], start['y'])
        page.wait_for_function('''() => document.querySelector(
            '#accessible [role="tab"][aria-label="Activity"]'
        )?.getAttribute('aria-selected') === 'true' ''')
        page.mouse.move(start['x'], start['y'])
        page.mouse.down()
        page.mouse.move(end['x'], end['y'], steps=5)
        page.mouse.up()
        page.wait_for_function(f'''([activity, settings, axis]) => {{
            const tabs = ({SNAPSHOT})();
            const from = tabs.find(tab => tab.id === activity && tab.f[0] === 8);
            const to = tabs.find(tab => tab.id === settings && tab.f[0] === 8);
            return from?.f[axis] > to?.f[axis] && from.f[11] === 1;
        }}''', arg=[activity['id'], settings['id'], axis])
        assert 'Content for item 2' in audit.texts()
        assert audit.target('Activity', 11)
        assert page.locator('#accessible').get_by_role('tab', name='Activity', exact=True).get_attribute('aria-selected') == 'true'
        point = audit.point(audit.target('Activity', 8))
        page.mouse.click(point['x'], point['y'])
        direction = 'Up' if mode == 2 else 'Left'
        assert f'Alt+Shift+{direction}' in page.locator('#preview-note').inner_text()
        page.keyboard.press(f'Alt+Shift+Arrow{direction}')
        page.wait_for_function(f'''([activity, settings, axis]) => {{
            const tabs = ({SNAPSHOT})();
            const from = tabs.find(tab => tab.id === activity && tab.f[0] === 8);
            const to = tabs.find(tab => tab.id === settings && tab.f[0] === 8);
            return from?.f[axis] < to?.f[axis] && from.f[7] === 1 && from.f[11] === 1;
        }}''', arg=[activity['id'], settings['id'], axis])
        assert audit.target('Activity', 11)

    reorder.uncheck()
    page.wait_for_function('!document.querySelector("#snippet").textContent.includes("apply_workspace_tab_move")')



def tabs_edge_autoscroll(audit):
    page = audit.page
    page.set_viewport_size({'width': 960, 'height': 840})
    audit.route('Tabs')
    audit.configure('tabs-mode', 0)
    audit.configure('tabs-reorder', True)
    for mode in (1, 2):
        audit.configure('tabs-mode', mode)
        axis = 2 if mode == 2 else 1
        tabs = sorted((row for row in audit.snapshot() if row['f'][0] == 8),
                      key=lambda row: row['f'][axis])
        source, last = tabs[0], tabs[-1]
        viewport = audit.target('Tab viewport', 9)
        assert last['f'][axis] >= viewport['f'][axis] + viewport['f'][axis + 2]
        start = audit.point(source)
        edge = audit.point(viewport, rx=.98 if mode == 1 else .5,
                           ry=.98 if mode == 2 else .5)
        page.mouse.move(start['x'], start['y'])
        page.mouse.down()
        page.mouse.move(edge['x'], edge['y'])
        page.wait_for_function("""() => {
            const e = cuiGallery.exports;
            return e.gallery_tabs_scroll(1) > 0 &&
                   e.gallery_tabs_scroll(0) === e.gallery_tabs_scroll(1);
        }""", timeout=6000)
        assert audit.value(source, axis) + audit.value(source, axis + 2) < viewport['f'][axis]
        assert page.evaluate("""([x,y,w,h,axis]) => {
            const e = cuiGallery.exports;
            return Array.from({length:e.gallery_count()}, (_,i) => i).some(i => {
                if(e.gallery_command(i,0) !== 0) return false;
                const [a,b,u,v] = [1,2,3,4].map(j => e.gallery_command(i,j));
                return (axis === 1 ? u === 2 && v > 8 : v === 2 && u > 8) &&
                       a >= x && a+u <= x+w && b >= y && b+v <= y+h;
            });
        }""", [*viewport['f'][1:5], axis])
        page.mouse.up()
        page.wait_for_function(f"""([source,last,axis]) => {{
            const tabs = ({SNAPSHOT})().filter(row => row.f[0] === 8);
            const moved = tabs.find(row => row.id === source);
            const previous = tabs.find(row => row.id === last);
            return moved?.f[axis] > previous?.f[axis] && moved.f[11] === 1;
        }}""", arg=[source['id'], last['id'], axis])
        assert audit.target(source['name'], 11)
    audit.configure('tabs-reorder', False)
    page.set_viewport_size({'width': 1280, 'height': 900})

def tree_accessibility(audit, touch):
    audit.route('Tree')
    page = audit.page
    mirror = page.locator('#accessible')
    branch = mirror.get_by_role('treeitem', name='src', exact=True)
    leaf = mirror.get_by_role('treeitem', name='base.c', exact=True)
    target = audit.target('src', 23)
    branch.evaluate('e=>e.focus()')
    page.wait_for_function('i=>cuiGallery.exports.gallery_semantic(i,7)===1', arg=target['i'])
    assert branch.get_attribute('aria-selected') == 'false'

    assert leaf.get_attribute('aria-selected') == 'false'
    leaf.evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="treeitem"][aria-label="base.c"]'
    )?.getAttribute('aria-selected')==='true' ''')
    assert audit.target('src', 23)['f'][7]
    assert branch.get_attribute('aria-expanded') == 'true'
    stale = leaf.element_handle()
    branch.get_by_role('button', name='Collapse', exact=True).evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="treeitem"][aria-label="src"]'
    )?.getAttribute('aria-expanded')==='false' ''')
    assert not stale.evaluate('e=>e.isConnected')
    stale.evaluate('e=>e.click()')
    branch.get_by_role('button', name='Expand', exact=True).evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="treeitem"][aria-label="base.c"]'
    )?.getAttribute('aria-selected')==='true' ''')
    assert branch.get_attribute('aria-selected') == 'false'

    if touch:
        press(audit, audit.target('File actions', 1), touch)
    else:
        mirror.get_by_role('button', name='File actions', exact=True).evaluate('e=>e.click()')
    modal(audit, True)
    press(audit, audit.target('Inspect entry', 16), touch)
    modal(audit, False)
    drawn_label(audit, 'Inspected: base.c')


def tree_lazy_loading(audit):
    page = audit.page
    page.clock.install()
    audit.route('Tree')
    mirror = page.locator('#accessible')
    branch = mirror.get_by_role('treeitem', name='docs', exact=True)
    child = mirror.get_by_role('treeitem', name='Ébauche.md', exact=True)
    point = audit.point(audit.target('docs', 23))
    page.mouse.click(point['x'], point['y'])
    page.wait_for_function(f'''()=>({SNAPSHOT})().some(
        row=>row.name==='docs'&&row.f[0]===23&&row.f[7])''')
    page.clock.pause_at(page.evaluate('new Date(Date.now() + 500).toISOString()'))

    def arrow(direction):
        page.keyboard.press(f'Arrow{direction}')
        page.clock.run_for(50)

    assert branch.get_attribute('aria-expanded') == 'false' and child.count() == 0
    arrow('Right')
    assert branch.get_attribute('aria-expanded') == 'true'
    assert branch.get_attribute('aria-busy') == 'true' and child.count() == 0
    assert 'Loading…' in audit.texts()

    arrow('Left')
    assert branch.get_attribute('aria-expanded') == 'false'
    assert branch.get_attribute('aria-busy') == 'false'
    page.clock.run_for(700)
    assert child.count() == 0

    arrow('Right')
    assert branch.get_attribute('aria-busy') == 'true' and child.count() == 0
    page.clock.run_for(700)
    assert branch.get_attribute('aria-busy') == 'false' and child.count() == 1
    assert audit.target('docs', 23)['f'][7] and branch.get_attribute('aria-selected') == 'true'
    assert child.get_attribute('aria-level') == '3' and child.get_attribute('aria-selected') == 'false'
    assert 'Loading…' not in audit.texts()

    arrow('Left')
    assert child.count() == 0
    arrow('Right')
    assert child.count() == 1 and branch.get_attribute('aria-busy') == 'false'
    arrow('Right')
    assert child.get_attribute('aria-selected') == 'true'


def tree_filtering(audit, touch):
    page = audit.page
    page.reload()
    page.wait_for_function("Boolean(window.cuiGallery?.renderedComponent)")
    audit.route('Tree')
    mirror = page.locator('#accessible')
    src = mirror.get_by_role('treeitem', name='src', exact=True)
    docs = mirror.get_by_role('treeitem', name='docs', exact=True)
    base = mirror.get_by_role('treeitem', name='base.c', exact=True)
    draft = mirror.get_by_role('treeitem', name='Ébauche.md', exact=True)

    if docs.get_attribute('aria-expanded') == 'false':
        docs.get_by_role('button', name='Expand', exact=True).evaluate('e=>e.click()')
    draft.wait_for(state='attached')
    base.evaluate('e=>e.click()')
    src.get_by_role('button', name='Collapse', exact=True).evaluate('e=>e.click()')
    base.wait_for(state='detached')
    press(audit, audit.target('Filter files', 6), touch)
    page.wait_for_function("document.activeElement.id==='cui-ime-input'")
    page.keyboard.insert_text('éBAU')
    page.wait_for_function('''()=>document.querySelectorAll('#accessible [role="treeitem"]').length===3
        && document.querySelector('#accessible [aria-label="Ébauche.md"]')''')
    assert docs.get_attribute('aria-expanded') == 'true'
    assert docs.get_by_role('button').count() == 0
    assert draft.get_attribute('aria-posinset') == '1' and draft.get_attribute('aria-setsize') == '1'
    assert src.count() == 0

    def replace_query(query):
        page.keyboard.press('Control+a')
        if query:
            page.keyboard.insert_text(query)
        else:
            page.keyboard.press('Backspace')

    replace_query('ase.C')
    base.wait_for(state='attached')
    assert base.get_attribute('aria-selected') == 'true'
    assert src.get_attribute('aria-expanded') == 'true'
    assert src.get_by_role('button').count() == 0
    replace_query('no-results')
    drawn_label(audit, 'No matching files.')
    assert mirror.get_by_role('treeitem').count() == 0
    replace_query('')
    src.get_by_role('button', name='Expand', exact=True).wait_for(state='attached')
    assert src.get_attribute('aria-expanded') == 'false'
    assert base.count() == 0
    assert docs.get_attribute('aria-expanded') == 'true'


def tree_multi_selection(audit, touch):
    page = audit.page
    page.reload()
    page.wait_for_function("Boolean(window.cuiGallery?.renderedComponent)")
    audit.route('Tree')
    mirror = page.locator('#accessible')
    tree = mirror.get_by_role('tree')
    assert tree.get_attribute('aria-multiselectable') != 'true'
    press(audit, audit.target('Select multiple', 2), touch)
    drawn_label(audit, '0 selected')
    assert tree.get_attribute('aria-multiselectable') == 'true'
    images = '''() => {
        const e = cuiGallery.exports;
        return Array.from({length:e.gallery_count()}, (_,i) => e.gallery_command(i,0))
            .filter(type => type === 5).length;
    }'''
    initial_images = page.evaluate(images)
    core = mirror.get_by_role('treeitem', name='core.c', exact=True)
    base = mirror.get_by_role('treeitem', name='base.c', exact=True)
    press(audit, audit.target('core.c', 23), touch)
    drawn_label(audit, '1 selected')
    press(audit, audit.target('base.c', 23), touch)
    drawn_label(audit, '2 selected')
    assert page.evaluate(images) == initial_images + 2
    assert mirror.get_by_role('checkbox', name='Select multiple', exact=True).count() == 1
    assert tree.get_by_role('checkbox').count() == 0
    assert core.get_attribute('aria-selected') == base.get_attribute('aria-selected') == 'true'

    if not touch:
        base.evaluate('e=>e.focus()')
        base_index = audit.target('base.c', 23)['i']
        core_index = audit.target('core.c', 23)['i']
        focused = 'i=>cuiGallery.exports.gallery_semantic(i,7)===1'
        page.wait_for_function(focused, arg=base_index)
        page.keyboard.press('ArrowUp')
        page.wait_for_function(focused, arg=core_index)
        assert core.get_attribute('aria-selected') == base.get_attribute('aria-selected') == 'true'
        page.keyboard.press('Space')
        drawn_label(audit, '1 selected')
        assert core.get_attribute('aria-selected') == 'false'

    base.evaluate('e=>e.click()')
    drawn_label(audit, '1 selected' if touch else '0 selected')
    assert base.get_attribute('aria-selected') == 'false'
    compile_usage(page.locator('#snippet').text_content())


def tree_variable_row_heights(audit, touch):
    page = audit.page
    page.reload()
    page.wait_for_function("Boolean(window.cuiGallery?.renderedComponent)")
    audit.route('Tree')
    mirror = page.locator('#accessible')
    core = mirror.get_by_role('treeitem', name='core.c', exact=True)
    details = mirror.get_by_role('checkbox', name='File details', exact=True)
    assert audit.target('core.c', 23)['f'][4] == 32
    press(audit, audit.target('File details', 2), touch)
    expect(details).to_have_attribute('aria-checked', 'true')
    tall = audit.target('core.c', 23)
    regular = audit.target('base.c', 23)
    assert tall['f'][4] == 52 and regular['f'][4] == 32
    assert tall['f'][2] + tall['f'][4] == regular['f'][2]
    row_paint(audit, tall)
    page.wait_for_function(r"""([top,height])=>{
        const e=cuiGallery.exports,d=new TextDecoder();
        const text=Array.from({length:e.gallery_count()},(_,i)=>i)
            .filter(i=>e.gallery_command(i,0)===2 &&
                       e.gallery_command(i,2)>=top && e.gallery_command(i,2)<top+height)
            .map(i=>({name:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),
                        e.gallery_command_length(i))), x:e.gallery_command(i,1), y:e.gallery_command(i,2)}));
        const main=text.find(v=>v.name==='core.c'), secondary=text.find(v=>v.name==='C source');
        return Boolean(main && secondary && main.y<secondary.y && Math.abs(main.x-secondary.x)<.5);
    }""", arg=[tall['f'][2], tall['f'][4]])
    press(audit, tall, touch)
    expect(core).to_have_attribute('aria-selected', 'true')
    press(audit, audit.target('Reveal Typography.md', 1), touch)
    typography = mirror.get_by_role('treeitem', name='Typography.md', exact=True)
    typography.wait_for(state='attached')
    owner = audit.target('Tree', 22)
    row = audit.target('Typography.md', 23)
    assert row['f'][4] == 52
    assert abs(row['f'][2] + row['f'][4] / 2 - owner['f'][2] - owner['f'][4] / 2) < .5


def tree_programmatic_reveal(audit, touch):
    page = audit.page
    page.reload()
    page.wait_for_function("Boolean(window.cuiGallery?.renderedComponent)")
    audit.route('Tree')
    mirror = page.locator('#accessible')
    docs = mirror.get_by_role('treeitem', name='docs', exact=True)
    typography = mirror.get_by_role('treeitem', name='Typography.md', exact=True)

    def reveal():
        press(audit, audit.target('Reveal Typography.md', 1), touch)

    def centered():
        typography.wait_for(state='attached')
        assert typography.get_attribute('aria-selected') == 'false'
        owner = audit.target('Tree', 22)
        row = audit.target('Typography.md', 23)
        assert abs(row['f'][2] + row['f'][4] / 2 - owner['f'][2] - owner['f'][4] / 2) < .5
        assert owner['f'][19] > 0

    assert docs.get_attribute('aria-expanded') == 'false'
    assert typography.count() == 0
    press(audit, audit.target('core.c', 23), touch)
    reveal()
    drawn_label(audit, 'Loading Typography.md…')
    centered()
    press(audit, audit.target('Filter files', 6), touch)
    page.wait_for_function("document.activeElement.id==='cui-ime-input'")
    page.keyboard.insert_text('core.c')
    typography.wait_for(state='detached')
    core = mirror.get_by_role('treeitem', name='core.c', exact=True)
    assert core.get_attribute('aria-selected') == 'true'
    reveal()
    drawn_label(audit, 'Typography.md is hidden by the filter.')
    assert typography.count() == 0 and core.get_attribute('aria-selected') == 'true'

    press(audit, audit.target('Filter files', 6), touch)
    page.wait_for_function("document.activeElement.id==='cui-ime-input'")
    page.keyboard.press('Control+a')
    page.keyboard.press('Backspace')
    collapse = docs.get_by_role('button', name='Collapse', exact=True)
    collapse.wait_for(state='attached')
    collapse.evaluate('e=>e.click()')
    docs.get_by_role('button', name='Expand', exact=True).wait_for(state='attached')
    reveal()
    centered()


def data_table_accessibility(audit):
    audit.route('DataTable')
    audit.configure('table-mode', 1)  # Composed table with group and row headers.
    page = audit.page
    mirror = page.locator('#accessible')
    name = mirror.get_by_role('columnheader', name='Name', exact=True)
    status = mirror.get_by_role('columnheader', name='Status', exact=True)
    group = mirror.get_by_role('columnheader', name='File details', exact=True)
    status_target = audit.target('Status', 29)
    status.evaluate('e=>e.focus()')
    page.wait_for_function('''id=>{
        const e=cuiGallery.exports;
        return Array.from({length:e.gallery_semantic_count()},(_,i)=>i).some(
            i=>String(e.gallery_semantic_id(i))===id&&e.gallery_semantic(i,7)===1);
    }''', arg=status_target['id'])
    assert name.get_attribute('aria-sort') == 'none'
    assert status.get_attribute('aria-sort') == 'none'
    assert mirror.locator('[aria-selected=true]').count() == 0
    group.evaluate('e=>e.click()')
    assert name.get_attribute('aria-sort') == 'none'

    name.evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="columnheader"][aria-label="Name"]'
    )?.getAttribute('aria-sort')==='descending' ''')
    assert status.get_attribute('aria-sort') == 'none'
    assert audit.value(status_target, 7) == 1

    cell = mirror.get_by_role('gridcell', name='File 1000', exact=True)
    cell.evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="gridcell"][aria-label="File 1000"]'
    )?.getAttribute('aria-selected')==='true' ''')
    assert audit.value(status_target, 7) == 1

    row_header = mirror.get_by_role('rowheader', name='File 0999', exact=True)
    row_header.evaluate('e=>e.click()')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="row"][aria-label="File 0999"]'
    )?.getAttribute('aria-selected')==='true' ''')
    assert audit.value(status_target, 7) == 1
    assert name.get_attribute('aria-sort') == 'descending'

    audit.configure('table-mode', 2)  # Loading withdraws current cell actions.
    assert mirror.get_by_role('gridcell').count() == 0
    sort_before = name.get_attribute('aria-sort')
    name.evaluate('e=>e.click()')
    assert name.get_attribute('aria-disabled') == 'true'
    assert name.get_attribute('aria-sort') == sort_before


def tree_reordering(audit, touch):
    audit.route('Tree')
    press(audit, audit.target('Reorder files', 2), touch)
    first = 'Overview.md'
    second = 'Architecture.md'
    mirror = audit.page.locator('#accessible')
    file = mirror.get_by_role('treeitem', name=first, exact=True)
    neighbor = mirror.get_by_role('treeitem', name=second, exact=True)
    file.wait_for(state='attached')
    assert file.get_attribute('aria-posinset') == '1'

    press(audit, audit.target(first, 23), touch)
    expect(file).to_have_attribute('aria-selected', 'true')
    source = audit.target(first, 23)
    anchor = audit.target(second, 23)
    end = audit.point(anchor, ry=.8)
    start = audit.point(source)
    if touch:
        audit.drag(source, end['x'] - start['x'], end['y'] - start['y'])
    else:
        audit.page.mouse.move(start['x'], start['y'])
        audit.page.mouse.down()
        audit.page.mouse.move(end['x'], end['y'], steps=4)
        audit.page.mouse.up()

    audit.page.wait_for_function('''name => document.querySelector(
        '#accessible [role="treeitem"][aria-posinset="2"]')?.getAttribute('aria-label') === name''',
                                 arg=first)
    assert file.get_attribute('aria-selected') == 'true'
    assert neighbor.get_attribute('aria-posinset') == '1'
    assert audit.target(first, 23)['id'] == source['id']
    assert audit.target(first, 23)['f'][2] > audit.target(second, 23)['f'][2]

    # Invoke the keyboard/accessibility equivalent on the same retained selection.
    mirror.get_by_role('button', name='Move up', exact=True).evaluate('e=>e.click()')
    audit.page.wait_for_function('''name => document.querySelector(
        '#accessible [role="treeitem"][aria-posinset="1"]')?.getAttribute('aria-label') === name''',
                                 arg=first)
    assert file.get_attribute('aria-selected') == 'true'

    # Holding a stationary pointer at the edge must paint additional rows on
    # its own, even after the source leaves the virtualized viewport.
    last = mirror.get_by_role('treeitem', name='Support.md', exact=True)
    expect(last).to_have_count(0)
    tree = audit.target('Tree', 22)
    edge = audit.point(tree, ry=.98)
    start = audit.point(audit.target(first, 23))
    if touch:
        audit.dispatch('touchStart', [start])
        audit.dispatch('touchMove', [edge])
    else:
        audit.page.mouse.move(start['x'], start['y'])
        audit.page.mouse.down()
        audit.page.mouse.move(edge['x'], edge['y'])
    audit.page.wait_for_function('''i=>{
        const e=cuiGallery.exports;
        return e.gallery_semantic(i,19) > 0 &&
            e.gallery_semantic(i,19) === e.gallery_semantic(i,21);
    }''', arg=tree['i'])
    expect(file).to_have_count(0)
    expect(last).to_have_attribute('aria-posinset', '8')
    end = audit.point(audit.target('Support.md', 23), ry=.75)
    if touch:
        audit.dispatch('touchMove', [end])
        audit.dispatch('touchEnd', [])
    else:
        audit.page.mouse.move(end['x'], end['y'])
        audit.page.mouse.up()
    expect(file).to_have_attribute('aria-posinset', '8')
    expect(last).to_have_attribute('aria-posinset', '7')

    press(audit, audit.target('Select multiple files', 2), touch)
    expect(mirror.get_by_role('tree')).to_have_attribute('aria-multiselectable', 'true')
    selected = 'Input devices.md'
    selected_file = mirror.get_by_role('treeitem', name=selected, exact=True)
    press(audit, audit.target(selected, 23), touch)
    press(audit, audit.target('Support.md', 23), touch)
    expect(selected_file).to_have_attribute('aria-selected', 'true')
    expect(last).to_have_attribute('aria-selected', 'true')
    source = audit.target(selected, 23)
    start = audit.point(source)
    end = audit.point(audit.target(first, 23), ry=.75)
    if touch:
        audit.drag(source, end['x'] - start['x'], end['y'] - start['y'])
    else:
        audit.page.mouse.move(start['x'], start['y'])
        audit.page.mouse.down()
        audit.page.mouse.move(end['x'], end['y'])
        audit.page.mouse.up()
    expect(file).to_have_attribute('aria-posinset', '6')
    expect(selected_file).to_have_attribute('aria-posinset', '7')
    expect(last).to_have_attribute('aria-posinset', '8')
    expect(selected_file).to_have_attribute('aria-selected', 'true')
    expect(last).to_have_attribute('aria-selected', 'true')

    press(audit, audit.target('Deployment.md', 23), touch)
    mirror.get_by_role('button', name='Move selection to end', exact=True).evaluate('e=>e.click()')
    deployment = mirror.get_by_role('treeitem', name='Deployment.md', exact=True)
    expect(deployment).to_have_attribute('aria-posinset', '6')
    expect(deployment).to_have_attribute('aria-selected', 'true')
    expect(selected_file).to_have_attribute('aria-posinset', '7')
    expect(last).to_have_attribute('aria-posinset', '8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', type=Path, default=Path('build/web'))
    parser.add_argument('--chromium')
    focus = parser.add_mutually_exclusive_group()
    focus.add_argument('--tabs-only', action='store_true')
    focus.add_argument('--choices-only', action='store_true')
    focus.add_argument('--command-only', action='store_true')
    args = parser.parse_args()
    handler = partial(Handler, directory=str(args.directory.resolve()))
    with ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            with sync_playwright() as p:
                browser = p.chromium.launch(headless=True, executable_path=args.chromium)
                for touch in ((False,) if args.tabs_only else (False, True)):
                    audit = Audit(browser, f'http://127.0.0.1:{server.server_port}')
                    if touch:
                        audit.page.set_viewport_size({'width': 390, 'height': 844})
                    if args.command_only:
                        command(audit, touch)
                        assert not audit.errors, audit.errors
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                        print(f'PASS Command layout, actions, styling and accessibility touch={touch}',
                              flush=True)
                        audit.page.context.close()
                        continue
                    if not args.tabs_only:
                        checks = (select, combobox, combobox_in_dialog, choice_scoped_rows, list_keyboard_pages)
                        if not args.choices_only:
                            checks += (command,)
                        for check in checks:
                            check(audit, touch)
                            assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                            assert not audit.errors, audit.errors
                            print(f'PASS {check.__name__} interaction touch={touch}', flush=True)
                    if args.choices_only:
                        audit.page.context.close()
                        continue
                    tabs_accessibility(audit)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tabs accessibility and bounded reveal touch={touch}', flush=True)
                    if not touch:
                        tabs_reordering(audit)
                        print('PASS Tabs pointer and keyboard reorder, stable selection and copyable C', flush=True)
                        tabs_edge_autoscroll(audit)
                        assert not audit.errors, audit.errors
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                        print('PASS bounded Tabs reorder to an offscreen destination on both axes', flush=True)
                        tabs_typography(audit)
                        assert not audit.errors, audit.errors
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                        print('PASS Tabs scoped typography and current scroll geometry', flush=True)
                    if args.tabs_only:
                        audit.page.context.close()
                        continue
                    tree_accessibility(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree accessibility focus, exact row and branch actions touch={touch}', flush=True)
                    if touch:
                        tree_touch_scroll(audit)
                        assert not audit.errors, audit.errors
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                        print('PASS Tree touch pan, selection and page scroll handoff at 390px', flush=True)
                    data_table_accessibility(audit)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS DataTable accessibility focus, sort and selection touch={touch}',
                          flush=True)
                    if not touch:
                        tree_lazy_loading(audit)
                        assert not audit.errors, audit.errors
                        assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                        print('PASS Tree lazy loading, cancellation, semantics and cached reopen', flush=True)
                        audit.page.clock.resume()
                    tree_filtering(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree search, stable selection and saved expansion touch={touch}', flush=True)
                    tree_multi_selection(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree keyed multi-selection and copyable C touch={touch}', flush=True)
                    tree_variable_row_heights(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree mixed row height, detail paint and reveal touch={touch}',
                          flush=True)
                    tree_programmatic_reveal(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree keyed reveal, lazy loading and viewport alignment touch={touch}',
                          flush=True)
                    tree_reordering(audit, touch)
                    assert not audit.errors, audit.errors
                    assert audit.page.evaluate('cuiGallery.exports.gallery_error()') == 0
                    print(f'PASS Tree reorder, edge scrolling and accessible batch move touch={touch}',
                          flush=True)
                    audit.page.context.close()
                browser.close()
        finally:
            server.shutdown()


if __name__ == '__main__':
    main()
