'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const legacyAction = process.env.CUI_EXPECT_LEGACY_DIALOG_ACTIONS === '1';
const legacyClose = process.env.CUI_EXPECT_LEGACY_DIALOG_CLOSE === '1';
const current = {skip: legacyAction || legacyClose};

function reports() {
  const legacy = [];
  const action = cui.button('Confirm').dialog_action('confirm').on_click(event => legacy.push(event));
  const footer = cui.dialog_slot('actions', 'footer').children(action);
  const owner = cui.dialog('publish', 'Publish this report?').dialog_options({centered: true})
    .children(footer).on_close(event => legacy.push(event));
  return {owner, action, footer, legacy};
}

function click(app, target) {
  const {x, y, width, height} = target.bounds();
  assert.ok(width > 0 && height > 0);
  app.pointer('down', x + width / 2, y + height / 2).pointer('up', x + width / 2, y + height / 2);
}

function key(app, name) {
  app.key('down', name).key('up', name);
}

test('named Footer callback preserves multiplicity, copied evidence and legacy fallback', current, () => {
  const app = new cui.App();
  const {owner, action, footer, legacy} = reports();
  const calls = [];
  action.on_dialog_action(event => calls.push(event));
  owner.on_close_notification(event => calls.push(event));
  let first, second, closed;
  try {
    app.mount(cui.column().children(owner));
    footer.disabled();
    owner.open();
    app.step_only();
    click(app, action);
    assert.equal(app.step(), 0);
    assert.equal(owner.is_open(), true);
    footer.disabled(false);
    app.step_only();

    click(app, action);
    click(app, action);
    app.step_only();
    action.dialog_action('none');
    assert.equal(owner.is_open(), false);
    assert.deepEqual(calls, []);
    assert.equal(app._dispatch(), 3);
    [first, second, closed] = calls;
    for (const event of [first, second]) {
      assert.deepEqual([event.kind, event.role, event.source], ['dialog-action', 'confirm', 'pointer']);
      assert.equal(event.node, action);
      assert.equal(event.dialog, owner);
      assert.deepEqual(event.dialogHandle, closed.handle);
      assert.equal(typeof event.frame, 'bigint');
      assert.equal(event.frame, closed.frame);
      assert.ok(Object.isFrozen(event));
      assert.ok(Object.isFrozen(event.dialogHandle));
    }
    assert.ok(first.eventIndex < second.eventIndex);
    assert.equal(closed.node, owner);
    assert.deepEqual([closed.kind, closed.result], ['surface-close', 1]);
    assert.deepEqual(legacy, []);

    owner.open();
    app.step_only();
    click(app, action);
    assert.equal(app.step(), 1);
    assert.equal(owner.is_open(), true);
    assert.equal(legacy[0].node, action);
    assert.equal(typeof legacy[0].frame, 'number');
    assert.equal(calls.length, 3);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
  assert.equal(first.role, 'confirm');
  assert.throws(() => { first.role = 'cancel'; }, TypeError);
  assert.equal(closed.result, 1);
});

test('handler replacement affects later records and manual polling does not replay', current, () => {
  const app = new cui.App();
  const {owner, action, legacy} = reports();
  const calls = [];
  try {
    app.mount(cui.column().children(owner));
    action.on_dialog_action(event => {
      calls.push(event.role);
      action.on_dialog_action(null);
    });
    owner.open();
    app.step_only();
    click(app, action);
    click(app, action);
    assert.equal(app.step(), 3);
    assert.deepEqual(calls, ['confirm']);
    assert.deepEqual(legacy.map(event => event.node), [action, owner]);
    assert.deepEqual(legacy.map(event => typeof event.frame), ['number', 'number']);

    action.on_dialog_action(event => calls.push(event.role));
    owner.on_close_notification(event => calls.push(event.kind));
    owner.open();
    app.step_only();
    click(app, action);
    app.step_only();
    const native = require(process.env.CUI_NODE_ADDON);
    assert.throws(() => native.pollDialogDispatchEvent(app.handle, 1 << 4), /invalid Dialog dispatch categories/);
    assert.equal(app.poll_notification_v1().kind, 'activation');
    assert.equal(app.poll_dialog_notification_v1().kind, 'surface-close');
    assert.equal(app._dispatch(), 0);

    owner.open();
    app.step_only();
    click(app, action);
    app.step_only();
    assert.equal(app.poll_dialog_notification_v1().role, 'confirm');
    assert.equal(app.poll_interaction_notification_v1().result, 1);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(calls, ['confirm']);
  } finally {
    app.dispose();
  }
});

test('known keyboard and programmatic close causes retain distinct evidence', current, () => {
  const app = new cui.App();
  const calls = [];
  const owner = cui.alert_dialog('publish', 'Publish?').dialog_options({centered: true})
    .on_close_notification(event => {
      calls.push(event);
      assert.equal(owner.is_open(), false);
      if (event.cause === 'escape') owner.open();
    });
  try {
    app.mount(cui.column().children(owner));
    owner.open();
    app.step_only();
    key(app, 'escape');
    assert.equal(app.step(), 1);
    assert.equal(owner.is_open(), true);
    app.step_only();
    owner.open(false);
    assert.equal(app.step(), 1);
    assert.deepEqual(calls.map(event => [event.kind, event.cause, event.result, event.source, event.eventIndex]), [
      ['dialog-close', 'escape', 2, 'keyboard', 0],
      ['dialog-close', 'request', 3, undefined, undefined],
    ]);
    assert.ok(calls[0].frame < calls[1].frame);
  } finally {
    app.dispose();
  }
});

test('removal drops pending action and callback disposal stops the drain', current, () => {
  const app = new cui.App();
  const {owner, action, legacy} = reports();
  const calls = [];
  try {
    action.on_dialog_action(event => calls.push(event));
    owner.on_close_notification(event => {
      calls.push(event);
      app.dispose();
    });
    app.mount(cui.column().children(owner));
    owner.open();
    app.step_only();
    click(app, action);
    click(app, action);
    app.step_only();
    action.remove();
    assert.equal(app._dispatch(), 1);
    assert.equal(app.disposed, true);
    assert.deepEqual(calls.map(event => event.kind), ['surface-close']);
    assert.deepEqual(legacy, []);
    assert.throws(() => owner.on_close_notification(null), /disposed/);
  } finally {
    app.dispose();
  }
});

test('Dialog shutdown drops later records already queued in the same frame', current, () => {
  const app = new cui.App();
  const {owner, action, legacy} = reports();
  const calls = [];
  try {
    action.on_dialog_action(event => {
      calls.push(event);
      app.close();
    });
    owner.on_close_notification(event => calls.push(event));
    app.mount(cui.column().children(owner));
    owner.open();
    app.step_only();
    click(app, action);
    click(app, action);
    assert.equal(app.step(), 1);
    assert.equal(app.closed, true);
    assert.deepEqual(calls.map(event => event.role), ['confirm']);
    assert.deepEqual(legacy, []);
  } finally {
    app.dispose();
  }
});

test('Dialog dispatch shares the Input Submit and ButtonGroup queue', current, () => {
  const app = new cui.App();
  const {owner, action} = reports();
  const calls = [];
  const field = cui.input('query', 'Report').on_submit(event => calls.push(event))
    .on_change(event => calls.push(event));
  const toggle = cui.button('List').on_click(event => calls.push(event));
  const group = cui.button_group('view').children(toggle).selection('single')
    .on_change(event => calls.push(event));
  owner.on_close_notification(event => calls.push(event));
  action.on_dialog_action(event => calls.push(event));
  try {
    app.mount(cui.column().gap(8).children(field, group, owner));
    app.step_only();
    click(app, field);
    app.step_only();
    key(app, 'enter');
    app.text_input('!').step_only();
    click(app, toggle);
    app.step_only();
    owner.open();
    app.step_only();
    click(app, action);
    assert.equal(app.step(), 6);
    assert.deepEqual(calls.map(event => event.kind),
      ['input-submit', undefined, undefined, 'button-group-change', 'dialog-action', 'surface-close']);
    assert.equal(calls[0].text, 'Report');
    assert.equal(calls[1].node, field);
    assert.equal(calls[2].node, toggle);
    assert.deepEqual(calls[3].selectedButtons, [toggle]);
    assert.equal(calls[5].result, 1);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('capability and topology failures leave the tree and ordinary queue available', () => {
  const app = new cui.App();
  const native = require(process.env.CUI_NODE_ADDON);
  const addonPoll = native.pollDialogDispatchEvent;
  const {owner, action, legacy} = reports();
  const calls = [];
  try {
    assert.throws(() => cui.button('Open').on_dialog_action(() => {}), /Configure the Button/);
    assert.throws(() => cui.sheet('publish').on_close_notification(null), /Dialog or AlertDialog/);
    assert.throws(() => owner.on_close_notification(1), /callback or null/);
    const misplaced = cui.button('Misplaced').dialog_action('close').on_dialog_action(() => {});
    assert.throws(() => app.mount(cui.column().children(misplaced)), /direct Footer Button/);

    const capability = legacyAction || !legacyClose ? 'action' : 'close';
    const target = capability === 'action' ? action : owner;
    const method = capability === 'action' ? 'on_dialog_action' : 'on_close_notification';
    const unavailable = new RegExp(`Dialog ${capability} notifications unavailable`);
    if (!legacyAction && !legacyClose) native.pollDialogDispatchEvent = undefined;
    target[method](event => calls.push(event));
    const root = cui.column().children(owner);
    assert.throws(() => app.mount(root), unavailable);
    assert.equal(app.root, null);
    assert.equal(app.nodes.size, 0);
    target[method](null);
    if (legacyClose) action.on_dialog_action(event => calls.push(event));
    app.mount(root);
    owner.open();
    app.step_only();
    click(app, action);
    app.step_only();
    assert.throws(() => target[method](event => calls.push(event)), unavailable);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(legacy.map(event => event.node), legacyClose ? [owner] : [action, owner]);
    assert.deepEqual(calls.map(event => event.role), legacyClose ? ['confirm'] : []);
  } finally {
    native.pollDialogDispatchEvent = addonPoll;
    app.dispose();
  }
});
