'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');
const native = require(process.env.CUI_NODE_ADDON || '../../../build-node/cui.node');

const legacyProvider = Boolean(process.env.CUI_EXPECT_LEGACY_TREE_CALLBACKS);
const capacityFixture = process.env.CUI_VALUE_FIXTURE === 'tree-capacity';
const current = {skip: legacyProvider || capacityFixture};

function queueClick(app, node, offset) {
  const {x, y, width, height} = node.bounds();
  return app.pointer('down', x + (offset ?? width / 2), y + height / 2)
    .pointer('up', x + (offset ?? width / 2), y + height / 2);
}

function click(app, node, offset) {
  queueClick(app, node, offset).step_only();
}

test('Tree routes net changes and repeated invocations in shared FIFO order', current, () => {
  const notices = [], ordinary = [];
  const legacy = event => ordinary.push(event);
  const folder = cui.item('documents', 'Documents').checked(true).on_change(legacy);
  const notes = cui.item('notes', 'Release notes').step_status(1);
  const overview = cui.item('overview', 'Overview').on_click(legacy);
  const listing = cui.tree('files').children(folder, notes, overview).select(folder).on_change(legacy);
  function record(event) {
    assert.equal(this, listing);
    notices.push(event);
  }
  listing.on_tree_change(record).on_tree_activate(record);
  const app = new cui.App();
  try {
    assert(app.supports_tree_change_notifications() && app.supports_tree_row_activation());
    app.mount(cui.column().children(listing)).step_only();
    queueClick(app, folder, 12);
    queueClick(app, overview);
    app.key('down', 'enter').key('up', 'enter').step_only();
    assert.deepEqual(notices, []);
    assert.equal(app._dispatch(), 4);
    const [selection, expansion, pointer, keyboard] = notices;
    assert.deepEqual([selection.reason, selection.node, selection.previousNode, selection.selectedNode],
      ['selection', listing, folder, overview]);
    assert.deepEqual([expansion.reason, expansion.node, expansion.treeNode, expansion.expanded],
      ['expansion', folder, listing, false]);
    assert.deepEqual([selection, expansion, pointer, keyboard].map(event => [event.source, event.eventIndex]),
      [['pointer', 3], ['pointer', 1], ['pointer', 3], ['keyboard', 4]]);
    for (const event of [pointer, keyboard]) {
      assert.deepEqual([event.kind, event.node, event.treeNode, event.frame],
        ['tree-activation', overview, listing, selection.frame]);
      assert.deepEqual(event.treeHandle, selection.handle);
      assert(Object.isFrozen(event) && Object.isFrozen(event.treeHandle));
    }
    assert.deepEqual(ordinary, []);
    queueClick(app, folder);
    click(app, overview);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(notices.slice(4).map(event => [event.kind, event.node]),
      [['tree-activation', folder], ['tree-activation', overview]]);
    app.text_input('d').step_only();
    assert.equal(app._dispatch(), 1);
    assert.deepEqual([notices[6].selectedNode, notices[6].source, notices[6].eventIndex],
      [folder, undefined, 0]);
  } finally {
    app.dispose();
  }
  assert.equal(notices[3].treeNode, listing);
});

test('Tree capture, clearing, legacy and manual drains retain their separate effects', current, () => {
  const typed = [], legacy = [];
  const first = cui.item('first', 'First').on_click(event => legacy.push(event));
  const second = cui.item('second', 'Second').on_click(event => legacy.push(event));
  const blocked = cui.item('blocked', 'Blocked').disabled();
  const status = cui.input('status', 'Ready');
  const listing = cui.tree('files').children(first, second, blocked).select(first)
    .on_change(event => legacy.push(event));
  const app = new cui.App();
  try {
    app.mount(cui.column().children(listing, status)).step_only();
    click(app, first);
    assert.equal(app._dispatch(), 0);
    listing.on_tree_activate(function (event) {
      typed.push(event);
      status.label('Opened');
      this.on_tree_activate(null);
    });
    queueClick(app, second);
    click(app, second);
    listing.row_activation(false);
    assert.equal(app._dispatch(), 3);
    assert.deepEqual(typed.map(event => event.node), [second]);
    assert.deepEqual(legacy.map(event => event.node), [listing, second]);
    assert.equal(status.current_text(), 'Opened');
    click(app, second);
    assert.equal(app._dispatch(), 0);

    listing.on_tree_activate(event => typed.push(event)).on_tree_change(event => typed.push(event));
    click(app, first);
    assert.deepEqual([app.poll_notification_v1().kind, app.poll_notification_v1().kind],
      ['legacy', 'activation']);
    click(app, second);
    assert.deepEqual([app.poll_interaction_notification_v1().kind, app.poll_interaction_notification_v1().kind],
      ['tree-change', 'tree-activation']);
    click(app, blocked);
    assert.equal(app._dispatch(), 0);
    assert.equal(typed.length, 1);

    listing.on_tree_change(null).on_tree_activate(null);
    click(app, first);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(legacy.slice(2).map(event => event.node), [listing, first]);
  } finally {
    app.dispose();
  }
});

