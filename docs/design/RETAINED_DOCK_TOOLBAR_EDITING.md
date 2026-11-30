# Editing in retained Dock panel toolbars

| Surface | Owner and timing | Results and lifetime |
| --- | --- | --- |
| Retained Dock toolbar | The app owns a named Row on each direct Item. Dock submits that Row only in the active visible pane. | Existing buttons and toggles keep their own events. The slot clips paint, hits and semantics. Detached, inactive or removed children cannot activate. |
| Retained Input | The bridge owns the edit buffer and interaction state. The current field reduces routed input during composition. | Change and opt-in typed Submit use the shared FIFO. Submit copies its text and optional key evidence. Secure inputs follow the usual redaction rules. |
| Retained Select and Combobox | The app creates ordinary Item options and controls authored configuration. The bridge owns popup, selection and query state. | Select reports its ordinary selection. Combobox reports typed query and selection changes in their existing order. The popup is a nonmodal portal. |

Admit Input, Select and Combobox in existing retained toolbar Rows and normal
structural descendants. Accept direct Item options of Select and Combobox.
The public factory, event schema and layout packet stay the same. Existing
layout, palette, design sizes and typed notifications remain available.
The guide shows compact controls sized to the 32 logical pixel toolbar.

Reuse the bridge's bounded-choice lifecycle. Publish a popup only for a live
anchor. Dock supplies the latest group and toolbar extent to the retained
implementation privately before reducing child input. When that placement
changes or the app changes the toolbar layout, suppress previous-snapshot input
for one submission, close the popup and cancel transient editing. A returning
panel reestablishes input after publishing its new bounds. Previously applied
text, selection and queued notifications survive. The physical coordinates for
normal routing still come from the last presented frame. Disabled, fully
clipped and omitted triggers cannot keep an active popup. The application stays
on the owner thread and applies new edits or decisions between steps.

Always leaving portaled state live would allow selection against a vanished
anchor. Layout and input already have separate phases in Core. A second
synchronous composition just to hit-test Dock children would duplicate user
work and change event timing. Use the existing retained render and one
geometry refresh instead. The working example uses an editable report name
and a filter without inventing a Dock-specific event.

Verify ordinary editing and typed submission, popup paint outside the strip,
focus and option changes, and stale pointer, accessibility and composition
input while a pane moves, is clipped, disabled or becomes inactive. Keep the
immediate Styled Dock contract and existing C bridge controls. More popup and
editor kinds and foreign-language toolbar authoring remain separate work.
