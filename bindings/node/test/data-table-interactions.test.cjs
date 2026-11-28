'use strict';
const assert = require('node:assert/strict');
const {test} = require('node:test');
const c = require('../index.cjs');

const rows = [['Notes', 'Draft'], ['Guide', 'Ready']];
const keys = [11, 0xffffffff];
const CTRL = 2;

function matrix() {
  return c.data_table('Messages').table_data(['Subject', 'Status'], rows, keys)
    .selection_mode('cell');
}

function press(app, {x, y, width, height}, button = 'primary') {
  const cx = x + width / 2, cy = y + height / 2;
  app.pointer('down', cx, cy, button).pointer('up', cx, cy, button);
}

function resize(app, {x, y, width, height}, ...deltas) {
  const grip = x + width - 6, cy = y + height / 2;
  app.pointer('down', grip, cy);
  for (const delta of deltas) app.pointer('move', grip + delta, cy);
  app.pointer('up', grip + deltas.at(-1), cy);
}

function layouts() {
  return [{width: 104, minimum: 80, maximum: 150, resizable: true, movable: true},
    {width: 112, movable: true}];
}

test('numbered row headers deliver ordered copied records and preserve cell selection', () => {
  const app = new c.App({width: 550, height: 370});
  const table = matrix().configure_table_row_headers(true, 48), seen = [];
  try {
    assert(app.supports_data_table_row_headers() && app.supports_data_table_row_header_events());
    assert(app.interaction_notification_categories_v1().includes('data-table-row-header'));
    app.mount(c.column().children(table)).step_only();
    press(app, table.table_cell_bounds(0, 0));
    app.step_only();
    assert.equal(app.poll_interaction_notification_v1().kind, 'table-change');
    table.on_data_table_row_header_event(function (event) {
      assert.equal(this, table);
      assert.equal(event.node, table);
      seen.push(event);
    });
    const rect = table.table_row_header_bounds(0xffffffff);
    assert.equal(rect.width, 48);
    press(app, rect, 'secondary');
    press(app, rect);
    press(app, rect);
    app.step_only();
    assert.equal(seen.length, 0);
    assert.equal(app._dispatch(), 3);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(seen.map(e => [e.reason, e.phase, e.rowKey, e.source, e.eventIndex]),
      [['context', 'request', 0xffffffff, 'pointer', 0],
       ['activate', 'activate', 0xffffffff, 'pointer', 3],
       ['activate', 'activate', 0xffffffff, 'pointer', 5]]);
    assert(seen.every(e => Object.isFrozen(e) && e.hasFrame && e.frame === seen[0].frame));
    assert.deepEqual([table.table_state().row, table.table_state().column], [11, 1]);

    table.on_data_table_row_header_event(null);
    table.table_data(['Subject', 'Status'], [...rows].reverse(), [...keys].reverse());
    app.step_only();
    const refreshed = table.table_row_header_bounds(0xffffffff);
    assert.equal(refreshed.width, 48);
    assert(refreshed.y < rect.y);
    press(app, refreshed);
    app.step_only();
    const event = app.poll_interaction_notification_v1();
    assert.deepEqual([event.kind, event.rowKey], ['data-table-row-header', 0xffffffff]);
    table.configure_table_row_headers(false);
    app.step_only();
    assert.throws(() => table.table_row_header_bounds(0xffffffff));
  } finally {
    app.dispose();
  }
  assert.equal(seen[0].rowKey, 0xffffffff);
});

test('older providers can negotiate row-header layout and events independently', () => {
  const addon = require(process.env.CUI_NODE_ADDON);
  const layout = addon.supportsTableRowHeaders, events = addon.supportsTableRowHeaderEvents;
  const app = new c.App();
  try {
    const table = matrix().configure_table_row_headers().capture_data_table_row_header_events();
    const root = c.column().children(table);
    addon.supportsTableRowHeaders = () => false;
    assert(!app.supports_data_table_row_headers());
    assert.throws(() => app.mount(root), /row header layout unavailable/);
    addon.supportsTableRowHeaders = layout;
    addon.supportsTableRowHeaderEvents = () => false;
    assert(!app.supports_data_table_row_header_events());
    assert.throws(() => app.mount(root), /row header notifications unavailable/);
    table.capture_data_table_row_header_events(false);
    app.mount(root).step_only();
    assert.throws(() => table.on_data_table_row_header_event(() => {}), /notifications unavailable/);
    assert.throws(() => table.configure_table_row_headers(true, Infinity), /must be zero/);
    assert.equal(table.table_row_header_bounds(11).width, 40);
    assert.throws(() => table.table_row_header_bounds(0), /invalid DataTable row key/);
  } finally {
    addon.supportsTableRowHeaders = layout;
    addon.supportsTableRowHeaderEvents = events;
    app.dispose();
  }
});

