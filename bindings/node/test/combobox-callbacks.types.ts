import {combobox, item, select} from '../index.cjs';
import type {App, ComboBox, ComboBoxChangeNotificationV1, Item} from '../index.cjs';

combobox('region').on_combobox_change(function (event) {
  const owner: ComboBox = this;
  const origin: ComboBox = event.node;
  const reason: 'query' | 'selection' = event.reason;
  const selected: Item | undefined = event.selectedNode;
  const notice: ComboBoxChangeNotificationV1 = event;
  // @ts-expect-error Historical Items may have been removed.
  const required: Item = event.selectedNode;
  // @ts-expect-error The query is read-only.
  event.query = 'new text';
  // @ts-expect-error Retained ComboBox does not expose input evidence.
  event.eventIndex;
  void [owner, origin, reason, selected, notice, required];
}).on_combobox_change(null).on_change(event => {
  const frame: number = event.frame;
  void frame;
});

// @ts-expect-error Select has a separate event contract.
select('destination').on_combobox_change(null);
// @ts-expect-error Items do not offer owner change handlers.
item('region').on_combobox_change(null);

declare const app: App;
const supported: boolean = app.supports_combobox_callbacks();
if (supported) {
  const notice = app.poll_combobox_notification_v1();
  if (notice?.kind === 'combobox-change') {
    const origin: ComboBox | undefined = notice.node;
    void origin;
  }
}
