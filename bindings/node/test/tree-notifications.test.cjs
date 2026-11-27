'use strict';
const assert = require('node:assert/strict');
const c = require('..');

function click(app, node) {
  const {x, y, width, height} = node.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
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
