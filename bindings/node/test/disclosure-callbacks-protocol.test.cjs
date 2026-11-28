'use strict';

const assert = require('node:assert/strict');
const {App} = require('../index.cjs');
const native = require(process.env.CUI_NODE_ADDON);
const app = new App();
try {
  assert.equal(app.supports_disclosure_change_notifications(), true);
  assert.deepEqual(app.interaction_notification_categories_v1(), ['disclosure-change']);
  for (const mode of ['valid', 'index-only', 'source-only']) {
    process.env.CUI_DISCLOSURE_FIXTURE = mode;
    const event = app.poll_interaction_notification_v1();
    assert.equal(event.kind, 'disclosure-change');
    assert.equal(event.frame, (1n << 64n) - 1n);
    assert.deepEqual(event.ownerHandle, {slot: 0xfffffffc, generation: 0xfffffffb});
    assert.equal(event.ownerNode, undefined);
    assert.equal(event.node, undefined);
    assert.equal(event.source, mode === 'index-only' ? undefined : 'accessibility');
    assert.equal(event.eventIndex, mode === 'source-only' ? undefined : 0xffffffff);
  }
  for (const mode of ['owner', 'previous', 'same-value', 'checked', 'flags']) {
    process.env.CUI_DISCLOSURE_FIXTURE = mode;
    assert.throws(() => app.poll_interaction_notification_v1(), /invalid disclosure/);
    assert.throws(() => native.pollTypedDispatchEvent(app.handle, 1 << 20), /invalid disclosure/);
  }
  process.env.CUI_DISCLOSURE_FIXTURE = 'capacity';
  assert.throws(() => native.pollTypedDispatchEvent(app.handle, 1 << 20), {message: 'capacity'});
} finally {
  app.dispose();
}
