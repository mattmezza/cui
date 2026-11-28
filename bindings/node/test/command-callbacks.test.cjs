'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');
const native = require(process.env.CUI_NODE_ADDON);

const legacyProvider = process.env.CUI_EXPECT_LEGACY_COMMAND_CALLBACKS === '1';
const capacityFixture = process.env.CUI_VALUE_FIXTURE === 'command-capacity';
const current = {skip: legacyProvider || capacityFixture};
const menuCategory = 1 << 12;
const commandCategory = 1 << 16;

function clickBounds(app, {x, y, width, height}) {
  assert.ok(width > 0 && height > 0);
  const centerX = x + width / 2;
  const centerY = y + height / 2;
  app.pointer('down', centerX, centerY).pointer('up', centerX, centerY).step_only();
}

function click(app, node) {
  clickBounds(app, node.bounds());
}

function press(app, key) {
  app.key('down', key).key('up', key);
}

function filter(app, palette, query) {
  palette.label(query);
  app.step_only();
}

test('Command keeps same-step order, repeated confirmations and keyboard evidence', current, () => {
  const calls = [];
  const unexpected = () => assert.fail('typed callback already owns this record');
  const open = cui.item('open', 'Open report').on_click(unexpected);
  const exportReport = cui.item('export', 'Export report').on_click(unexpected);
  const palette = cui.command('actions').children(open, exportReport).on_change(unexpected);
  function record(event) {
    assert.equal(this, palette);
    calls.push(event);
  }
  palette.on_command_change(record).on_command_activate(record);
  const app = new cui.App();
  try {
    assert.equal(app.supports_command_notifications(), true);
    app.mount(cui.column().children(palette));
    app.step_only();
    press(app, 'tab');
    app.step_only();
    for (const key of ['down', 'enter', 'enter']) press(app, key);
    assert.equal(app.step(), 3);
    const [selection, first, second] = calls;
    assert.deepEqual(calls.map(event => event.reason), ['selection', 'activate', 'activate']);
    assert.deepEqual(calls.map(event => event.eventIndex), [0, 2, 4]);
    assert.ok(calls.every(event => event.kind === 'command' && event.source === 'keyboard' &&
      event.frame === selection.frame && typeof event.frame === 'bigint'));
    assert.deepEqual([selection.node, selection.relatedNode, selection.query, selection.legacy.type],
      [palette, exportReport, '', 2]);
    assert.deepEqual([first.node, first.relatedNode, first.query, first.legacy.type],
      [exportReport, palette, undefined, 1]);
    assert.deepEqual(first.handle, second.handle);
    assert.equal(app._dispatch(), 0);
    palette.disabled();
    app.step_only();
    press(app, 'enter');
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
  assert.throws(() => { calls[1].relatedHandle.slot = 0; }, TypeError);
});

test('Command handlers are independent and manual polling consumes the same records', current, () => {
  const calls = [];
  const legacy = [];
  const status = cui.input('status', 'Ready');
  const exportReport = cui.item('export', 'Résumé export').on_click(event => legacy.push(event));
  const palette = cui.command('actions').children(cui.item('open', 'Open'), exportReport)
    .on_change(event => legacy.push(event)).on_command_change(event => calls.push(event));
  const app = new cui.App();
  try {
    app.mount(cui.column().children(palette, status));
    app.step_only();
    filter(app, palette, '  résumé ');
    clickBounds(app, palette.item_bounds(exportReport));
    assert.equal(app._dispatch(), 3);
    assert.deepEqual(calls.map(event => event.reason), ['selection', 'query']);
    assert.ok(calls.every(event => event.query === '  résumé ' &&
      event.source === 'programmatic' && event.eventIndex === undefined));
    assert.deepEqual(legacy.map(event => event.node), [exportReport]);

    palette.on_command_change(null).on_command_activate(function (event) {
      assert.equal(this, palette);
      calls.push(event);
      status.label('Exported');
      palette.on_command_activate(null);
    });
    filter(app, palette, 'résumé');
    clickBounds(app, palette.item_bounds(exportReport));
    clickBounds(app, palette.item_bounds(exportReport));
    assert.equal(app._dispatch(), 3);
    assert.deepEqual(legacy.map(event => event.node), [exportReport, palette, exportReport]);
    const picked = calls.at(-1);
    assert.deepEqual([picked.reason, picked.source, picked.eventIndex], ['activate', 'pointer', 1]);
    assert.equal(status.current_text(), 'Exported');

    palette.on_command_activate(event => calls.push(event));
    clickBounds(app, palette.item_bounds(exportReport));
    assert.throws(() => native.pollCommandDispatchEvent(app.handle, menuCategory),
      /invalid Command dispatch categories/);
    assert.throws(() => native.pollCommandDispatchEvent(app.handle, commandCategory | 1 << 4),
      /invalid Command dispatch categories/);
    assert.throws(() => native.pollMenuDispatchEvent(app.handle, menuCategory | commandCategory),
      /invalid Menu dispatch categories/);
    assert.equal(app.poll_value_notification_v1().kind, 'activation');
    clickBounds(app, palette.item_bounds(exportReport));
    const manual = app.poll_interaction_notification_v1();
    assert.deepEqual([manual.reason, manual.handle, manual.relatedHandle],
      ['activate', picked.handle, picked.relatedHandle]);
    assert.equal(app._dispatch(), 0);
    assert.equal(calls.length, 3);
  } finally {
    app.dispose();
  }
});

test('Command opt-in starts on the next drain and preserves shared FIFO ordering', current, () => {
  const calls = [];
  const capture = event => calls.push(event);
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('formats', 'Formats').children(csv).on_menu_command(capture);
  const field = cui.input('title', 'Report').on_submit(capture);
  const choice = cui.button('Grid').on_click(capture);
  const group = cui.button_group('layout').children(choice).selection('single').on_change(capture);
  const confirm = cui.button('Confirm').dialog_action('confirm').on_dialog_action(capture);
  const dialog = cui.dialog('publish', 'Publish?').dialog_options({centered: true})
    .children(cui.dialog_slot('footer', 'footer').children(confirm)).on_close_notification(capture);
  const exportReport = cui.item('export', 'Export').on_click(capture);
  const palette = cui.command('actions').children(cui.item('open', 'Open'), exportReport)
    .on_change(capture);
  const enable = cui.button('Enable callbacks').on_click(() =>
    palette.on_command_change(capture).on_command_activate(capture));
  const app = new cui.App({height: 720});
  try {
    app.mount(cui.column().gap(8).children(enable, palette, menu, field, group, dialog));
    app.step_only();
    click(app, enable);
    filter(app, palette, 'export');
    clickBounds(app, palette.item_bounds(exportReport));
    assert.equal(app._dispatch(), 4);
    assert.deepEqual(calls.map(event => event.node), [palette, palette, exportReport]);
    assert.ok(calls.every(event => typeof event.frame === 'number'));
    calls.length = 0;

    click(app, menu);
    click(app, csv);
    click(app, choice);
    filter(app, palette, 'Export');
    clickBounds(app, palette.item_bounds(exportReport));
    click(app, field);
    press(app, 'enter');
    app.step_only();
    dialog.open();
    app.step_only();
    click(app, confirm);
    assert.equal(app._dispatch(), 8);
    assert.deepEqual(calls.map(event => event.kind), [
      'menu-command', undefined, 'button-group-change', 'command', 'command', 'input-submit',
      'dialog-action', 'surface-close',
    ]);
    assert.equal(calls[0].commandNode, csv);
    assert.deepEqual(calls[2].selectedButtons, [choice]);
    assert.deepEqual([calls[3].reason, calls[4].reason, calls[5].text], ['query', 'activate', 'Report']);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
});

test('Command removal skips stale origins and disposal stops delivery', current, () => {
  const calls = [];
  const removeApp = new cui.App();
  const exportReport = cui.item('export', 'Export');
  const palette = cui.command('actions').children(exportReport).on_command_activate(event => calls.push(event));
  const remove = cui.button('Remove').on_click(() => palette.remove());
  try {
    removeApp.mount(cui.column().gap(8).children(remove, palette));
    removeApp.step_only();
    click(removeApp, remove);
    clickBounds(removeApp, palette.item_bounds(exportReport));
    assert.equal(removeApp._dispatch(), 1);
    assert.deepEqual(calls, []);
  } finally {
    removeApp.dispose();
  }

  const app = new cui.App();
  const openReport = cui.item('open', 'Open');
  const other = cui.command('other').children(openReport).on_command_activate(event => {
    calls.push(event);
    app.dispose();
  });
  try {
    app.mount(cui.column().children(other));
    app.step_only();
    clickBounds(app, other.item_bounds(openReport));
    clickBounds(app, other.item_bounds(openReport));
    assert.equal(app._dispatch(), 1);
    assert.equal(app.disposed, true);
    assert.equal(calls[0].node, openReport);
    assert.throws(() => other.on_command_activate(null), /disposed/);
  } finally {
    app.dispose();
  }
});

test('missing capabilities reject Command opt-in before mount or handler replacement',
  {skip: capacityFixture}, () => {
    assert.throws(() => cui.item('item').on_command_activate(null), /require Command/);
    assert.throws(() => cui.command('empty').on_command_change(1), /callback or null/);
    const calls = [];
    const capture = event => calls.push(event);
    const reject = () => assert.fail('unsupported callback registered');
    const exportReport = cui.item('export', 'Export').on_click(capture);
    const palette = cui.command('actions').children(cui.item('open', 'Open'), exportReport)
      .on_change(capture).on_command_change(reject).on_command_activate(reject);
    const root = cui.column().children(palette);
    const app = new cui.App();
    const poll = native.pollCommandDispatchEvent;
    try {
      if (!legacyProvider) native.pollCommandDispatchEvent = undefined;
      assert.equal(app.supports_command_notifications(), !legacyProvider);
      assert.throws(() => app.mount(root), /Command notifications unavailable/);
      assert.equal(app.root, null);
      assert.equal(app.nodes.size, 0);
      palette.on_command_change(null).on_command_activate(null);
      app.mount(root);
      app.step_only();
      if (!legacyProvider) {
        native.pollCommandDispatchEvent = poll;
        palette.on_command_activate(capture);
        native.pollCommandDispatchEvent = undefined;
      }
      assert.throws(() => palette.on_command_change(reject), /Command notifications unavailable/);
      assert.throws(() => palette.on_command_activate(reject), /Command notifications unavailable/);
      native.pollCommandDispatchEvent = poll;
      filter(app, palette, 'export');
      clickBounds(app, palette.item_bounds(exportReport));
      assert.equal(app._dispatch(), 3);
      assert.deepEqual(calls.map(event => event.node), [palette, palette, exportReport]);
      assert.equal(calls[2].kind, legacyProvider ? undefined : 'command');
    } finally {
      native.pollCommandDispatchEvent = poll;
      app.dispose();
    }
  });

test('Command and Menu-only dispatch keeps the ordinary text-buffer limit',
  {skip: !capacityFixture}, () => {
    const app = new cui.App();
    try {
      const menu = cui.menu('formats', 'Formats').on_menu_command(() => {});
      const palette = cui.command('actions').on_command_activate(() => {});
      app.mount(cui.column().children(menu, palette));
      assert.throws(() => app._dispatch(), {message: 'capacity'});
    } finally {
      app.dispose();
    }
  });
