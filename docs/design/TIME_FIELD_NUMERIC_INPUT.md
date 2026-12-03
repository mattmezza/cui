# Direct value input for ordered TimeField

Design checkpoint on `3179c6b45`. The existing TimeField formats localized
time, exposes visible segments as spinbuttons and routes assistive focus to
their single keyboard owner. It has no numeric edit action.

| Entry point | State and output | Input and callback timing |
| --- | --- | --- |
| Legacy TimeField and ordinary localized V1 | Caller owns the time and the draft state. Each segment has its own keyboard stop. | Input reduces during submission. The existing optional observer sees the net applied time. |
| Ordered Base and Styled V1 | The caller supplies the time and state at frame admission. The root owns keyboard focus. | An internal bounded working copy reduces input at begin. The call that submits the admitted field applies the result and invokes its synchronous observer at most once. |
| Linux AT-SPI | The provider already copies committed values and numeric bounds. It can focus passive segments using the ordinary focus request. | Its opt-in numeric mailbox copies a finite scalar. Its native setter acknowledges transport. CUI decides whether the edit applies on the UI thread. |
| Browser and language builders | Chromium projects the committed role and value. The five public language builders expose the ordinary TimeField route. | Keep existing focus, text handling and notifications. Direct browser and foreign builder edits are outside this slice. |

## Contract

- The ordered field offers Set Value on each visible and enabled editable
  segment. Hour follows its current 12- or 24-hour domain. Minutes and seconds
  are 0–59. The period uses 0 for AM and 1 for PM. No capability is offered on
  the field root, disabled or read-only segments, or the ordinary field.
- Use the existing public numeric queue and its owned scalar. At its original
  dispatch index, offer the value privately to the exact currently admitted
  field for the previously published segment. Match the delegated root and
  segment range. A retired or omitted admission, revoked capability or change
  of the target's units drops the request. The bounded ordered participant
  receives only a borrowed prior semantic and copied numeric value.
- Clamp and round to the segment's discrete domain. Then apply the existing
  full-time validation rules. Rejection leaves the time alone, updates
  validation and counts as one rejected edit. A handled request consumes the
  input even when validation rejects it or the time stays equal. The receipt
  uses the original segment ID. The edit does not select a segment, move
  focus, create activation or supply keyboard or pointer evidence.
- A handled request ends that field's pending draft and IME session. It leaves
  another field's editing session alone. Later queued keys and valid source
  edits see the working time in order. No application callback runs at begin.
- The existing apply call publishes the new time and its net change once.
  Omitting submission discards the staged edit. Submission in an inert or
  already blocked scope discards it as well. As for other ordered input,
  a modal opened after application of the field can revoke the receipt in
  the completed tree. This does not roll back an applied time or observer.

## Implementation and verification

Extend the existing private ordered participant for this single action. Keep
ordinary numeric claims, public structs, frame admission and callback timing.
Register the capability during V1 ordered submission and revalidate it on
finalization. The Linux adapter can use its current numeric mailbox and
retire a segment token when its numeric domain changes.

A claim during widget submission would place the edit after keys already
reduced at begin. A synthetic key or pointer would change focus, lose the
absolute value, or misrepresent its source. Switching to a new dispatch phase
would change legacy timing. The proposed addition uses the existing ordered
path and requires none of those changes.

Verify in direct C and its distributions with mixed numeric and keyboard
batches, domain changes, whole-time validation, omission, read-only/disabled
state, focus and IME retirement. Use the actual ordered C widget in the
private Linux AT-SPI fixture. Leave platform browser value editing and
physical screen-reader acceptance open.

## Browser transport

The focused proxy must keep native text editing to host the browser's IME.
Switching it to a number control would remove its text selection interface.
Editable passive segments use native text inputs with a SpinButton role, so
the browser can perform Set Value there too. The passive mirror is hidden
while the focused proxy represents its segment.
[ARIA in HTML](https://www.w3.org/TR/html-aria/)

Chromium's native accessibility setter replaces the text field's value and
fires plain input and change events. The gallery handles one request on the
input event. Browser typing and IME use the existing InputEvent and
composition listeners. Parse a bounded decimal string, then queue the
existing qualified Set Value with the completed semantic index and ID. Core
still owns rounding, range validation, focus and input ordering. Withdraw
the passive native input when eligibility or its range changes.
[Chromium native setter](https://chromium.googlesource.com/chromium/src/+/refs/tags/149.0.7827.55/third_party/blink/renderer/modules/accessibility/ax_node_object.cc) ·
[Chromium form input event](https://chromium.googlesource.com/chromium/src/+/refs/tags/149.0.7827.55/third_party/blink/renderer/core/html/forms/html_form_control_element_with_state.cc)

Run `uv run tests/web/test_time_field.py --directory build/web` after building
the gallery. This headless test covers the DOM event, ordered navigation and
real browser composition. For the platform check, a private D-Bus session
with the AT-SPI registry and full Chromium 149 in headless mode sent native
Set Value to the passive Start time Minute and the focused Start time Hour.
Both produced trusted input events and updated the WASM value in place.
The separate Chromium headless shell used by Pages covers the DOM boundary.
Other browser engines and physical screen readers remain open.
