'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');
const native = require(process.env.CUI_NODE_ADDON);

const legacyProvider = process.env.CUI_EXPECT_LEGACY_MENU_COMMANDS === '1';
const capacityFixture = process.env.CUI_VALUE_FIXTURE === 'menu-capacity';
const current = {skip: legacyProvider || capacityFixture};
const menuCategory = 1 << 12;

function clickBounds(app, {x, y, width, height}) {
  assert.ok(width > 0 && height > 0);
  const centerX = x + width / 2;
  const centerY = y + height / 2;
  app.pointer('down', centerX, centerY).pointer('up', centerX, centerY).step_only();
}

function click(app, node) {
  clickBounds(app, node.bounds());
}

function command(app, menu) {
  click(app, menu);
  app.key('down', 'enter').key('up', 'enter').step_only();
}

test('Menu dispatch repeats accepted commands and keeps manual drains independent', current, () => {
  const calls = [];
  const legacy = [];
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('export', 'Export').children(csv).on_change(event => legacy.push(event));
  menu.on_menu_command(function (event) {
    assert.equal(this, menu);
    calls.push(event);
  });
  const app = new cui.App();
  try {
    app.mount(cui.column().children(menu));
    app.step_only();
    menu.select(csv);
    assert.equal(app.step(), 0);
    menu.disabled();
    app.step_only();
    click(app, menu);
    assert.equal(app._dispatch(), 0);
    menu.disabled(false);
    app.step_only();

    command(app, menu);
    command(app, menu);
    assert.deepEqual(calls, []);
    assert.equal(app._dispatch(), 2);
    assert.equal(calls.length, 2);
    assert.ok(calls[0].frame < calls[1].frame);
    for (const event of calls) {
      assert.equal(event.node, menu);
      assert.equal(event.commandNode, csv);
      assert.deepEqual([event.kind, event.source, event.eventIndex], ['menu-command', 'keyboard', 0]);
      assert.equal(event.legacy.type, 2);
      assert.deepEqual(event.commandHandle, event.legacy.selectedHandle);
      assert.ok(Object.isFrozen(event) && Object.isFrozen(event.commandHandle));
    }
    assert.deepEqual(legacy, []);

    assert.throws(() => native.pollMenuDispatchEvent(app.handle, 1 << 9), /invalid Menu dispatch categories/);
    assert.throws(() => native.pollMenuDispatchEvent(app.handle, menuCategory | 1 << 4), /invalid Menu dispatch categories/);
    command(app, menu);
    assert.equal(app.poll_notification_v1().kind, 'legacy');
    command(app, menu);
    assert.deepEqual(app.poll_menu_command_notification_v1().commandHandle, calls[0].commandHandle);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
  assert.throws(() => { calls[0].commandHandle.slot = 0; }, TypeError);
});

test('DropdownButton primary Click and pointer command stay distinct on the same queue', current, () => {
  const calls = [];
  const pdf = cui.item('pdf', 'PDF');
  const csv = cui.item('csv', 'CSV');
  const dropdown = cui.dropdown_button('export', 'Export PDF').children(pdf, csv)
    .on_click(event => calls.push(event)).on_menu_command(event => calls.push(event));
  const app = new cui.App();
  try {
    app.mount(cui.column().children(dropdown));
    app.step_only();
    clickBounds(app, dropdown.part_bounds('action'));
    clickBounds(app, dropdown.part_bounds('menu'));
    click(app, csv);
    assert.deepEqual(calls, []);
    assert.equal(app._dispatch(), 2);
    const [primary, picked] = calls;
    assert.equal(primary.node, dropdown);
    assert.equal(typeof primary.frame, 'number');
    assert.equal(picked.node, dropdown);
    assert.equal(picked.commandNode, csv);
    assert.deepEqual([picked.kind, picked.source, picked.eventIndex], ['menu-command', 'pointer', 1]);
    assert.ok(BigInt(primary.frame) < picked.frame);
  } finally {
    app.dispose();
  }
});

test('enabling Menu dispatch mid-drain and replacing the handler keep legacy timing', current, () => {
  const states = [];
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('export', 'Export').children(csv)
    .on_change(event => states.push(typeof event.frame));
  const field = cui.input('status', 'Ready');
  const configure = cui.button('Enable callback').on_click(() => {
    menu.on_menu_command(event => {
      assert.equal(event.commandNode, csv);
      states.push(event.kind);
      field.label('CSV');
      menu.on_menu_command(null);
    });
  });
  const app = new cui.App();
  try {
    app.mount(cui.column().gap(8).children(configure, menu, field));
    app.step_only();
    click(app, configure);
    command(app, menu);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(states, ['number']);
    assert.equal(field.current_text(), 'Ready');
    command(app, menu);
    command(app, menu);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(states, ['number', 'menu-command', 'number']);
    assert.equal(field.current_text(), 'CSV');
  } finally {
    app.dispose();
  }
});

test('Menu, Input Submit, ButtonGroup and Dialog callbacks preserve queue order', current, () => {
  const calls = [];
  const capture = event => calls.push(event);
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('export', 'Export').children(csv).on_menu_command(capture);
  const field = cui.input('title', 'Report').on_submit(capture).on_change(capture);
  const choice = cui.button('Grid').on_click(capture);
  const group = cui.button_group('layout').children(choice).selection('single').on_change(capture);
  const confirm = cui.button('Confirm').dialog_action('confirm').on_dialog_action(capture);
  const dialog = cui.dialog('publish', 'Publish?').dialog_options({centered: true})
    .children(cui.dialog_slot('footer', 'footer').children(confirm)).on_close_notification(capture);
  const app = new cui.App();
  try {
    app.mount(cui.column().gap(8).children(menu, field, group, dialog));
    app.step_only();
    command(app, menu);
    click(app, field);
    app.key('down', 'enter').key('up', 'enter').text_input('!').step_only();
    click(app, choice);
    dialog.open();
    app.step_only();
    click(app, confirm);
    assert.equal(app._dispatch(), 7);
    assert.deepEqual(calls.map(event => event.kind),
      ['menu-command', 'input-submit', undefined, undefined, 'button-group-change',
        'dialog-action', 'surface-close']);
    assert.equal(calls[0].commandNode, csv);
    assert.equal(calls[1].text, 'Report');
    assert.equal(calls[2].text, 'Report!');
    assert.equal(calls[3].node, choice);
    assert.deepEqual(calls[4].selectedButtons, [choice]);
    assert.equal(calls[6].result, 1);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
});

test('Item removal preserves the captured handle and owner removal drops queued commands', current, () => {
  const calls = [];
  const csv = cui.item('csv', 'CSV');
  const pdf = cui.item('pdf', 'PDF');
  const menu = cui.menu('export', 'Export').children(csv, pdf)
    .on_menu_command(event => calls.push(event));
  const remove = cui.button('Remove menu').on_click(() => menu.remove());
  const app = new cui.App();
  try {
    app.mount(cui.column().gap(8).children(remove, menu));
    app.step_only();
    click(app, menu);
    click(app, pdf);
    assert.equal(app._dispatch(), 1);
    click(app, menu);
    click(app, pdf);
    pdf.remove();
    assert.equal(app._dispatch(), 1);
    assert.equal(calls[0].commandNode, pdf);
    assert.equal(calls[1].commandNode, undefined);
    assert.deepEqual(calls[1].commandHandle, calls[0].commandHandle);

    click(app, remove);
    command(app, menu);
    assert.equal(app._dispatch(), 1);
    assert.equal(calls.length, 2);
  } finally {
    app.dispose();
  }
});

test('disposal inside a Menu callback stops delivery of later commands', current, () => {
  const calls = [];
  const csv = cui.item('csv', 'CSV');
  const app = new cui.App();
  const menu = cui.menu('export', 'Export').children(csv).on_menu_command(event => {
    calls.push(event);
    app.dispose();
  });
  try {
    app.mount(cui.column().children(menu));
    app.step_only();
    command(app, menu);
    command(app, menu);
    assert.equal(app._dispatch(), 1);
    assert.ok(app.disposed);
    assert.equal(calls[0].commandNode, csv);
    assert.throws(() => menu.on_menu_command(null), /disposed/);
  } finally {
    app.dispose();
  }
});

test('missing capability leaves mount and the legacy queue usable', {skip: capacityFixture}, () => {
  assert.throws(() => cui.button('Save').on_menu_command(null), /requires Menu or DropdownButton/);
  assert.throws(() => cui.menu('empty').on_menu_command(1), /callback or null/);
  const legacy = [];
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('export', 'Export').children(csv).on_change(event => legacy.push(event));
  const handler = () => assert.fail('typed callback should be unavailable');
  const root = cui.column().children(menu.on_menu_command(handler));
  const app = new cui.App();
  const poll = native.pollMenuDispatchEvent;
  try {
    if (!legacyProvider) native.pollMenuDispatchEvent = undefined;
    assert.equal(app.supports_menu_command_notifications(), !legacyProvider);
    assert.throws(() => app.mount(root), /Menu command notifications unavailable/);
    assert.equal(app.root, null);
    assert.equal(app.nodes.size, 0);
    menu.on_menu_command(null);
    app.mount(root);
    app.step_only();
    command(app, menu);
    assert.throws(() => menu.on_menu_command(handler), /Menu command notifications unavailable/);
    assert.equal(app._dispatch(), 1);
    assert.equal(legacy.length, 1);
    assert.equal(legacy[0].node, menu);
    assert.equal(typeof legacy[0].frame, 'number');
  } finally {
    native.pollMenuDispatchEvent = poll;
    app.dispose();
  }
});

test('Menu-only dispatch keeps the ordinary text-buffer limit', {skip: !capacityFixture}, () => {
  const app = new cui.App();
  try {
    app.mount(cui.column().children(cui.menu('export', 'Export').on_menu_command(() => {})));
    assert.throws(() => app._dispatch(), {message: 'capacity'});
  } finally {
    app.dispose();
  }
});
