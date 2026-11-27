'use strict';
const assert = require('node:assert/strict');
const c = require('..');

function queueClick(app, node) {
  const {x, y, width, height} = node.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2);
}

function click(app, node) {
  queueClick(app, node);
  app.step_only();
}

const app = new c.App();
const calls = [];
const partial = Boolean(process.env.CUI_EXPECT_PARTIAL_INTERACTIONS);
const next = () => app.poll_interaction_notification_v1();
let selection, expansion, typeahead;
try {
  const alpha = c.item('alpha', 'Alpha').checked(true).on_change(event => calls.push(event));
  const child = c.item('child', 'Child').step_status(1);
  const beta = c.item('beta', 'Beta');
  const tree = c.tree('files').children(alpha, child, beta).select(alpha)
    .on_change(event => calls.push(event));
  app.mount(c.column().children(tree)).step_only();
  assert.equal(app.interaction_notification_categories_v1().includes('tree-change'), !partial);
  assert.equal(next(), undefined);

  const {x, y, height} = alpha.bounds();
  app.pointer('down', x + 12, y + height / 2).pointer('up', x + 12, y + height / 2);
  click(app, beta);
  selection = next();
  expansion = next();
  assert.equal(next(), undefined);
  assert.equal(selection.node, tree);
  assert.equal(selection.selectedNode, beta);
  assert.equal(expansion.node, alpha);
  assert.equal(expansion.frame, selection.frame);
  assert.equal(app._dispatch(), 0);
  assert.deepEqual(calls, []);

  if (partial) {
    assert.deepEqual([selection.kind, expansion.kind, expansion.legacy.checkedRaw],
      ['legacy', 'legacy', 0]);
  } else {
    assert.deepEqual([selection.kind, selection.reason, selection.source, selection.eventIndex],
      ['tree-change', 'selection', 'pointer', 3]);
    assert.deepEqual([expansion.kind, expansion.reason, expansion.source, expansion.eventIndex],
      ['tree-change', 'expansion', 'pointer', 1]);
    assert.equal(selection.previousNode, alpha);
    assert.equal(expansion.treeNode, tree);
    assert.deepEqual(expansion.treeHandle, selection.handle);
    assert.equal(expansion.expanded, false);

    app.text_input('a').step_only();
    beta.remove();
    typeahead = next();
    assert.deepEqual(typeahead.previousHandle, selection.selectedHandle);
    assert.equal(typeahead.previousNode, undefined);
    assert.equal(typeahead.selectedNode, alpha);
    assert.equal(typeahead.source, undefined);
    assert.equal(typeahead.eventIndex, 0);
    assert.equal(next(), undefined);
  }
  app.pointer('down', x + 12, y + height / 2).pointer('up', x + 12, y + height / 2).step_only();
  assert.equal(app._dispatch(), 1);
  assert.equal(calls[0].node, alpha);
  assert.equal(calls[0].checked, true);
} finally {
  app.dispose();
}
if (!partial) {
  assert.deepEqual(typeahead.previousHandle, selection.selectedHandle);
  assert(Object.isFrozen(selection.previousHandle) && Object.isFrozen(expansion));
}

const activationApp = new c.App();
const activationCalls = [];
const pollActivation = () => activationApp.poll_interaction_notification_v1();
try {
  const first = c.item('first', 'First');
  const second = c.item('second', 'Second').on_click(event => activationCalls.push(event));
  const tree = c.tree('files').children(first, second).select(first).row_activation();
  const root = c.column().children(tree);
  assert.equal(activationApp.supports_tree_row_activation(), !partial);
  assert.equal(activationApp.interaction_notification_categories_v1().includes('tree-activation'),
    !partial);
  assert.throws(() => first.row_activation(), TypeError);
  assert.throws(() => tree.row_activation(1), TypeError);
  if (partial) {
    assert.throws(() => activationApp.mount(root), /Tree row activation unavailable/);
    tree.row_activation(false);
  }
  activationApp.mount(root).step_only();
  if (partial) {
    assert.throws(() => tree.row_activation(), /Tree row activation unavailable/);
    click(activationApp, second);
    assert.equal(pollActivation().kind, 'legacy');
    click(activationApp, second);
    assert.equal(pollActivation(), undefined);
  } else {
    queueClick(activationApp, second);
    click(activationApp, second);
    const selection = pollActivation();
    assert.equal(selection.kind, 'tree-change');
    for (const index of [1, 3]) {
      const event = pollActivation();
      assert.deepEqual([event.kind, event.source, event.eventIndex],
        ['tree-activation', 'pointer', index]);
      assert.equal(event.node, second);
      assert.equal(event.treeNode, tree);
      assert.deepEqual(event.treeHandle, selection.handle);
      assert.deepEqual(event.handle, selection.selectedHandle);
      assert.equal(event.frame, selection.frame);
      assert(Object.isFrozen(event) && Object.isFrozen(event.treeHandle));
    }
    assert.equal(activationApp._dispatch(), 0);
    assert.deepEqual(activationCalls, []);
    activationApp.key('down', 'enter').step_only();
    const keyboard = pollActivation();
    assert.deepEqual([keyboard.node, keyboard.source, keyboard.eventIndex],
      [second, 'keyboard', 0]);
    click(activationApp, second);
    tree.row_activation(false);
    assert.equal(activationApp._dispatch(), 1);
    assert.equal(activationCalls[0].node, second);
    click(activationApp, second);
    assert.equal(pollActivation(), undefined);
    tree.row_activation();
    click(activationApp, second);
    const projected = activationApp.poll_notification_v1();
    assert.deepEqual([projected.kind, projected.node], ['activation', second]);
    click(activationApp, second);
    second.remove();
    assert.equal(pollActivation(), undefined);
  }
  assert.equal(activationCalls.length, partial ? 0 : 1);
} finally {
  activationApp.dispose();
}
