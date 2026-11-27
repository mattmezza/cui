'use strict';

const assert = require('node:assert/strict');
const {App} = require('..');

const mode = process.env.CUI_DIALOG_CLOSE_FIXTURE;
const app = new App();
try {
  assert.equal(app.supports_dialog_close_notifications(), true);
  assert.equal(app.supports_dialog_action_notifications(), mode !== 'close-only');
  if (['valid', 'index-only', 'source-only', 'request', 'close-only'].includes(mode)) {
    const event = app.poll_dialog_notification_v1();
    assert.equal(event.kind, 'dialog-close');
    assert.equal(event.result, 3);
    assert.equal(event.cause, mode === 'request' ? 'request' : 'close-icon');
    assert.equal(event.source, ['index-only', 'request'].includes(mode) ? undefined : 'accessibility');
    assert.equal(event.eventIndex, {valid: 0, 'index-only': 0xffffffff, 'close-only': 0}[mode]);
    assert.equal(event.frame, (1n << 64n) - 1n);
    assert.deepEqual(event.handle, {slot: 0xffffffff, generation: 0xfffffffe});
    assert.equal(event.node, undefined);
  } else if (mode === 'unrequested') {
    assert.throws(() => app.poll_dialog_action_notification_v1(), /invalid V1 notification output/);
  } else {
    assert.throws(() => app.poll_dialog_notification_v1(), /invalid Dialog close evidence/);
  }
} finally {
  app.dispose();
}
