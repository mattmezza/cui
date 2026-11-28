'use strict';
const assert = require('node:assert/strict');
const {App, badge, button, column, data_table, data_table_content, label, root_view} = require('../index.cjs');

const headers = ['Subject', 'Sender'];
const messages = new Map([
  [410, ['Weekly update', 'Morgan']],
  [80, ['Design feedback', 'Alex']],
  [926, ['Release notes', 'Build team']],
]);
const args = process.argv.slice(2);
const multi = args.includes('--multi');
const customContent = args.includes('--content');
const table = data_table('messages').visual_size(480, 190).selection_mode(multi ? 'row' : 'cell');
const status = label('Click a message or drag a column header.');
const SHIFT = 1, CTRL = 2;
let shownKeys = [];
let openedRow;

function show(keys) {
  table.table_data(headers, keys.map(key => messages.get(key)), keys);
  shownKeys = keys;
}

show([...messages.keys()]);
const subjectArt = label(messages.get(80)[0]);
if (customContent) {
  table.children(
    data_table_content('review-subject', 80, 0).gap(6).children(badge('unread', 'New'), subjectArt),
    data_table_content('sender-heading', 0, 1).children(label('From')),
  );
}
table.configure_table_columns([
  {width: 220, minimum: 120, maximum: 320, resizable: true, movable: true},
  {width: 140, minimum: 80, maximum: 220, resizable: true, movable: true},
]).on_data_table_column_event(event => {
  const header = headers[event.column - 1];
  status.label(event.reason === 'width' ? `${header} width ${Math.round(event.width)} px`
    : `${header} moved to position ${event.index + 1}`);
});
table.on_data_table_interaction(event => {
  if (event.reason === 'sort') {
    const keys = [...messages.keys()];
    if (event.direction !== 'default') {
      const column = event.column - 1;
      keys.sort((left, right) => messages.get(left)[column].localeCompare(messages.get(right)[column]));
      if (event.direction === 'descending') keys.reverse();
    }
    show(keys);
  } else if (event.reason === 'activate') {
    status.label(`Open message · ${messages.get(event.rowKey)[0]}`);
  } else if (event.reason === 'context') {
    const subject = event.area === 'column-header' ? headers[event.column - 1] : messages.get(event.rowKey)[0];
    status.label(`Context requested · ${subject}`);
  }
});
table.configure_table_row_headers().on_data_table_row_header_event(event => {
  const subject = messages.get(event.rowKey)[0];
  if (event.reason === 'context') {
    status.label(`Row menu requested · ${subject}`);
  } else {
    openedRow = event.rowKey;
    status.label(`Open message · ${subject}`);
  }
});

const archive = button('archive').label('Archive selected').disabled().on_click(() => {
  const selected = new Set(table.table_selection_set().map(pair => pair.rowKey));
  if (!selected.size) return;
  for (const key of selected) messages.delete(key);
  show(shownKeys.filter(key => !selected.has(key)));
  archive.disabled();
  status.label(`Archived ${selected.size} selected messages.`);
});
if (multi) {
  table.configure_table_multi_selection(32).on_data_table_selection_set(event => {
    archive.disabled(event.value.length === 0);
    status.label(`${event.value.length} messages selected.`);
  });
}

function click(app, {x, y, width, height}) {
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2);
}

const fontPath = args.find(value => value !== '--multi' && value !== '--content');
const app = new App({
  backend: fontPath ? 'sdl' : 'headless', fontPath, title: 'Message inbox', width: 560, height: 330,
});
try {
  if (!app.supports_data_table_interactions() || !app.supports_data_table_columns() ||
      !app.supports_data_table_column_events())
    throw new Error('This inbox needs DataTable interaction and column geometry APIs.');
  if (!app.supports_data_table_row_headers() || !app.supports_data_table_row_header_events())
    throw new Error('This inbox needs retained DataTable row headers.');
  if (multi && (!app.supports_data_table_multi_selection() || !app.supports_data_table_selection_set_events()))
    throw new Error('This inbox needs DataTable selection sets and their typed events.');
  if (customContent && !app.supports_data_table_content())
    throw new Error('This inbox needs DataTable content slots.');
  const content = column().gap(8).children(label('Inbox'), table, status);
  if (multi) content.children(archive);
  app.mount(root_view().padding(16).children(content));
  if (fontPath) {
    app.run();
  } else {
    app.step();
    click(app, table.table_header_bounds(0));
    app.key('down', 'right', CTRL).step();
    assert.equal(table.current_cell(0, 0), 'Design feedback');
    assert.equal(table.table_column_layout(0).displayIndex, 1);
    assert.equal(table.table_column_layout(0).layout.width, 220);
    app.step(); // Complete layout after the sort callback refreshed the keyed rows.
    if (customContent) {
      const {x, y, height} = subjectArt.bounds();
      const cell = table.table_cell_bounds(0, 0);
      assert(x >= cell.x && x < cell.x + cell.width && y >= cell.y && y + height <= cell.y + cell.height);
    }
    click(app, table.table_row_header_bounds(80));
    if (multi) app.key('down', 'down', SHIFT);
    app.step();
    assert.equal(openedRow, 80);
    console.log('The inbox sorted by subject, moved a column and opened a row by key.');
    if (multi) {
      assert.equal(table.table_selection_set().length, 2);
      app.step(); // Render the button's enabled state before sending its next pointer event.
      click(app, archive.bounds());
      app.step();
      assert.equal(table.current_cell(0, 0), 'Weekly update');
      assert.deepEqual(table.table_selection_set(), []);
      console.log('The inbox selected a row range and archived two messages.');
    }
  }
} finally {
  app.dispose();
}
