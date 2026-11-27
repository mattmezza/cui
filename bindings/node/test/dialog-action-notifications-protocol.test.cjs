'use strict';

const assert = require('node:assert/strict');
const {App} = require('..');

const mode = process.env.CUI_DIALOG_ACTION_FIXTURE;
const app = new App();
try {
  assert.equal(app.supports_dialog_action_notifications(), true);
  if (['valid', 'index-only', 'source-only'].includes(mode)) {
    const event = app.poll_dialog_action_notification_v1();
    assert.equal(event.kind, 'dialog-action');
    assert.equal(event.role, 'close');
    assert.equal(event.source, mode === 'index-only' ? undefined : 'accessibility');
    assert.equal(event.eventIndex, {valid: 0, 'index-only': 0xffffffff}[mode]);
    assert.equal(event.frame, (1n << 64n) - 1n);
    assert.deepEqual(event.handle, {slot: 0xffffffff, generation: 0xfffffffe});
    assert.deepEqual(event.dialogHandle, {slot: 0xfffffffd, generation: 0xfffffffc});
    assert.equal(event.node, undefined);
    assert.equal(event.dialog, undefined);
  } else if (mode === 'unrequested') {
    assert.throws(() => app.poll_value_notification_v1(), /invalid V1 notification output/);
  } else {
    assert.throws(() => app.poll_dialog_action_notification_v1(), /invalid Dialog action evidence/);
  }
} finally {
  app.dispose();
}
