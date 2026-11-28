import {App, carousel, combobox, dropdown_button, item, list_view, radio, radio_group, select, stepper, tabs, tree} from '../index.cjs';
import type {Node, NotificationHandleV1, SelectionChangeControl, SelectionChangeNotificationV1} from '../index.cjs';

for (const field of [radio_group(), tabs(), select(), list_view(), stepper()]) {
  field.on_selection_change(function (event) {
    const owner: SelectionChangeControl = this;
    const node: SelectionChangeControl = event.node;
    const snapshot: SelectionChangeNotificationV1 = event;
    const selected: Node | undefined = event.selectedNode;
    const handle: NotificationHandleV1 = event.selectedHandle;
    const frame: bigint = event.frame;
    const kind: 'selection-change' = event.kind;
    void [owner, node, snapshot, selected, handle, frame, kind];
    // @ts-expect-error The copied handle is read-only.
    event.selectedHandle.slot = 0;
  }).on_selection_change(null);
}

const option = item('first', 'First');
select().detail('Environment').children(option).select(option).on_selection_change(() => {}).detail('Rollout');
stepper().stepper_visual().on_selection_change(() => {}).stepper_fill();
radio_group().animate_selection().on_selection_change(() => {}).animate_selection(false);

for (const other of [combobox(), radio(), tree(), carousel(), dropdown_button()]) {
  // @ts-expect-error These controls are outside the single-selection callback contract.
  other.on_selection_change(() => {});
}
const supported: boolean = new App().supports_selection_change_callbacks();
void supported;