test('First Tree opt-in takes effect on the next drain and shares the mixed FIFO', current, () => {
  const calls = [];
  const record = event => calls.push(event);
  const folder = cui.item('documents', 'Documents').checked(true).on_change(record);
  const notes = cui.item('notes', 'Release notes').step_status(1);
  const listing = cui.tree('files').children(folder, notes).select(folder);
  const enable = cui.button('Enable Tree callbacks').on_click(() => listing.on_tree_change(record));
  const csv = cui.item('csv', 'CSV');
  const menu = cui.menu('formats', 'Formats').children(csv).on_menu_command(record);
  const field = cui.input('title', 'Report').on_submit(record);
  const grid = cui.button('Grid').on_click(record);
  const group = cui.button_group('layout').children(grid).selection('single').on_change(record);
  const app = new cui.App();
  try {
    app.mount(cui.column().gap(8).children(enable, listing, menu, group, field)).step_only();
    click(app, enable);
    click(app, folder, 12);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(calls.map(event => [event.kind, event.node]), [[undefined, folder]]);
    calls.length = 0;
    click(app, menu);
    click(app, csv);
    click(app, grid);
    click(app, folder, 12);
    click(app, field);
    app.key('down', 'enter').key('up', 'enter').step_only();
    assert.equal(app._dispatch(), 5);
    assert.deepEqual(calls.map(event => event.kind),
      ['menu-command', undefined, 'button-group-change', 'tree-change', 'input-submit']);
    assert.equal(calls[0].commandNode, csv);
    assert.deepEqual(calls[2].selectedButtons, [grid]);
    assert.deepEqual([calls[3].node, calls[3].treeNode, calls[3].expanded], [folder, listing, true]);
    assert.equal(calls[4].text, 'Report');
  } finally {
    app.dispose();
  }
});

test('Removed rows are skipped and disposal ends Tree delivery', current, () => {
  const calls = [];
  const notes = cui.item('notes', 'Release notes');
  const listing = cui.tree('files').children(notes).select(notes)
    .on_tree_activate(event => calls.push(event));
  const remove = cui.button('Remove').on_click(() => listing.remove());
  const app = new cui.App();
  try {
    app.mount(cui.column().children(remove, listing)).step_only();
    click(app, notes);
    assert.equal(app._dispatch(), 1);
    click(app, remove);
    click(app, notes);
    assert.equal(app._dispatch(), 1);
    assert.equal(calls.length, 1);
  } finally {
    app.dispose();
  }

  const closing = new cui.App();
  const row = cui.item('row', 'Row');
  const tree = cui.tree('closing').children(row).select(row).on_tree_activate(event => {
    calls.push(event);
    closing.dispose();
  });
  try {
    closing.mount(cui.column().children(tree)).step_only();
    queueClick(closing, row);
    click(closing, row);
    assert.equal(closing._dispatch(), 1);
    assert.equal(calls.length, 2);
    assert.equal(calls[1].node, row);
    assert.throws(() => tree.on_tree_activate(null), /disposed/);
  } finally {
    closing.dispose();
  }
});

test('Older or incomplete providers reject opt-in before attachment or handler changes',
  {skip: capacityFixture}, () => {
    assert.throws(() => cui.item('row').on_tree_activate(null), /require Tree/);
    assert.throws(() => cui.tree('files').on_tree_change(1), /callback or null/);
    const calls = [];
    const capture = event => calls.push(event);
    const reject = () => assert.fail('unsupported handler ran');
    const first = cui.item('first', 'First');
    const second = cui.item('second', 'Second').on_click(capture);
    const listing = cui.tree('files').children(first, second).select(first)
      .on_change(capture).on_tree_change(reject);
    const root = cui.column().children(listing);
    const app = new cui.App();
    const poll = native.pollTypedDispatchEvent;
    const setCapture = native.setTreeRowActivation;
    try {
      if (!legacyProvider) native.pollTypedDispatchEvent = undefined;
      assert.equal(app.supports_tree_change_notifications(), !legacyProvider);
      assert.equal(app.supports_tree_row_activation(), !legacyProvider);
      assert.throws(() => app.mount(root), /Tree change notifications unavailable/);
      assert.equal(app.nodes.size, 0);
      listing.on_tree_change(null).on_tree_activate(reject).row_activation(false);
      assert.throws(() => app.mount(root), /Tree row activation unavailable/);
      assert.equal(app.nodes.size, 0);
      listing.on_tree_activate(null);
      app.mount(root).step_only();
      assert.throws(() => listing.on_tree_activate(reject), /Tree row activation unavailable/);
      click(app, second);
      assert.equal(app._dispatch(), 1);
      assert.deepEqual(calls.map(event => [event.kind, event.node]), [[undefined, listing]]);
      if (!legacyProvider) {
        native.pollTypedDispatchEvent = poll;
        listing.on_tree_activate(capture).row_activation(false);
        native.setTreeRowActivation = () => { throw new Error('capture setter failed'); };
        assert.throws(() => listing.on_tree_activate(reject), /capture setter failed/);
        click(app, second);
        assert.equal(app._dispatch(), 0);
        native.setTreeRowActivation = setCapture;
        listing.row_activation();
        click(app, second);
        assert.equal(app._dispatch(), 1);
        assert.deepEqual([calls[1].kind, calls[1].node], ['tree-activation', second]);
      }
    } finally {
      native.pollTypedDispatchEvent = poll;
      native.setTreeRowActivation = setCapture;
      app.dispose();
    }
  });

test('Tree dispatch negotiates the exact mask with the ordinary text bound', {skip: !capacityFixture}, () => {
  const app = new cui.App();
  const noop = () => {};
  try {
    const menu = cui.menu('formats', 'Formats').on_menu_command(noop);
    const command = cui.command('actions').on_command_change(noop);
    const listing = cui.tree('files').on_tree_change(noop).on_tree_activate(noop);
    app.mount(cui.column().children(menu, command, listing));
    assert.throws(() => native.pollTypedDispatchEvent(app.handle, 0), /invalid typed dispatch categories/);
    assert.throws(() => native.pollTypedDispatchEvent(app.handle, (1 << 17) | (1 << 14)),
      /invalid typed dispatch categories/);
    assert.throws(() => app._dispatch(), {message: 'capacity'});
  } finally {
    app.dispose();
  }
});
