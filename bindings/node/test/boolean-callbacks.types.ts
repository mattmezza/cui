import {App, checkbox, switch_control, toggle, radio} from '../index.cjs';
import type {BooleanChangeControl} from '../index.cjs';

for (const control of [checkbox('digest'), switch_control('sync'), toggle('compact')]) {
  control.on_boolean_change(function (event) {
    const owner: BooleanChangeControl = this;
    const value: boolean = event.value;
    const node: BooleanChangeControl = event.node;
    const frame: bigint = event.frame;
    const kind: 'boolean-change' = event.kind;
    void [owner, value, node, frame, kind];
    // @ts-expect-error The applied snapshot is read-only.
    event.value = false;
  }).on_boolean_change(null);
}
// @ts-expect-error Standalone Radio has a separate select-only contract.
radio('option').on_boolean_change(() => {});
const supported: boolean = new App().supports_boolean_change_callbacks();
void supported;
