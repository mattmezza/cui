#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["playwright==1.58.0"]
# ///
"""Real WASM Table layout, appearance, selection and sorting."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
import threading
from playwright.sync_api import sync_playwright
from test_touch_components import Audit
PAINT='''()=>{const e=cuiGallery.exports,d=new TextDecoder();return Array.from({length:e.gallery_count()},(_,i)=>({type:e.gallery_command(i,0),b:[1,2,3,4].map(f=>e.gallery_command(i,f)),text:d.decode(new Uint8Array(e.memory.buffer,e.gallery_command_text(i),e.gallery_command_length(i)))}));}'''


def cell_pixel(audit, target):
    return audit.page.evaluate('''([x,y,w,h])=>{
        const canvas=document.querySelector('#preview');
        const scale=canvas.width/canvas.clientWidth;
        return Array.from(canvas.getContext('2d').getImageData(
            Math.floor((x+w*.85)*scale),Math.floor((y+h*.5)*scale),1,1).data);
    }''', target['f'][1:5])


def first_column(audit, role, row):
    return audit.target(role=role, predicate=lambda target: target['f'][22:24] == [row, 1])


def check_table_appearance(audit):
    audit.route('Table')
    assert audit.page.locator('#table-custom-header').is_visible()
    assert audit.page.locator('#table-striped').is_visible()
    surfaces = []
    for scheme in ('light', 'dark'):
        audit.page.emulate_media(color_scheme=scheme)
        audit.configure('table-custom-header', True)
        audit.configure('table-striped', True)
        header = audit.target('Name', 29)
        first, second, third = [first_column(audit, 28, row) for row in (2, 3, 4)]
        header_color = cell_pixel(audit, header)
        base_color = cell_pixel(audit, first)
        surfaces.append(base_color)
        stripe_color = cell_pixel(audit, second)
        assert stripe_color != base_color and cell_pixel(audit, third) == base_color
        audit.configure('table-custom-header', False)
        assert cell_pixel(audit, header) != header_color
        assert cell_pixel(audit, second) == stripe_color
        audit.configure('table-striped', False)
        assert cell_pixel(audit, second) == base_color
    assert surfaces[0] != surfaces[1]


def check_table_columns(audit):
    audit.configure('design-size', 3)

    def headings():
        return [audit.target(name, 29) for name in ('Name', 'Status', 'Size')]

    def assert_columns():
        name, status, size = [header['f'] for header in headings()]
        assert name[1] + name[3] == status[1]
        assert status[1] + status[3] == size[1]
        assert name[3] >= 144 and status[3] == size[3] == 100
        paints = audit.page.evaluate(PAINT)
        status_text = next(draw['b'] for draw in paints if draw['text'] == 'Status')
        size_text = next(draw['b'] for draw in paints if draw['text'] == 'Size')
        assert abs(status_text[0] + status_text[2] / 2 - (status[1] + 50)) < 1
        assert 0 <= size[1] + size[3] - size_text[0] - size_text[2] < 16
        return name[3]

    original_width = assert_columns()
    assert 'cui_table_resolve_grid_v1' in audit.page.locator('#snippet').text_content()
    name = audit.target('Name', 29)
    audit.page.set_viewport_size({'width': 1050, 'height': 900})
    audit.page.wait_for_function('''([id, width]) => {
        const e = cuiGallery.exports;
        for (let i = 0; i < e.gallery_semantic_count(); ++i)
            if (String(e.gallery_semantic_id(i)) === id)
                return e.gallery_semantic(i, 3) < width;
        return false;
    }''', arg=[name['id'], original_width])
    assert assert_columns() < original_width
    audit.page.set_viewport_size({'width': 1280, 'height': 900})


def check_table_spans(audit):
    audit.route('Table')
    original = [audit.target(name, 29) for name in ('Name', 'Status', 'Size')]
    audit.configure('table-merged-cells', True)
    merged = audit.target('File details', 29)
    size = audit.target('Size', 29)
    assert merged['id'] == original[0]['id']
    assert merged['f'][3] == original[0]['f'][3] + original[1]['f'][3]
    assert size['f'][1] == merged['f'][1] + merged['f'][3]
    table = audit.page.locator('#accessible [role="table"]')
    assert table.get_attribute('aria-colcount') == '3'
    heading = table.get_by_role('columnheader', name='File details', exact=True)
    cell = table.get_by_role('cell', name='In review', exact=True)
    assert heading.get_attribute('aria-colspan') == cell.get_attribute('aria-colspan') == '2'
    assert heading.get_attribute('aria-colindex') == '1'
    assert cell.get_attribute('aria-colindex') == '2'
    part = audit.target('In review', 28)['f']
    draws = audit.page.evaluate(PAINT)
    badge = next(draw['b'] for draw in draws if draw['text'] == 'Queue')
    label = next(draw['b'] for draw in draws if draw['text'] == 'In review')
    assert part[1] <= badge[0] < label[0] < part[1] + part[3]
    assert part[2] <= badge[1] < part[2] + part[4]
    assert cell.get_by_text('Queue').count() == 0
    assert 'cui_table_begin_cell_spanning_v1' in audit.page.locator('#snippet').text_content()
    audit.configure('table-merged-cells', False)
    assert table.get_by_role('columnheader', name='Name', exact=True).get_attribute('aria-colspan') is None
    assert table.get_by_role('columnheader', name='Status', exact=True).get_attribute('aria-colindex') == '2'


def check_table_sections(audit):
    audit.route('Table')
    table = audit.page.locator('#accessible [role="table"]')
    assert table.get_attribute('aria-label') == 'Recent workspace files'
    assert table.get_attribute('aria-rowcount') == '5'
    groups = table.locator(':scope > [role="rowgroup"]')
    assert groups.count() == 3
    assert groups.nth(0).get_by_role('columnheader').count() == 3
    assert groups.nth(1).get_by_role('row').count() == 3
    footer = groups.nth(2).get_by_role('cell', name='3 files in this view')
    assert footer.get_attribute('aria-colspan') == '3'
    assert groups.nth(2).get_by_role('row').get_attribute('aria-rowindex') == '5'
    caption = audit.target('Workspace file review queue')
    footer_cell = audit.target('3 files in this view', 28)
    assert caption['f'][2] >= footer_cell['f'][2] + footer_cell['f'][4]
    assert 'cui_table_caption' in audit.page.locator('#snippet').text_content()


def check_table_live_cell(audit):
    audit.route('Table')
    cell = audit.page.locator('#accessible').get_by_role('cell', name='3 files in this view')
    button = cell.get_by_role('button', name='Review files')
    button.dispatch_event('click')
    audit.page.wait_for_function('''() => {
        const e = cuiGallery.exports, decoder = new TextDecoder();
        return Array.from({length: e.gallery_count()}, (_, i) => decoder.decode(
            new Uint8Array(e.memory.buffer, e.gallery_command_text(i),
                           e.gallery_command_length(i)))).includes('Review requests: 1');
    }''')
    action = audit.target('Review files', 1)
    audit.tap(action)
    assert any('Review requests: 2' == line for line in audit.texts())
    audit.configure('disabled', True)
    assert button.is_disabled()
    audit.tap(action)
    assert any('Review requests: 2' == line for line in audit.texts())
    audit.configure('disabled', False)


def check_table_cell_style(audit):
    audit.route('Table')
    ready = audit.target('Ready', 28, lambda target: target['f'][22:24] == [2, 2])
    initial = cell_pixel(audit, ready)
    left_neighbor = first_column(audit, 28, 2)
    neighbor_color = cell_pixel(audit, left_neighbor)
    footer = audit.target('3 files in this view', 28)
    footer_initial = cell_pixel(audit, footer)
    audit.configure('table-cell-styles', True)
    primary = audit.page.evaluate('''() => [0,1,2,3].map(
        channel => cuiGallery.exports.gallery_theme_channel(2, channel))''')
    assert initial != primary and cell_pixel(audit, ready) == primary
    assert cell_pixel(audit, left_neighbor) == neighbor_color
    styled_footer = audit.target('3 files in this view', 28)
    assert styled_footer['id'] == footer['id'] and styled_footer['f'][1:5] == footer['f'][1:5]
    assert cell_pixel(audit, styled_footer) != footer_initial
    styled = audit.target('Ready', 28, lambda target: target['f'][22:24] == [2, 2])
    assert styled['id'] == ready['id'] and styled['f'][1:5] == ready['f'][1:5]
    assert 'cui_table_begin_cell_styled_v1' in audit.page.locator('#snippet').text_content()
    audit.configure('table-cell-styles', False)
    assert cell_pixel(audit, ready) == initial
    assert cell_pixel(audit, footer) == footer_initial


def check_data_table_appearance(audit):
    audit.route('DataTable')
    assert not audit.page.locator('#table-custom-header').is_visible()
    assert audit.page.locator('#table-striped').is_visible()
    for scheme in ('light', 'dark'):
        audit.page.emulate_media(color_scheme=scheme)
        audit.configure('table-striped', True)
        first, second = [first_column(audit, 30, row) for row in (1, 2)]
        base_color, stripe_color = cell_pixel(audit, first), cell_pixel(audit, second)
        assert base_color != stripe_color
        audit.configure('table-striped', False)
        assert cell_pixel(audit, second) == base_color
        audit.configure('table-striped', True)
        assert cell_pixel(audit, second) == stripe_color

    audit.tap(second)
    assert audit.value(second, 11) == 1
    primary = audit.page.evaluate('''() => [0,1,2,3].map(
        channel => cuiGallery.exports.gallery_theme_channel(2, channel))''')
    assert cell_pixel(audit, second) == primary and cell_pixel(audit, first) == base_color

    header = audit.target('Name', 29)
    header_y = header['f'][2]
    header_color = cell_pixel(audit, header)
    audit.tap(header)
    sorted_second = first_column(audit, 30, 2)
    assert sorted_second['id'] != second['id']
    assert cell_pixel(audit, sorted_second) == stripe_color
    audit.tap(audit.target('Name', 29))
    assert first_column(audit, 30, 2)['id'] == second['id']
    assert audit.value(second, 11) == 1 and cell_pixel(audit, second) == primary

    point = audit.point(first_column(audit, 30, 3))
    body = audit.target('Rows', 34)
    audit.page.mouse.move(point['x'], point['y'])
    audit.page.mouse.wheel(0, 32)
    audit.page.wait_for_function(
        '''id => {
            const api=cuiGallery.exports;
            for (let i=0;i<api.gallery_semantic_count();++i)
                if (String(api.gallery_semantic_id(i))===id)
                    return Math.abs(api.gallery_semantic(i,19)-32)<.01;
            return false;
        }''', arg=body['id'])
    header = audit.target('Name', 29)
    assert header['f'][2] == header_y and cell_pixel(audit, header) == header_color
    selected = first_column(audit, 30, 2)
    assert selected['f'][2] == second['f'][2] - 32
    assert selected['f'][11] == 1 and cell_pixel(audit, selected) == primary
    assert cell_pixel(audit, first_column(audit, 30, 3)) == base_color
    assert cell_pixel(audit, first_column(audit, 30, 4)) == stripe_color


def check_data_table_padding(audit):
    audit.route('DataTable')
    audit.configure('table-mode', 1)
    audit.configure('table-mode', 0)

    def insets():
        heading = audit.target('Name', 29)
        cell = first_column(audit, 30, 1)
        paints = audit.page.evaluate(PAINT)
        return tuple(next(draw['b'][0] for draw in paints if draw['text'] == target['name'])
                     - target['f'][1] for target in (heading, cell))

    assert insets() == (4, 4)
    audit.configure('table-mode', 1)
    assert 'cui_table_set_column_padding' in audit.page.locator('#snippet').text_content()
    assert insets() == (16, 16)
    audit.tap(audit.target('Name', 29))
    assert insets() == (16, 16)
    audit.configure('table-mode', 0)
    assert insets() == (4, 4)


def check_pinned_data_table(audit):
    page = audit.page
    page.set_viewport_size({'width': 390, 'height': 960})
    audit.route('DataTable')
    audit.configure('table-mode', 1)
    audit.target('Storage', 29)
    page.locator('#table-pin').select_option(label='Pin name column')
    page.wait_for_function('''() => {
        const find = name => Array.from(document.querySelectorAll('#accessible [role="columnheader"]'))
            .some(header => header.getAttribute('aria-label') === name);
        return find('File') && find('File details') && !find('Storage');
    }''')

    file_group = audit.target('File', 29)
    name_header = audit.target('Name', 29)
    name_cell = first_column(audit, 30, 1)
    status_header = audit.target('Status', 29)
    details_group = audit.target('File details', 29)
    body = audit.target('Rows', 34)
    assert file_group['f'][1] == name_header['f'][1] == name_cell['f'][1]
    assert details_group['f'][1] == status_header['f'][1]
    point = audit.point(body, rx=.8, ry=.4)
    page.mouse.move(point['x'], point['y'])
    page.mouse.wheel(24, 0)
    page.wait_for_function('''id => {
        const api = cuiGallery.exports;
        return Array.from({length: api.gallery_semantic_count()}, (_, i) => i).some(
            i => String(api.gallery_semantic_id(i)) === id && api.gallery_semantic(i, 18) >= 24);
    }''', arg=body['id'])
    for pinned in (file_group, name_header, name_cell):
        assert audit.value(pinned, 1) == pinned['f'][1]
    for scrolling in (details_group, status_header):
        assert audit.value(scrolling, 1) == scrolling['f'][1] - 24

    audit.configure('table-pin', 0)
    audit.target('Storage', 29)
    assert not any(header['name'] == 'File' and header['f'][0] == 29 for header in audit.snapshot())
    audit.configure('table-mode', 0)
    page.set_viewport_size({'width': 1280, 'height': 900})


def check_loading_data_table(audit):
    audit.configure('table-mode', 2)
    grid = audit.target('Workspace files', 31)
    status = audit.target('Loading rows', 19)
    assert grid['f'][5] and grid['f'][14] and status['f'][14]
    assert not any(item['f'][0] == 30 for item in audit.snapshot())
    header = audit.target('Name', 29)
    assert header['f'][5]
    audit.tap(header)
    assert audit.value(header, 8) == header['f'][8]

    audit.configure('table-mode', 3)
    assert not audit.target('No rows', 19)['f'][14]
    assert not audit.target('Workspace files', 31)['f'][14]
    audit.configure('table-mode', 0)
    assert not audit.target('Name', 29)['f'][5]
    first_column(audit, 30, 1)


def visible_data_cells(audit):
    body = audit.target('Rows', 34)
    top, bottom = body['f'][2], body['f'][2] + body['f'][4]
    cells = [cell for cell in audit.snapshot() if cell['f'][0] == 30 and cell['f'][23] == 1
             and cell['f'][2] < bottom and cell['f'][2] + cell['f'][4] > top]
    return body, sorted(cells, key=lambda cell: cell['f'][22])


def check_live_data_table(audit):
    audit.configure('table-mode', 4)
    assert 'cui_table_restore_row_anchor' in audit.page.locator('#snippet').text_content()
    assert audit.target('Workspace files', 31)['f'][24] == 1000
    audit.drag(audit.target('Rows', 34), 0, -44, rx=.15, ry=.6)
    body, cells = visible_data_cells(audit)
    first, selected, successor = cells[:3]
    assert abs(body['f'][19] - 44) < .2
    assert first['f'][22] == 2

    audit.tap(audit.target('Receive a file', 1))
    assert audit.target('File arriving…', 1)['f'][5]
    audit.tap(selected)
    assert audit.value(selected, 11) == 1 and audit.value(selected, 7) == 1
    audit.page.wait_for_function('''() => {
        const e = cuiGallery.exports;
        return Array.from({length:e.gallery_semantic_count()}, (_,i)=>i)
            .some(i=>e.gallery_semantic(i,0)===31 && e.gallery_semantic(i,24)===1001);
    }''')
    updated, cells = visible_data_cells(audit)
    assert cells[0]['id'] == first['id'] and cells[0]['f'][22] == first['f'][22] + 1
    assert abs(cells[0]['f'][2] - first['f'][2]) < .2
    assert abs(updated['f'][19] - body['f'][19] - 32) < .2
    assert audit.value(selected, 11) == 1 and audit.value(selected, 7) == 1
    audit.page.keyboard.press('ArrowDown')
    audit.page.wait_for_function('''id => {
        const e = cuiGallery.exports;
        return Array.from({length:e.gallery_semantic_count()}, (_,i)=>i)
            .some(i=>String(e.gallery_semantic_id(i))===id && e.gallery_semantic(i,11));
    }''', arg=successor['id'])
    assert audit.value(successor, 7) == 1

    audit.page.set_viewport_size({'width':390, 'height':844})
    audit.configure('disabled', True)
    assert audit.target('Receive a file', 1)['f'][5]
    audit.tap(audit.target('Receive a file', 1))
    assert audit.page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
    audit.configure('disabled', False)
    audit.tap(audit.target('Receive a file', 1))
    assert audit.target('File arriving…', 1)['f'][5]
    audit.configure('table-mode', 0)
    assert audit.page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
    audit.configure('table-mode', 4)
    assert audit.target('Workspace files', 31)['f'][24] == 1000
    audit.target('Receive a file', 1)


def check_paged_data_table(audit):
    page = audit.page
    page.set_viewport_size({'width': 1280, 'height': 900})
    page.clock.install()
    audit.configure('table-mode', 5)
    snippet = page.locator('#snippet').text_content()
    assert 'apply_data_table_page' in snippet and '.on_load_more = queue_page' in snippet
    audit.tap(audit.target('Actions off', 1))
    assert audit.target('Inspect', 1)['id']
    audit.tap(audit.target('Actions on', 1))

    def rows():
        return audit.target('Workspace files', 31)['f'][24]

    def scroll(delta):
        point = audit.point(audit.target('Rows', 34))
        page.mouse.move(point['x'], point['y'])
        page.mouse.wheel(0, delta)
        page.wait_for_timeout(80)

    def wait_status(text):
        page.locator(f'#accessible [role="status"][aria-label*="{text}"]').wait_for(state='attached')

    def wake():
        return page.evaluate('cuiGallery.exports.gallery_next_wake()')

    assert rows() == 16 and wake() == 0
    wait_status('Scroll for more files')
    scroll(1500)
    wait_status('16 of 48 files · Loading next page')
    deadline = wake()
    assert deadline > 0
    scroll(-1500)
    scroll(1500)
    assert wake() == deadline and rows() == 16
    body, cells = visible_data_cells(audit)
    first, selected = cells[:2]
    audit.tap(selected)
    assert audit.value(selected, 11) == 1 and audit.value(selected, 7) == 1

    page.clock.fast_forward(2100)
    wait_status('32 of 48 files · Scroll for more files')
    assert rows() == 32 and wake() == 0
    after, cells = visible_data_cells(audit)
    assert cells[0]['id'] == first['id'] and abs(cells[0]['f'][2] - first['f'][2]) < .2
    assert abs(after['f'][19] - body['f'][19]) < .2
    assert audit.value(selected, 11) == 1 and audit.value(selected, 7) == 1

    scroll(1500)
    wait_status('32 of 48 files · Loading next page')
    audit.configure('disabled', True)
    wait_status('Paging paused')
    assert wake() == 0
    page.clock.fast_forward(2100)
    assert rows() == 32
    audit.configure('disabled', False)
    wait_status('32 of 48 files · Loading next page')
    page.clock.fast_forward(2100)
    wait_status('48 of 48 files · All files loaded')
    assert rows() == 48 and wake() == 0
    scroll(1500)
    assert rows() == 48 and wake() == 0

    audit.configure('table-mode', 4)
    assert rows() == 1000
    audit.configure('table-mode', 5)
    assert rows() == 16
    audit.tap(audit.target('Name', 29))
    assert audit.target('Name', 29)['f'][8] == 2
    scroll(1500)
    wait_status('Loading next page')
    body, cells = visible_data_cells(audit)
    first = cells[0]
    page.clock.fast_forward(2100)
    # With descending sort the larger keys land above the viewport.
    wait_status('32 of 48 files · Loading next page')
    after, cells = visible_data_cells(audit)
    assert rows() == 32 and cells[0]['id'] == first['id']
    assert abs(cells[0]['f'][2] - first['f'][2]) < .2
    assert abs(after['f'][19] - body['f'][19] - 16 * 32) < .2
    audit.route('Button')
    assert wake() == 0
    page.clock.fast_forward(2100)
    page.set_viewport_size({'width': 390, 'height': 844})
    audit.route('DataTable')
    audit.configure('table-mode', 5)
    assert rows() == 16 and wake() == 0
    for _ in range(3):
        audit.drag(audit.target('Rows', 34), 0, -120, rx=.25, ry=.85)
    wait_status('16 of 48 files · Loading next page')
    page.clock.fast_forward(2100)
    wait_status('32 of 48 files · Scroll for more files')
    assert rows() == 32 and wake() == 0


def check_indexed_data_table(audit):
    page = audit.page
    page.set_viewport_size({'width': 1280, 'height': 900})
    page.clock.install()
    audit.route('DataTable')
    audit.configure('table-mode', 7)
    grid = page.locator('#accessible [role="grid"][aria-label="Indexed workspace files"]')
    assert grid.get_attribute('aria-rowcount') == '100000'
    assert not page.locator('#table-pin').is_visible()
    assert not page.locator('#table-selection').is_visible()
    assert 'cui_table_bind_window_v1' in page.locator('#snippet').text_content()
    assert 'cui_table_window_focus_index_v1' in page.locator('#snippet').text_content()

    def wait_status(text):
        page.locator(f'#accessible [role="status"][aria-label*="{text}"]').wait_for(state='attached')

    def file_cell(key):
        return audit.target(f'File {key:06}', 30)

    def cells():
        return [item for item in audit.snapshot() if item['f'][0] == 30]

    wait_status('Loading rows 1–16')
    assert not cells()
    page.clock.fast_forward(950)
    wait_status('of 100,000')
    first = file_cell(1)
    assert first['f'][22] == 1
    audit.tap(first)
    assert audit.value(first, 11) == 1 and audit.value(first, 7) == 1
    page.keyboard.press('End')
    wait_status('Loading rows 99985–100000')
    assert audit.target('Indexed workspace files', 31)['f'][7]
    assert not cells()
    page.keyboard.press('Enter')
    page.clock.fast_forward(950)
    wait_status('of 100,000')
    last = file_cell(100000)
    assert last['f'][22] == 100000 and last['f'][7] and not last['f'][11]
    audit.assert_shows_text('Selected file 000001')
    page.keyboard.press('Enter')
    page.wait_for_function('''()=>document.querySelector(
        '#accessible [role="gridcell"][aria-label="File 100000"][aria-selected="true"]')''')
    audit.assert_shows_text('Selected file 100000')

    page.keyboard.press('Home')
    wait_status('Loading rows 1–16')
    audit.configure('disabled', True)
    wait_status('Loading paused')
    page.clock.fast_forward(950)
    assert not cells()
    audit.configure('disabled', False)
    wait_status('Loading rows 1–16')
    audit.tap(audit.target('Jump to row 75,001', 1))
    wait_status('Loading rows 74997–75012')
    page.clock.fast_forward(950)
    wait_status('of 100,000')
    assert file_cell(75001)['f'][22] == 75001
    audit.assert_shows_text('Selected file 100000')

    page.set_viewport_size({'width': 390, 'height': 900})
    page.wait_for_function('''()=>{const canvas=document.querySelector('canvas');
        return canvas.clientWidth<390&&canvas.width===Math.round(
            canvas.clientWidth*Math.min(devicePixelRatio||1,3));}''')
    body = audit.target('Rows', 34)
    audit.drag(body, 0, -150, rx=.4, ry=.9)
    audit.drag(audit.target('Rows', 34), 0, -120, rx=.4, ry=.8)
    assert audit.value(body, 19) > body['f'][19]
    wait_status('Loading rows')
    page.clock.fast_forward(950)
    wait_status('of 100,000')
    assert any(item['f'][22] > 75008 for item in cells())
    audit.configure('table-mode', 0)
    assert audit.target('Workspace files', 31)['f'][24] == 1000
    assert page.evaluate('cuiGallery.exports.gallery_next_wake()') == 0
    assert page.evaluate('cuiGallery.exports.gallery_error()') == 0
    assert not audit.errors, audit.errors


def check_data_table_footer(audit):
    audit.page.set_viewport_size({'width': 1280, 'height': 900})
    audit.route('DataTable')
    audit.configure('table-mode', 6)
    page = audit.page
    grid = page.locator('#accessible [role="grid"][aria-label="Workspace files"]')
    assert grid.get_attribute('aria-rowcount') == '1003'
    assert grid.get_attribute('aria-colcount') == '4'
    headings = grid.locator(':scope > [role="rowgroup"][aria-label="Column headings"]')
    details = headings.locator('[role="row"][aria-rowindex="1"] [aria-label="File details"]')
    assert details.get_attribute('aria-colspan') == '2'
    assert details.get_attribute('aria-colindex') == '2'
    name = headings.locator('[role="row"][aria-rowindex="2"] [aria-label="Name"]')
    assert name.get_attribute('aria-colindex') == '2'
    assert grid.locator('[role="row"][aria-rowindex="3"] [role="rowheader"]').get_attribute(
        'aria-colindex') == '1'
    footer = grid.locator(':scope > [role="rowgroup"][aria-label="Table footer"]')
    summary = footer.locator('[role="row"][aria-rowindex="1003"] [role="gridcell"]')
    assert summary.get_attribute('aria-colspan') == '4'
    assert summary.get_attribute('aria-label') == '1000 files in this workspace'
    before = audit.target('1000 files in this workspace', 30)['f'][1:5]
    rows = audit.target('Rows', 34)
    point = audit.point(rows)
    page.mouse.move(point['x'], point['y'])
    page.mouse.wheel(0, 720)
    page.wait_for_timeout(100)
    assert audit.target('Rows', 34)['f'][19] > 0
    assert audit.target('1000 files in this workspace', 30)['f'][1:5] == before
    assert 'cui_data_table_with_parts_v1' in page.locator('#snippet').text_content()
    audit.configure('table-mode', 0)
    assert grid.get_attribute('aria-rowcount') == '1000' and footer.count() == 0


def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--directory',type=Path,default=Path('build/web'));p.add_argument('--chromium');args=p.parse_args()
 class Handler(SimpleHTTPRequestHandler):
  def log_message(self,*args):pass
 server=ThreadingHTTPServer(('127.0.0.1',0),partial(Handler,directory=str(args.directory.resolve())));threading.Thread(target=server.serve_forever,daemon=True).start()
 try:
  with sync_playwright()as pw:
   browser=pw.chromium.launch(headless=True,**({'executable_path':args.chromium}if args.chromium else{}));a=Audit(browser,f'http://127.0.0.1:{server.server_port}')
   a.route('Table')
   heights=[0,20,24,32,32,40,48,56,64,80,104,128,152,200,264]
   for density in [0,1]:
    a.configure('density',density)
    for size in range(1,15):
     a.configure('design-size',size)
     root=a.target('Recent workspace files',26);assert root['f'][24:26]==[5,3]
     header=a.target('Name',29);assert header['f'][22:24]==[1,1]and header['f'][26]
     assert abs(header['f'][4]-heights[size]*(.875 if density else 1))<1,(density,size,header)
     cells=[s for s in a.snapshot()if s['f'][0]==28];assert len(cells)==10
     assert all(s['name']!='Cell'and s['f'][22]>1 and s['f'][23]>0 for s in cells)
     paints=a.page.evaluate(PAINT)
     text=next(c for c in paints if c['text']=='Name')
     assert text['b'][1]>=header['f'][2]and text['b'][1]+text['b'][3]<=header['f'][2]+header['f'][4]+.5
     assert a.page.evaluate('cuiGallery.exports.gallery_error()')==0
   a.configure('density',0);a.route('DataTable');a.configure('table-selection',2)
   a.target('Workspace files',31)
   header=a.target('Name',29)
   for sort in [2,1,0]:
    a.tap(a.target('Name',29));assert a.value(header,8)==sort
   # Selection opt-out retains base action behavior and rejects row/cell selection.
   a.tap(a.target('Actions off',1));a.tap(a.target('Select on',1))
   before=[s['id']for s in a.snapshot()if s['f'][0]==30 and s['f'][11]]
   a.tap(a.target('Inspect',1))
   assert any('inspections: 1'in t for t in a.texts())
   after=[s['id']for s in a.snapshot()if s['f'][0]==30 and s['f'][11]];assert after==before
   a.tap(a.target('Select off',1))
   cell=a.target('Ready',30);assert cell['f'][26]and not cell['f'][5]
   a.tap(cell);assert a.value(cell,11)==0
   a.tap(a.target('Status',29));assert a.target('Status',29)['f'][8]==2
   a.page.set_viewport_size({'width':390,'height':1200});a.route('DataTable')
   a.tap(a.target('Inspect',1));assert any('inspections: 3'in t for t in a.texts()),a.texts()
   a.configure('disabled',True);assert a.target('Inspect',1)['f'][5]
   a.configure('disabled',False)
   a.route('Table');a.configure('design-size',14)
   owner=a.target(predicate=lambda s:s['f'][17]and s['f'][20]>40)
   before=a.value(owner,18);a.drag(owner,-80,0,rx=.5,ry=.5)
   assert a.value(owner,18)>before
   assert a.page.evaluate('cuiGallery.exports.gallery_error()')==0
   assert not a.errors,a.errors
   a.page.close()
   appearance = Audit(browser,f'http://127.0.0.1:{server.server_port}')
   check_table_appearance(appearance)
   check_table_columns(appearance)
   check_table_spans(appearance)
   check_table_cell_style(appearance)
   check_table_sections(appearance)
   check_table_live_cell(appearance)
   check_data_table_appearance(appearance)
   check_data_table_padding(appearance)
   check_pinned_data_table(appearance)
   check_loading_data_table(appearance)
   check_live_data_table(appearance)
   check_paged_data_table(appearance)
   check_data_table_footer(appearance)
   assert appearance.page.evaluate('cuiGallery.exports.gallery_error()') == 0
   assert not appearance.errors, appearance.errors
   appearance.page.close()
   check_indexed_data_table(Audit(browser,f'http://127.0.0.1:{server.server_port}'))
   browser.close()
 finally:server.shutdown()
 print('Table selection contracts browser passed')
if __name__=='__main__':main()
