// SPDX-License-Identifier: MIT
'use strict';
const assert = require('node:assert/strict');
const {test} = require('node:test');
const c = require('../index.cjs');

const headers = ['Subject', 'Status'];
const rows = [['First', 'Ready'], ['Second', 'Draft'], ['Third', 'Ready']];
const keys = [31, 11, 0xffffffff];
const SHIFT = 1, CTRL = 2;
const pair = (rowKey, column = 0) => ({rowKey, column});

function matrix() {
  return c.data_table('messages').visual_size(340, 150).table_data(headers, rows, keys);
}

function click(app, {x, y, width, height}) {
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2);
}

test('selection snapshots dispatch in input order and survive a keyed refresh', () => {
  const app = new c.App({width: 530, height: 390});
  const seen = [], order = [];
  const table = matrix().configure_table_multi_selection(8)
    .on_change(() => order.push('summary'))
    .on_data_table_selection_set(function (event) {
      assert.equal(this, table);
      assert.equal(event.node, table);
      assert.equal(event.mode, 'row');
      assert.equal(event.hasFrame, true);
      seen.push(event);
      order.push(event.kind);
      if (seen.length === 1) table.table_data(headers, [rows[2], rows[1]], [keys[2], keys[1]]);
    });
  const view = c.button('view').label('Grid').on_click(() => order.push('button'));
  const group = c.button_group('views').children(view).selection('single')
    .on_change(() => order.push('group'));
  try {
    assert(app.supports_data_table_multi_selection());
    assert(app.supports_data_table_selection_set_events());
    assert(app.interaction_notification_categories_v1().includes('data-table-selection-set'));
    app.mount(c.column().children(table, group)).step_only();
    click(app, table.table_cell_bounds(0, 0));
    app.key('down', 'down', SHIFT).key('down', 'down', SHIFT).key('down', 'enter', CTRL);
    click(app, view.bounds());
    app.step_only();
    assert.deepEqual(order, []);
    assert.deepEqual(table.table_selection_set().map(entry => entry.rowKey).sort(), [11, 31]);
    assert.equal(app._dispatch(), 7);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(order, [...Array(4).fill('data-table-selection-set'), 'summary', 'button', 'group']);
    assert.deepEqual(table.table_selection_set(), [pair(11)]);
    assert.deepEqual(seen.map(event => [event.source, event.eventIndex]),
      [['pointer', 1], ['keyboard', 2], ['keyboard', 3], ['keyboard', 4]]);
  } finally {
    app.dispose();
  }
  assert.deepEqual(seen.map(event => event.previous), [
    [], [pair(31)], [pair(11), pair(31)], [pair(11), pair(31), pair(keys[2])],
  ]);
  assert.deepEqual(seen.at(-1).primary, pair(keys[2]));
  assert.deepEqual(seen.at(-1).value, [pair(11), pair(31)]);
  assert(Object.isFrozen(seen[0]) && Object.isFrozen(seen[0].primary) &&
    Object.isFrozen(seen[0].value) && Object.isFrozen(seen[0].value[0]));
});

test('selection configuration copies initial pairs, validates and resets without events', () => {
  const app = new c.App();
  const table = matrix().selection_mode('cell').configure_table_multi_selection(3);
  const source = [pair(31, 1), pair(11, 2)];
  table.replace_table_selection_set(source).capture_data_table_selection_sets();
  source[0].rowKey = 99;
  source.pop();
  assert.deepEqual(table.table_selection_set(), [pair(31, 1), pair(11, 2)]);
  for (const capacity of [-1, 4097, true, 1.5, 1])
    assert.throws(() => table.configure_table_multi_selection(capacity), /capacity/);
  assert.throws(() => table.replace_table_selection_set([pair(42, 1)]), /bound keys/);
  assert.throws(() => table.replace_table_selection_set([pair(11, 1), pair(11, 1)]), /distinct/);
  assert.throws(() => table.replace_table_selection_set([pair(11)]), /DataTable mode/);
  table.table_data(headers, rows.slice(1), keys.slice(1));
  try {
    app.mount(c.column().children(table)).step_only();
    assert.deepEqual(table.table_selection_set(), [pair(11, 2)]);
    assert(Object.isFrozen(table.table_selection_set()[0]));
    table.replace_table_selection_set([pair(keys[2], 2), pair(11, 1)]);
    assert.throws(() => table.configure_table_multi_selection(1));
    assert.deepEqual(table.table_selection_set(), [pair(keys[2], 2), pair(11, 1)]);
    table.table_data(headers, rows);
    assert.deepEqual(table.table_selection_set(), []);
    table.selection_mode('column').replace_table_selection_set([pair(0, 2)]);
    assert.deepEqual(table.table_selection_set(), [pair(0, 2)]);
    table.replace_table_selection_set([]).configure_table_multi_selection(0);
    assert.throws(() => table.table_selection_set(), /nonzero capacity/);
    app.step_only();
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
});

test('manual capture shares the FIFO and capability checks leave ordinary table APIs usable', () => {
  const app = new c.App();
  const table = matrix().configure_table_multi_selection(3).capture_data_table_selection_sets();
  try {
    const original = app.supports_data_table_selection_set_events;
    app.supports_data_table_selection_set_events = () => false;
    assert(app.supports_data_table_multi_selection());
    const root = c.column().children(table);
    assert.throws(() => app.mount(root), /selection-set notifications unavailable/);
    table.capture_data_table_selection_sets(false);
    app.mount(root).step_only();
    assert.throws(() => table.capture_data_table_selection_sets(), /selection-set notifications unavailable/);
    assert.deepEqual(table.table_selection_set(), []);
    app.supports_data_table_selection_set_events = original;
    table.capture_data_table_selection_sets();
    click(app, table.table_cell_bounds(0, 0));
    app.step_only();
    table.capture_data_table_selection_sets(false);
    const exact = app.poll_interaction_notification_v1();
    assert.deepEqual([exact.kind, exact.previous, exact.value], ['data-table-selection-set', [], [pair(31)]]);
    assert.equal(app.poll_interaction_notification_v1().kind, 'table-change');
    assert.equal(app._dispatch(), 0);
    table.capture_data_table_selection_sets();
    click(app, table.table_cell_bounds(1, 0));
    app.step_only();
    assert.equal(app.poll_notification_v1().legacy.value, 11);
    assert.equal(app.poll_interaction_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
});
