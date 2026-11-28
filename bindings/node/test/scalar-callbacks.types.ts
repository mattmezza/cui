import {App, number_input, pagination, progress, rating, slider} from '../index.cjs';
import type {ScalarChangeControl, SliderModel} from '../index.cjs';

for (const control of [number_input(), pagination(), rating(), slider()]) {
  control.on_scalar_change(function (event) {
    const owner: ScalarChangeControl = this;
    const node: ScalarChangeControl = event.node;
    const value: number = event.value;
    const frame: bigint = event.frame;
    const kind: 'scalar-change' = event.kind;
    void [owner, node, value, frame, kind];
    // @ts-expect-error The applied snapshot is read-only.
    event.value = 0;
  }).on_scalar_change(null);
}
// @ts-expect-error Progress displays a value without producing Change.
progress().on_scalar_change(() => {});
declare const model: SliderModel;
// @ts-expect-error A controlled SliderModel uses its own request and receipt protocol.
model.on_scalar_change(() => {});
const supported: boolean = new App().supports_scalar_change_callbacks();
void supported;
