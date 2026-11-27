'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const legacyProvider = process.env.CUI_EXPECT_LEGACY_DIALOG_CLOSE === '1';

function reports(app, footer = false) {
  const callbacks = [];
  const owner = cui.alert_dialog('report', 'Publish the report?')
    .dialog_options({centered: true, outside_dismiss: true})
    .on_close(event => callbacks.push(event.result));
  const button = cui.button('Publish').dialog_action('confirm');
  if (footer) owner.children(cui.dialog_slot('actions', 'footer').children(button));
  app.mount(cui.column().children(owner));
  return {owner, button, callbacks};
}

function open(app, owner) {
  owner.open();
  app.step_only();
  assert.equal(owner.is_open(), true);
}

function click(app, x, y) {
  app.pointer('down', x, y).pointer('up', x, y).step_only();
}

test('built-in dismissal snapshots preserve source, index and existing delivery',
    {skip: legacyProvider}, () => {
  const app = new cui.App({width: 640, height: 480});
  let escaped;
  try {
    assert.equal(app.supports_dialog_close_notifications(), true);
    const {owner, callbacks} = reports(app);
    open(app, owner);
    app.key('down', 'escape').key('up', 'escape').step_only();
    escaped = app.poll_dialog_notification_v1();
    assert.equal(escaped.kind, 'dialog-close');
    assert.equal(escaped.node, owner);
    assert.equal(escaped.legacy.value, 2);
    assert.equal(typeof escaped.frame, 'bigint');
    assert.deepEqual([escaped.result, escaped.cause, escaped.source, escaped.eventIndex],
      [2, 'escape', 'keyboard', 0]);
    assert.equal(owner.is_open(), false);
    assert.throws(() => { escaped.cause = 'request'; }, TypeError);
    assert.ok(Object.isFrozen(escaped.handle));
    assert.equal(app._dispatch(), 0);

    open(app, owner);
    click(app, 2, 2);
    const outside = app.poll_dialog_notification_v1();
    assert.deepEqual([outside.result, outside.cause, outside.source, outside.eventIndex],
      [2, 'outside-press', 'pointer', 0]);
    assert.ok(outside.frame > escaped.frame);

    open(app, owner);
    owner.open(false);
    app.key('down', 'escape').key('up', 'escape').step_only();
    const requested = app.poll_dialog_notification_v1();
    assert.deepEqual([requested.result, requested.cause, requested.source, requested.eventIndex],
      [3, 'request', undefined, undefined]);
    assert.equal(app.poll_dialog_notification_v1(), undefined);

    open(app, owner);
    owner.open(false);
    app.step_only();
    const ordinary = app.poll_dialog_action_notification_v1();
    assert.equal(ordinary.kind, 'surface-close');
    assert.equal(ordinary.result, 3);
    assert.deepEqual(callbacks, []);

    open(app, owner);
    owner.open(false);
    app.step();
    assert.deepEqual(callbacks, [3]);
    assert.equal(app.poll_dialog_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
  assert.equal(escaped.cause, 'escape');
  assert.ok(escaped.handle.generation > 0);
});

test('the combined poll keeps named Footer activation before the ordinary owner close',
    {skip: legacyProvider}, () => {
  const app = new cui.App();
  try {
    const {owner, button, callbacks} = reports(app, true);
    open(app, owner);
    const {x, y, width, height} = button.bounds();
    assert.ok(width > 0 && height > 0);
    click(app, x + width / 2, y + height / 2);
    const action = app.poll_dialog_notification_v1();
    const close = app.poll_dialog_notification_v1();
    assert.equal(action.kind, 'dialog-action');
    assert.equal(action.node, button);
    assert.equal(action.dialog, owner);
    assert.equal(action.role, 'confirm');
    assert.equal(close.kind, 'surface-close');
    assert.equal(close.node, owner);
    assert.equal(close.result, 1);
    assert.equal(action.frame, close.frame);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(callbacks, []);
  } finally {
    app.dispose();
  }
});

test('unavailable close polling leaves named actions and existing callbacks queued', () => {
  const native = require(process.env.CUI_NODE_ADDON);
  const poll = native.pollDialogNotificationV1;
  const app = new cui.App();
  try {
    assert.equal(app.supports_dialog_action_notifications(), true);
    assert.equal(app.supports_dialog_close_notifications(), !legacyProvider);
    const {owner, button, callbacks} = reports(app, true);
    open(app, owner);
    const {x, y, width, height} = button.bounds();
    click(app, x + width / 2, y + height / 2);

    if (!legacyProvider) native.pollDialogNotificationV1 = undefined;
    assert.equal(app.supports_dialog_close_notifications(), false);
    assert.throws(() => app.poll_dialog_notification_v1(), /Dialog close notifications unavailable/);
    assert.equal(app.poll_dialog_action_notification_v1().node, button);
    assert.equal(app._dispatch(), 1);
    assert.deepEqual(callbacks, [1]);
  } finally {
    native.pollDialogNotificationV1 = poll;
    app.dispose();
  }
});
