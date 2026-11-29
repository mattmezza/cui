# DatePicker trigger presentation V1

The three Styled DatePicker paths paint their own Outline buttons with frozen
control metrics. Existing date-pattern presentations control the text only.
The frozen [Styled picker](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/time/date_picker.rs)
offers size, minimal appearance and focus-ring choices. CUI already has shared
named control sizes, Ghost paint and a focus-ring override in Button.

Add one `cui_date_picker_presentation_v1` record containing pattern, design
size, minimal appearance and a hide-focus-ring flag. The three Styled
`_present_v1` functions borrow that record and use the original typed
selection handlers and results. A zero record gives the legacy appearance,
including Outline and keyboard focus ring. Minimal uses the theme's Ghost
treatment including hover and press. Named sizes apply to trigger and clear
button. The focus-ring setting affects that same pair. Popup Calendar cells
keep their explicit `calendar.cell_size`. The TimeField and preset controls
keep their own metrics, so large triggers do not imply an unusably large popup.

Reuse the Button paint path after the existing picker reducer. Verify that
style changes leave accepted input, focus ownership, selection callback timing,
visible date formatting and accessible trigger names intact. Keep all existing
signatures and types. Legacy entry points delegate with the previous pattern
and default chrome. Avoid a full Button options override, which includes
interaction ownership and callback slots already managed by the picker.
There are no additional layout passes, callbacks, allocations, retained
resources or binding options. Base continues to own semantics and accepts
caller-authored chrome around its existing APIs.