test('passive content follows keyed rows and source columns', () => {
  const app = new c.App({width: 560, height: 380});
  const addon = require(process.env.CUI_NODE_ADDON);
  const probe = addon.supportsTableContent;
  const subject = c.label('Guide'), stage = c.label('Stage');
  const slot = c.data_table_content('guide', keys[1], 0).children(c.badge('new', 'New'), subject);
  const table = matrix().configure_table_columns([
    {width: 104, movable: true}, {width: 112, movable: true},
  ]).children(slot, c.data_table_content('stage', 0, 1).children(stage));
  const root = c.column().children(table);
  try {
    assert.throws(() => c.data_table_content('overflow', 2 ** 32, 0));
    assert.throws(() => c.data_table_content('column', 0, 16));
    assert.throws(() => c.column().children(c.data_table_content('orphan', 0, 0)), /direct child/);
    assert.throws(() => matrix().children(c.label('ordinary')), /direct child/);
    assert.throws(() => matrix().children(c.data_table_content('one', 0, 0),
      c.data_table_content('two', 0, 0)), /distinct/);
    assert.throws(() => app.mount(c.column().children(
      matrix().children(c.data_table_content('unknown', 99, 0)))), /outside/);
    assert.throws(() => app.mount(c.column().children(
      matrix().children(c.data_table_content('active', 0, 0).children(
        c.column().children(c.button('open')))))), /passive/);
    addon.supportsTableContent = () => false;
    assert.equal(app.supports_data_table_content(), false);
    assert.throws(() => app.mount(root), /content unavailable/);
    addon.supportsTableContent = probe;
    assert.equal(app.supports_data_table_content(), true);
    app.mount(root).step_only();
    const before = subject.bounds();
    press(app, table.table_header_bounds(0));
    app.key('down', 'right', CTRL).step_only();
    table.table_data(['Subject', 'Status'], [rows[1], rows[0]], [keys[1], keys[0]]);
    app.step_only();
    const after = subject.bounds();
    const cell = table.table_cell_bounds(0, 0);
    const heading = stage.bounds();
    const header = table.table_header_bounds(1);
    assert(after.x > before.x && after.y < before.y);
    assert(after.x >= cell.x && after.y >= cell.y);
    assert(heading.x >= header.x && heading.x + heading.width <= header.x + header.width);
    slot.remove();
    assert.throws(() => subject.bounds());
  } finally {
    addon.supportsTableContent = probe;
    app.dispose();
  }
});

test('loading replaces body rows and pauses demand until explicitly cleared', () => {
  const app = new c.App({width: 540, height: 370});
  const addon = require(process.env.CUI_NODE_ADDON);
  const probe = addon.supportsTableLoading;
  const table = matrix().table_loading().configure_load_more({threshold: 16});
  try {
    const root = c.column().children(table);
    addon.supportsTableLoading = () => false;
    assert.equal(app.supports_data_table_loading(), false);
    assert.throws(() => app.mount(root), /loading unavailable/);
    addon.supportsTableLoading = probe;
    assert.equal(app.supports_data_table_loading(), true);
    app.mount(root).step_only();
    assert.throws(() => table.table_cell_bounds(0, 0));
    assert.equal(table.poll_load_more(), undefined);
    table.table_data(['Subject', 'Status'], [rows[1]], [keys[1]]);
    app.step_only();
    assert.equal(table.poll_load_more(), undefined);
    assert.throws(() => table.table_loading(1), TypeError);
    table.table_loading(false);
    app.step_only();
    assert(table.table_cell_bounds(0, 0).width > 0);
    assert.equal(table.poll_load_more().lastRowKey, keys[1]);
  } finally {
    addon.supportsTableLoading = probe;
    app.dispose();
  }
});

test('a pin stays fixed while other columns scroll and survives keyed updates', () => {
  const app = new c.App({width: 360, height: 280});
  const addon = require(process.env.CUI_NODE_ADDON);
  const probe = addon.supportsTableColumnPinning;
  const table = matrix().visual_size(168, 160).pin_table_columns(1);
  try {
    const root = c.column().children(table);
    addon.supportsTableColumnPinning = () => false;
    assert.equal(app.supports_data_table_column_pinning(), false);
    assert.throws(() => app.mount(root), /pinning unavailable/);
    addon.supportsTableColumnPinning = probe;
    assert.equal(app.supports_data_table_column_pinning(), true);
    app.mount(root).step_only();
    assert.equal(table.table_pinned_column_count(), 1);
    const fixed = table.table_cell_bounds(0, 0), moving = table.table_cell_bounds(0, 1);
    app.scroll(moving.x + 8, moving.y + 8, -1, 0).step_only();
    assert.deepEqual(table.table_cell_bounds(0, 0), fixed);
    assert(table.table_cell_bounds(0, 1).x < moving.x);
    for (const invalid of [true, -1, 3, 1.5])
      assert.throws(() => table.pin_table_columns(invalid), RangeError);
    table.table_data(['Subject', 'Status'], [...rows].reverse(), [...keys].reverse())
      .configure_table_columns(null);
    assert.equal(table.table_pinned_column_count(), 1);
    table.table_data(['Subject', 'Status'], rows);
    assert.equal(table.table_pinned_column_count(), 0);
    app.step_only();
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    addon.supportsTableColumnPinning = probe;
    app.dispose();
  }
});

