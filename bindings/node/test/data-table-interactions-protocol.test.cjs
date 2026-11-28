'use strict';
const assert = require('node:assert/strict');
const {App} = require('../index.cjs');
const app = new App();
try {
  assert.equal(app.supports_data_table_interactions(), true);
  assert.deepEqual(app.interaction_notification_categories_v1(), ['data-table-interaction', 'data-table-selection-set']);
  for (const mode of ['valid', 'index-only']) {
    process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = mode;
    const event = app.poll_interaction_notification_v1();
    assert.equal(event.frame, 0xffffffffffffffffn);
    assert.deepEqual(event.handle, {slot: 0xffffffff, generation: 0xfffffffe});
    assert.equal(event.node, undefined);
    assert.deepEqual([event.phase, event.area, event.rowKey, event.column],
      ['request', 'cell', 0xffffffff, 16]);
    assert.equal(event.source, undefined);
    assert.equal(event.eventIndex, mode === 'index-only' ? 0 : undefined);
  }
  for (const mode of ['wrong-phase', 'wrong-target', 'unknown-source']) {
    process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = mode;
    assert.throws(() => app.poll_interaction_notification_v1(), /invalid DataTable/);
  }
  process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = 'set-valid';
  const set = app.poll_interaction_notification_v1();
  assert.equal(set.kind, 'data-table-selection-set');
  assert.equal(set.eventIndex, 0);
  assert.equal(set.source, 'accessibility');
  assert.deepEqual(set.previous, [{rowKey: 0xffffffff, column: 16}]);
  assert.deepEqual(set.value, [{rowKey: 31, column: 1}, {rowKey: 0xffffffff, column: 16}]);
  for (const mode of ['set-duplicate', 'set-no-op', 'set-size', 'set-count', 'set-overflow']) {
    process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = mode;
    assert.throws(() => app.poll_interaction_notification_v1(), /invalid|unchanged|capacity/i);
  }
  for (const [mode, phase, source] of [['context', 'request', 'pointer'],
    ['accessibility', 'activate', 'accessibility']]) {
    process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = `row-header-${mode}`;
    assert.equal(app.supports_data_table_row_header_events(), true);
    const event = app.poll_interaction_notification_v1();
    assert.equal(event.kind, 'data-table-row-header');
    assert.deepEqual([event.phase, event.source, event.rowKey, event.eventIndex, event.frame],
      [phase, source, 0xffffffff, 0, 0xffffffffffffffffn]);
  }
  for (const mode of ['invalid-source', 'reserved', 'zero-key', 'wrong-phase']) {
    process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = `row-header-${mode}`;
    assert.throws(() => app.poll_interaction_notification_v1(), /invalid DataTable row header/);
  }
  process.env.CUI_DATA_TABLE_INTERACTION_FIXTURE = 'no-category';
  assert.equal(app.supports_data_table_row_header_events(), false);
} finally {
  app.dispose();
}
