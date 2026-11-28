'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const c = require('../index.cjs');
const native = require(process.env.CUI_NODE_ADDON);

const legacy = process.env.CUI_TEST_LEGACY_DISCLOSURE === '1';
const current = {skip: legacy};

function queueClick(app, node) {
  const {x, y} = node.bounds();
  app.pointer('down', x + 20, y + 12).pointer('up', x + 20, y + 12);
}

function click(app, node) {
  queueClick(app, node);
  app.step_only();
}

function clickButton(app, node) {
  const {x, y, width, height} = node.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
}

test('Accordion snapshots retain Item order alongside ButtonGroup events', current, () => {
  const calls = [];
  const status = c.input('status', 'Ready');
  const alpha = c.item('alpha', 'Alpha').on_change(() => assert.fail('duplicate Item Change'));
  const beta = c.item('beta', 'Beta').checked(true).disabled(true)
    .on_change(() => assert.fail('duplicate Item Change'));
  const board = c.accordion('workspace').children(alpha, beta)
    .disclosure_configure({single: true, allowCollapse: true})
    .on_disclosure_change(function (event) {
      assert.equal(this, board);
      calls.push(event);
      if (event.expanded) status.label('Opened');
    });
  const grid = c.button('Grid').on_click(event => calls.push(event));
  const layout = c.button_group('layout').selection('single').children(grid)
    .on_change(event => calls.push(event));
  const app = new c.App();
  try {
    assert.equal(app.supports_disclosure_change_notifications(), true);
    assert.ok(app.interaction_notification_categories_v1().includes('disclosure-change'));
    app.mount(c.column().children(board, layout, status)).step_only();
    click(app, alpha);
    clickButton(app, grid);
    assert.deepEqual(calls, []);
    assert.equal(alpha.is_checked(), true);
    assert.equal(beta.is_checked(), false);
    assert.equal(app.step(), 4);
    const [opened, closed, clicked, selected] = calls;
    assert.equal(opened.frame, closed.frame);
    assert.ok(closed.frame < BigInt(clicked.frame));
    assert.equal(clicked.node, grid);
    assert.equal(selected.node, layout);
    for (const [event, node, previous, expanded] of [
      [opened, alpha, false, true], [closed, beta, true, false],
    ]) {
      assert.equal(event.kind, 'disclosure-change');
      assert.equal(event.ownerNode, board);
      assert.equal(event.node, node);
      assert.notDeepEqual(event.ownerHandle, event.handle);
      assert.deepEqual([event.previous, event.expanded], [previous, expanded]);
      assert.deepEqual([event.source, event.eventIndex], ['pointer', 1]);
      assert.equal(event.legacy.checkedRaw, Number(expanded));
      assert.ok(Object.isFrozen(event) && Object.isFrozen(event.ownerHandle));
    }
    assert.deepEqual(opened.ownerHandle, closed.ownerHandle);
    assert.equal(status.current_text(), 'Opened');
    click(app, beta);
    beta.open(true);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
  assert.equal(calls[0].expanded, true);
  assert.throws(() => board.on_disclosure_change(() => {}), /disposed/);
});

test('Collapsible keyboard and repeated toggles use the same manually polled queue', current, () => {
  const card = c.collapsible('card', 'Advanced')
    .on_disclosure_change(() => assert.fail('manual polling dispatched a callback'));
  const app = new c.App();
  try {
    app.mount(c.column().children(card)).step_only();
    app.key('down', 'tab').key('up', 'tab').step_only();
    app.key('down', 'space').step_only();
    assert.equal(app.poll_interaction_notification_v1(), undefined);
    app.key('up', 'space').step_only();
    const opened = app.poll_interaction_notification_v1();
    assert.equal(opened.node, card);
    assert.equal(opened.ownerNode, card);
    assert.deepEqual(opened.handle, opened.ownerHandle);
    assert.deepEqual([opened.previous, opened.expanded], [false, true]);
    assert.deepEqual([opened.source, opened.eventIndex], ['keyboard', 0]);
    click(app, card);
    const legacyRecord = app.poll_value_notification_v1();
    assert.equal(legacyRecord.kind, 'legacy');
    assert.equal(legacyRecord.legacy.checkedRaw, 0);
    queueClick(app, card);
    queueClick(app, card);
    app.step_only();
    const pulse = app.poll_interaction_notification_v1();
    assert.deepEqual([pulse.previous, pulse.expanded], [false, false]);
    assert.deepEqual([pulse.source, pulse.eventIndex], ['pointer', 3]);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('handler mutations take effect at the existing dispatch boundaries', current, () => {
  const calls = [];
  const editor = c.item('editor', 'Editor').on_change(event => calls.push(event));
  const owner = c.accordion('settings').children(editor).disclosure_configure({allowCollapse: true});
  const enable = c.button('Enable').on_click(() => owner.on_disclosure_change(event => {
    calls.push(event);
    owner.on_disclosure_change(null);
  }));
  const app = new c.App();
  try {
    assert.throws(() => editor.on_disclosure_change(() => {}), /requires Accordion or Collapsible/);
    assert.throws(() => owner.on_disclosure_change(true), /requires a callback or null/);
    app.mount(c.column().children(enable, owner)).step_only();
    clickButton(app, enable);
    click(app, editor);
    assert.equal(app.step(), 2);
    assert.equal(calls[0].checked, true);
    click(app, editor);
    click(app, editor);
    assert.equal(app.step(), 2);
    assert.equal(calls[1].kind, 'disclosure-change');
    assert.equal(calls[1].expanded, false);
    assert.equal(calls[2].checked, true);
    assert.equal(calls[2].node, editor);

    owner.on_disclosure_change(() => assert.fail('removed owner notified'));
    click(app, editor);
    owner.remove();
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('a post-step handler can dispose the app with disclosure records still pending', current, () => {
  const calls = [];
  const app = new c.App();
  const card = c.collapsible('card', 'Advanced').on_disclosure_change(event => {
    calls.push(event);
    app.dispose();
  });
  try {
    app.mount(c.column().children(card)).step_only();
    click(app, card);
    click(app, card);
    assert.equal(app.step(), 1);
    assert.equal(calls.length, 1);
    assert.equal(calls[0].expanded, true);
  } finally {
    app.dispose();
  }
});

test('capability checks preserve ordinary Change on older loaders', () => {
  const original = native.pollTypedDispatchEvent;
  const calls = [];
  const card = c.collapsible('card', 'Advanced').on_change(event => calls.push(event))
    .on_disclosure_change(() => assert.fail('unsupported callback dispatched'));
  const root = c.column().children(card);
  const app = new c.App();
  try {
    if (!legacy) native.pollTypedDispatchEvent = undefined;
    assert.equal(app.supports_disclosure_change_notifications(), false);
    assert.equal(app.interaction_notification_categories_v1()?.includes('disclosure-change') ?? false, !legacy);
    assert.throws(() => app.mount(root), /unavailable for callbacks/);
    assert.equal(app.root, null);
    card.on_disclosure_change(null);
    app.mount(root).step_only();
    click(app, card);
    assert.throws(() => card.on_disclosure_change(() => {}), /unavailable for callbacks/);
    assert.equal(app.step(), 1);
    assert.equal(calls[0].checked, true);
  } finally {
    native.pollTypedDispatchEvent = original;
    app.dispose();
  }
});
