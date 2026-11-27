'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const legacyProvider = process.env.CUI_EXPECT_LEGACY_DIALOG_ACTIONS === '1';

function reportDialog(app, factory = cui.dialog, role = 'confirm') {
  const callbacks = [];
  const action = cui.button('Continue').dialog_action(role).on_click(() => callbacks.push('click'));
  const footer = cui.dialog_slot('actions', 'footer').children(action);
  const dialog = factory('report', 'Publish the report?').dialog_options({centered: true})
    .children(footer).on_close(event => callbacks.push(event.result));
  app.mount(cui.column().children(dialog));
  dialog.open();
  app.step_only();
  return {dialog, footer, action, callbacks};
}

function click(app, control) {
  const {x, y, width, height} = control.bounds();
  assert.ok(width > 0 && height > 0);
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2);
}

test('repeated named Footer actions retain the original role and one later close',
    {skip: legacyProvider}, () => {
  const app = new cui.App({width: 640, height: 480});
  let saved;
  try {
    assert.equal(app.supports_dialog_action_notifications(), true);
    const {dialog, action, callbacks} = reportDialog(app);
    click(app, action);
    click(app, action);
    app.step_only();
    assert.equal(dialog.is_open(), false);
    action.dialog_action('close');

    const first = app.poll_dialog_action_notification_v1();
    const second = app.poll_dialog_action_notification_v1();
    for (const event of [first, second]) {
      assert.equal(event.kind, 'dialog-action');
      assert.equal(event.node, action);
      assert.equal(event.dialog, dialog);
      assert.equal(event.role, 'confirm');
      assert.equal(event.source, 'pointer');
      assert.equal(event.legacy.type, 1);
      assert.equal(event.legacy.value, 0);
      assert.ok(Object.isFrozen(event));
      assert.ok(Object.isFrozen(event.dialogHandle));
    }
    assert.notDeepEqual(first.handle, first.dialogHandle);
    assert.equal(first.frame, second.frame);
    assert.ok(first.eventIndex < second.eventIndex);
    assert.deepEqual(callbacks, []);
    assert.equal(app._dispatch(), 1);
    assert.deepEqual(callbacks, [1]);
    assert.equal(app.poll_dialog_action_notification_v1(), undefined);
    saved = first;
  } finally {
    app.dispose();
  }
  assert.equal(saved.role, 'confirm');
  assert.ok(saved.dialogHandle.generation > 0);
});

test('AlertDialog gates disabled Footer input and preserves old poll projections',
    {skip: legacyProvider}, () => {
  const app = new cui.App();
  try {
    const {dialog, footer, action, callbacks} = reportDialog(app, cui.alert_dialog, 'cancel');
    footer.disabled();
    app.step_only();
    click(app, action);
    app.step_only();
    assert.equal(app.poll_dialog_action_notification_v1(), undefined);
    assert.equal(dialog.is_open(), true);

    footer.disabled(false);
    app.step_only();
    for (const key of ['tab', 'enter']) {
      app.key('down', key).key('up', key).step_only();
    }
    const event = app.poll_dialog_action_notification_v1();
    assert.equal(event.kind, 'dialog-action');
    assert.equal(event.role, 'cancel');
    assert.equal(event.source, 'keyboard');
    assert.equal(event.eventIndex, 0);
    const close = app.poll_notification_v1();
    assert.equal(close.kind, 'surface-close');
    assert.equal(close.frame, event.frame);
    assert.equal(close.result, 2);

    for (const read of [
      () => app.poll_value_notification_v1(),
      () => app.poll_component_notification_v1(),
    ]) {
      dialog.open();
      app.step_only();
      click(app, action);
      app.step_only();
      assert.equal(read().kind, 'activation');
      assert.equal(app.poll_dialog_action_notification_v1().result, 2);
    }

    action.dialog_action('none');
    dialog.open();
    app.step_only();
    click(app, action);
    app.step_only();
    assert.equal(app.poll_dialog_action_notification_v1().kind, 'activation');
    assert.equal(app.poll_dialog_action_notification_v1(), undefined);
    assert.equal(dialog.is_open(), true);
    assert.deepEqual(callbacks, []);
  } finally {
    app.dispose();
  }
});

test('removing the Button excludes its queued activation and keeps close',
    {skip: legacyProvider}, () => {
  const app = new cui.App();
  try {
    const {dialog, action, callbacks} = reportDialog(app, cui.dialog, 'close');
    click(app, action);
    app.step_only();
    action.remove();
    const close = app.poll_dialog_action_notification_v1();
    assert.equal(close.kind, 'surface-close');
    assert.equal(close.result, 3);
    assert.equal(close.node, dialog);
    assert.deepEqual(callbacks, []);
    assert.equal(app.poll_dialog_action_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
});

test('unavailable typed polling keeps the ordinary callbacks in order', () => {
  const native = require(process.env.CUI_NODE_ADDON);
  const poll = native.pollDialogActionNotificationV1;
  const app = new cui.App();
  try {
    assert.equal(app.supports_dialog_composition(), true);
    assert.equal(app.supports_dialog_action_notifications(), !legacyProvider);
    const {action, callbacks} = reportDialog(app);
    click(app, action);
    app.step_only();
    if (!legacyProvider) native.pollDialogActionNotificationV1 = undefined;
    assert.equal(app.supports_dialog_action_notifications(), false);
    assert.throws(() => app.poll_dialog_action_notification_v1(), /unavailable/);
    assert.deepEqual(callbacks, []);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(callbacks, ['click', 1]);
  } finally {
    native.pollDialogActionNotificationV1 = poll;
    app.dispose();
  }
});