test('column geometry is copied, typed and stable through a keyed refresh', () => {
  const app = new c.App({width: 550, height: 370});
  const options = layouts(), events = [], summaries = [];
  const table = matrix().configure_table_columns(options)
    .on_change(event => summaries.push(event.text))
    .on_data_table_column_event(function (event) {
      assert.equal(this, table);
      assert.equal(event.node, table);
      events.push(event);
    });
  options[0].width = 280;
  try {
    assert(app.supports_data_table_columns() && app.supports_data_table_column_events());
    assert(app.interaction_notification_categories_v1().includes('data-table-geometry'));
    app.mount(c.column().children(table)).step_only();
    assert.deepEqual(table.table_column_layout(0), {layout: layouts()[0], displayIndex: 0});
    resize(app, table.table_header_bounds(0), 10, 100);
    app.step_only();
    assert.equal(table.table_column_layout(0).layout.width, 150);
    assert.equal(events.length, 0);
    assert.equal(app._dispatch(), 2);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(events.map(e => [e.reason, e.column, e.source, e.eventIndex, e.previousWidth, e.width]),
      [['width', 1, 'pointer', 1, 104, 114], ['width', 1, 'pointer', 2, 114, 150]]);
    assert(events.every(e => Object.isFrozen(e) && e.phase === 'change'));
    press(app, table.table_header_bounds(0));
    app.key('down', 'right', CTRL).step_only();
    assert.equal(app._dispatch(), 2);
    assert.equal(summaries.length, 1);
    const move = events.at(-1);
    assert.deepEqual([move.reason, move.column, move.previousIndex, move.index, move.source, move.eventIndex],
      ['move', 1, 0, 1, 'keyboard', 2]);
    table.table_data(['Subject', 'State'], [...rows].reverse(), [...keys].reverse());
    assert.equal(table.current_cell(0, 0), 'Guide');
    assert.equal(table.table_column_layout(0).displayIndex, 1);
    assert.equal(table.table_column_layout(0).layout.width, 150);
    table.configure_table_columns(null);
    assert.equal(table.table_column_layout(0).displayIndex, 0);
    assert.equal(table.table_column_layout(0).layout.width, 100);
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
  assert.equal(events.at(-1).index, 1);
});

test('column layout and capture negotiate independently and share the queue', () => {
  const addon = require(process.env.CUI_NODE_ADDON);
  const supports = addon.supportsTableColumnEvents;
  const app = new c.App({width: 550, height: 370});
  const table = matrix().configure_table_columns(layouts());
  try {
    addon.supportsTableColumnEvents = () => false;
    assert.equal(app.supports_data_table_column_events(), false);
    app.mount(c.column().children(table)).step_only();
    assert.throws(() => table.capture_data_table_column_events(), /column notifications unavailable/);
    assert.throws(() => table.configure_table_columns([{width: Infinity}, {width: 112}]), /finite bounds/);
    assert.equal(table.table_column_layout(0).layout.width, 104);
    addon.supportsTableColumnEvents = supports;
    table.capture_data_table_column_events();
    resize(app, table.table_header_bounds(0), 10);
    app.step_only();
    const event = app.poll_interaction_notification_v1();
    assert.deepEqual([event.kind, event.reason, event.width], ['data-table-geometry', 'width', 114]);
    resize(app, table.table_header_bounds(0), 12);
    app.step_only();
    assert.equal(app.poll_notification_v1(), undefined);
    assert.equal(app.poll_interaction_notification_v1(), undefined);
    table.table_data(['Subject', 'Status'], [['New', 'Ready']]);
    assert.equal(table.table_column_layout(0).layout.width, 100);
  } finally {
    addon.supportsTableColumnEvents = supports;
    app.dispose();
  }
});

test('per-operation callbacks preserve order and legacy summaries', () => {
  const app = new c.App({width: 550, height: 370});
  const seen = [], summaries = [];
  const table = matrix().on_change(event => summaries.push(event.text));
  try {
    assert.equal(app.supports_data_table_interactions(), true);
    const actions = c.button_group('actions').children(c.button('refresh')).selection('single');
    app.mount(c.column().children(table, actions)).step_only();
    press(app, table.table_cell_bounds(0, 0));
    app.step_only();
    assert.equal(app.poll_interaction_notification_v1().kind, 'table-change');
    assert.equal(app.poll_interaction_notification_v1(), undefined);

    table.on_data_table_interaction(function (event) {
      assert.equal(this, table);
      assert.equal(event.node, table);
      assert(Object.isFrozen(event));
      seen.push(event);
    });
    table.table_data(['Subject', 'Status'], rows, keys);
    app.step_only();
    const header = table.table_header_bounds(1);
    press(app, table.table_cell_bounds(1, 1));
    app.key('down', 'enter');
    press(app, header);
    press(app, header);
    press(app, header, 'secondary');
    app.step_only();
    assert.deepEqual(seen, []);
    assert.equal(app._dispatch(), 8);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(seen.map(value => [value.reason, value.phase, value.source, value.eventIndex]),
      [['selection', 'change', 'pointer', 1], ['activate', 'activate', 'pointer', 1],
       ['activate', 'activate', 'keyboard', 2], ['sort', 'change', 'pointer', 4],
       ['sort', 'change', 'pointer', 6], ['context', 'request', 'pointer', 7]]);
    assert(seen.every(value => value.frame === seen[0].frame && value.hasFrame));
    const [selection, pointer, keyboard, firstSort, lastSort, context] = seen;
    assert.deepEqual([selection.previousRowKey, selection.rowKey, selection.previousColumn,
      selection.column, selection.mode], [11, 0xffffffff, 1, 2, 'cell']);
    for (const value of [pointer, keyboard])
      assert.deepEqual([value.rowKey, value.column], [0xffffffff, 2]);
    assert.deepEqual([firstSort.previousDirection, firstSort.direction,
      lastSort.previousDirection, lastSort.direction], ['default', 'ascending', 'ascending', 'descending']);
    assert.deepEqual([context.rowKey, context.column, context.area], [0, 2, 'column-header']);
    assert.deepEqual(summaries.map(value => JSON.parse(value).reason), ['selection', 'sort']);

    table.on_data_table_interaction(null);
    press(app, table.table_cell_bounds(1, 1), 'secondary');
    app.step_only();
    const cell = app.poll_interaction_notification_v1();
    assert.deepEqual([cell.phase, cell.area, cell.rowKey], ['request', 'cell', 0xffffffff]);
    table.capture_data_table_interactions(false);
    press(app, table.table_cell_bounds(1, 1), 'secondary');
    app.step_only();
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
  assert.equal(seen[0].rowKey, 0xffffffff);
});

test('manual and legacy polls share the queue and keep distinct record kinds', () => {
  const app = new c.App({width: 550, height: 370});
  try {
    const table = matrix().capture_data_table_interactions();
    assert(app.interaction_notification_categories_v1().includes('data-table-interaction'));
    app.mount(c.column().children(table)).step_only();
    const header = table.table_header_bounds(0);
    press(app, header, 'secondary');
    app.step_only();
    assert.equal(app.poll_notification_v1(), undefined);
    assert.equal(app.poll_interaction_notification_v1(), undefined);
    press(app, header);
    app.step_only();
    const action = app.poll_interaction_notification_v1();
    assert.deepEqual([action.kind, action.reason, action.column], ['data-table-interaction', 'sort', 1]);
    assert.equal(app.poll_interaction_notification_v1().kind, 'table-change');
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
});

test('optional capability is checked before mount and before late registration', () => {
  const addon = require(process.env.CUI_NODE_ADDON);
  const support = addon.supportsDataTableInteractions;
  const app = new c.App({width: 550, height: 370});
  try {
    const table = matrix().capture_data_table_interactions();
    assert.throws(() => c.label('Other').capture_data_table_interactions(), /requires DataTable/);
    assert.throws(() => table.capture_data_table_interactions(1), /must be boolean/);
    assert.throws(() => table.on_data_table_interaction(undefined), /a callback or null/);
    const empty = c.column().children(c.data_table().capture_data_table_interactions());
    assert.throws(() => app.mount(empty), /require column headers/);
    addon.supportsDataTableInteractions = () => false;
    const root = c.column().children(table);
    assert.equal(app.supports_data_table_interactions(), false);
    assert.throws(() => app.mount(root), /unavailable/);
    table.capture_data_table_interactions(false);
    app.mount(root).step_only();
    assert.throws(() => table.on_data_table_interaction(() => {}), /unavailable/);
    press(app, table.table_cell_bounds(0, 0));
    app.step_only();
    assert.equal(app.poll_notification_v1().kind, 'table-change');
  } finally {
    addon.supportsDataTableInteractions = support;
    app.dispose();
  }
});
