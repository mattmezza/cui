import {App, data_table, data_table_content, label} from '../index.cjs';
import type {DataTable, DataTableContent, DataTableColumnState, DataTableGeometryNotificationV1,
  DataTableInteractionNotificationV1, DataTableRowHeaderNotificationV1,
  DataTableSortDirection} from '../index.cjs';

function check(event: DataTableInteractionNotificationV1): number | DataTableSortDirection | undefined {
  switch (event.reason) {
    case 'selection':
      return event.previousRowKey;
    case 'sort':
      return event.direction;
    case 'activate':
      return event.rowKey;
    case 'context': {
      const phase: 'request' = event.phase;
      return phase === 'request' && event.area === 'cell' ? event.rowKey : undefined;
    }
  }
}

const table = data_table('inbox').table_data(['Subject'], [['Design feedback']], [80]);
table.capture_data_table_interactions().on_data_table_interaction(function (event) {
  const owner: DataTable = this;
  check(event);
  owner.on_data_table_interaction(null);
});
// @ts-expect-error Label does not produce table events.
label('Inbox').on_data_table_interaction(check);
// @ts-expect-error Undefined is not the explicit handler removal value.
table.on_data_table_interaction(undefined);
declare const app: App;
const event = app.poll_interaction_notification_v1();
if (event?.kind === 'data-table-interaction') {
  check(event);
  // @ts-expect-error Snapshots are read-only.
  event.column = 7;
}
function geometry(event: DataTableGeometryNotificationV1): number {
  return event.reason === 'move' ? event.index : event.width;
}
const layout: DataTableColumnState = table.configure_table_columns([{width: 200, movable: true}])
  .capture_data_table_column_events().on_data_table_column_event(function (change) {
    geometry(change);
    this.on_data_table_column_event(null);
  }).table_column_layout(0);
// @ts-expect-error The observed display position is read-only.
layout.displayIndex = 1;
// @ts-expect-error Each layout needs a width.
table.configure_table_columns([{movable: true}]);
if (event?.kind === 'data-table-geometry') geometry(event);

const pinnedCount: number = table.pin_table_columns(1).table_pinned_column_count();
const canPinColumns: boolean = app.supports_data_table_column_pinning();
const canLoadTable: boolean = app.supports_data_table_loading();
table.table_loading().table_loading(false);
// @ts-expect-error Loading requires a boolean.
table.table_loading('busy');
// @ts-expect-error The pin count is numeric.
table.pin_table_columns('1');
// @ts-expect-error Pinning belongs to DataTable.
label('Inbox').pin_table_columns(1);

function header(change: DataTableRowHeaderNotificationV1): number {
  if (change.reason === 'context') {
    const phase: 'request' = change.phase;
    const source: 'pointer' | undefined = change.source;
  }
  return change.rowKey;
}
table.configure_table_row_headers(true, 48).capture_data_table_row_header_events()
  .on_data_table_row_header_event(function (change) {
    const owner: DataTable = this;
    owner.table_row_header_bounds(header(change));
    // @ts-expect-error The stable row key is a readonly value.
    change.rowKey = 11;
  });
if (event?.kind === 'data-table-row-header') header(event);
// @ts-expect-error DataTable row headers are unavailable on Label.
label('Inbox').configure_table_row_headers();

const initial = [{rowKey: 80, column: 0}] as const;
table.configure_table_multi_selection(4).replace_table_selection_set(initial)
  .capture_data_table_selection_sets().on_data_table_selection_set(function (change) {
    const owner: DataTable = this;
    const source: 'keyboard' | 'pointer' | 'accessibility' | undefined = change.source;
    const row: number = change.primary.rowKey;
    owner.on_data_table_selection_set(null);
    // @ts-expect-error An owning snapshot has readonly entries.
    change.previous[0].column = 2;
  });
// @ts-expect-error A selection pair declares both axes, even when one is zero.
table.replace_table_selection_set([{rowKey: 80}]);
if (event?.kind === 'data-table-selection-set') {
  const phase: 'change' = event.phase;
  // @ts-expect-error The copied snapshot cannot be appended to.
  event.value.push(...initial);
}
const selected = table.table_selection_set();
// @ts-expect-error Live selection readback is also an immutable copy.
selected[0].rowKey = 1;

const content: DataTableContent = data_table_content('subject', 80, 0).children(label('Design feedback'));
const canCompose: boolean = app.supports_data_table_content();
table.children(content, data_table_content('header', 0, 0));
// @ts-expect-error DataTable children must be addressed content slots.
table.children(label('Regular child'));
// @ts-expect-error The row key is numeric.
data_table_content('bad', '80', 0);
