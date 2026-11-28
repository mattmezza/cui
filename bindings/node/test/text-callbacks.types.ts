import {App, combobox, editor, input, input_group, number_input, otp_input, textarea} from '../index.cjs';
import type {TextChangeControl, TextChangeNotificationV1} from '../index.cjs';

for (const field of [input(), textarea(), editor(), input_group()]) {
  field.on_text_change(function (event) {
    const owner: TextChangeControl = this;
    const node: TextChangeControl = event.node;
    const snapshot: TextChangeNotificationV1 = event;
    const text: string = event.text;
    const frame: bigint = event.frame;
    const kind: 'text-change' = event.kind;
    void [owner, node, snapshot, text, frame, kind];
    // @ts-expect-error A delivered snapshot is read-only.
    event.text = 'edit';
  }).on_text_change(null);
}
input().on_text_change(() => {}).placeholder('Project title');
textarea().on_text_change(() => {}).textarea_layout({rows: 3});
input_group().on_text_change(() => {}).on_submit(() => {});
editor().on_text_change(() => {}).detail('c');

// @ts-expect-error A ComboBox has an independent query/selection contract.
combobox().on_text_change(() => {});
// @ts-expect-error NumberInput's applied value is scalar.
number_input().on_text_change(() => {});
// @ts-expect-error OTP is outside the plain-text allowlist.
otp_input().on_text_change(() => {});
const supported: boolean = new App().supports_text_change_callbacks();
void supported;
