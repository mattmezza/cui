# ColorPicker in retained Notification slots

| Existing route | State and input | Events and lifetime |
| --- | --- | --- |
| Retained inline ColorPicker | The leaf owns RGBA and the shared inline HSV reducer. The caller can assign RGBA between steps. | One applied Change per submission uses the existing copied RGBA payload. The inline presentation has a minimum content width. |
| Retained ColorPicker with palette | Optional copied configuration owns the hex editor, palette, preview and live channels. The popup currently opens a modal focus scope. | Applied color Change precedes the optional lifecycle and Commit records. A swatch or valid hex Enter commits. Channel edits apply without closing. Escape and outside press withdraw with their ordinary reasons. Omission and disable are silent. |
| Retained Notification | Body and Actions own admitted controls. Existing calendar popups use the available viewport around their trigger and the card's independent Close. | The popup is nonmodal. Outside recipients keep their input and focus. Omitted, clipped or ending content silently retires the popup. The card reports its own completed close. |

Admit the ColorPicker leaf in both retained Notification slots. The ordinary
RGBA and popup APIs stay the same. Use the existing minimum width for the
inline picker and clip its paint and targets to the slot where space runs out.
The palette trigger fits the slot. The nonmodal palette uses the available
band around the trigger and card Close, and scrolls inside short viewports.
Request another placement frame when the trigger or protected band moves.

A primary press outside the palette dismisses it without consuming the
receiving pointer input or redirecting its focus. A press on the trigger
waits for activation, which toggles the popup with the Trigger reason.
Escape inside, a selected swatch and a valid hex confirmation restore an
eligible trigger. Preserve real evidence and the existing queue order.
Outside dismissal wins over older queued palette input in the same step,
matching the existing palette reducer. A card closing, leaving the viewport
or omitting the leaf retires the popup without a new record. Reopening
starts from the committed RGBA, including already applied channel edits.

Use a private presentation policy in the existing picker. An inline-only
admission would omit the compact palette that fits notification actions.
Leaving the palette modal would block the card's Close button. A special
picker factory or notification-specific events would duplicate public APIs
and application state. Preserve standalone modal behavior and ordering.

Use focused Linux tests for narrow geometry, outside pointer and focus,
trigger toggle, stale hex and swatch input, commit ordering, omission, exit,
and the inline fallback. Extend the runnable retained C Appearance example
with an Actions slot mode. Keep existing Base, Styled and retained tests as
compatibility evidence. The existing foreign inline builders keep their
current API. Language-specific slot acceptance and new popup wrappers remain
open.
