# Scrollable date-only picker popups

| Path | State and events | Existing layout |
| --- | --- | --- |
| Standard immediate DatePicker | Caller-owned single date or partial/complete range. One final change callback before a net popup edge. | Clamps portal dimensions and clips overflowing Calendar paint. |
| Immediate DatePicker Actions | Caller-owned selections with an independent Calendar draft and typed change/edge handlers. Presets and Clear use existing target validation. | Rejects an undersized viewport before reduction when presets are present. |
| Retained C DatePicker | Node-owned values and optional text-entry draft. Changes are queued before popup edges. | Standard layout without presets. The actions path drops presets when available space is below the estimate. |
| Immediate and retained DateTime | Civil value, owned by caller or node, with existing applied changes and net edges. | Responsive route uses bounded vertical scrolling and shared scrollbar style. |

Extract the responsive viewport and composition logic from DateTime into the
Styled picker module. Add scrollable Styled entry points for both date-only
shapes and the Actions facade. Retained C uses the responsive route by default
and accepts the existing per-node scrollbar setter. Both controllers keep
Calendar, time and preset semantics in their original scopes. The gallery uses
the same entry points and sizes the preview to exercise short windows.

The shared viewport uses the normal Calendar size estimate and variant-specific
content additions. Preserve the selected month count, compact cells to the
existing minimum, and scroll vertically when height is limited. Existing
context-owned scroll state tracks content geometry across frames. Reopen from
the initial calendar focus. Present all configured preset rows and include
them in the responsive Tab order. The date-only field outside the popup
keeps its layout and normal entry behavior. Moving the scroll position never
reports a selection change or a popup lifecycle event.

Only the new immediate APIs opt into this policy. Keep legacy wrappers and
Base results, state ownership, order, and mutation behavior compatible.
In a valid but unusably small viewport, disable the trigger and close with
INVALID_VIEWPORT when no earlier close reason applies. Borrow the style for
submission. Do not add binding builders or change the notification ABI.

Exercise short single-date and range selection, preset focus and activation,
wheel and touch, hideable bars, resize and prior APIs. Verify the copyable C
snippets against the current public headers.
