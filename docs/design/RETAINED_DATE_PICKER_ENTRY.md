# Retained C DatePicker text entry

| Existing path | Ownership, dispatch and lifetime |
| --- | --- |
| Immediate numeric entry | The caller owns the committed date or range. CUI owns the bounded draft, history, validation and caret by field ID. Every admitted Enter validates in input order. The optional observer receives one net typed change after submission. The field never controls a popup. |
| Retained DatePicker | The node owns the applied date or range, calendar state, optional presets and popup. Ordinary DATE or DATE_RANGE snapshots copy the applied endpoints and ISO text onto the queue. Owner setters are silent. Optional popup edges follow value changes. |
| Retained Input | The node owns text and independent editing policy. Generic text snapshots and opt-in per-Enter notifications are separate from typed date changes. |
| Python, JS/TS, Go and Rust | Existing retained DatePicker builders support typed single dates. Text entry configuration and the field-bounds query are C-only. The C provider keeps existing symbols and queue projections. |

Add an optional localized text field above a retained DatePicker. Keep the
existing trigger, value setters, size, popup and actions APIs. Pass a versioned
configuration with optional bounded UTF-8 name and validation feedback. A
successful replacement copies the configuration and uses new semantic IDs.
Passing null removes the field. The focusable textbox has an ID distinct from
the DatePicker button, with separate IDs for single and range modes. The
DatePicker bounds continue to identify its trigger. Expose a field bounds
query for hosts and deterministic examples. Layout groups the controls along
the column axis even inside a retained Row.

Use the existing single-date or atomic range entry with the same built-in
numeric locale and the trigger's shared size and width. Custom display
patterns continue to affect the trigger. Invalid, incomplete and reversed
drafts show validation and preserve the committed value. An accepted draft
recenters Calendar and clears its partial range phase. Calendar, presets and
Clear leave a new committed value for the editor to pick up next frame.
Context-owned drafts use the normal editing, semantic and omission rules.
The SDL host can supply its existing clipboard interface during submission.

The retained node applies accepted dates and normal picker interactions on the
owner thread. Publish at most one final DATE or DATE_RANGE snapshot per step
with the DatePicker handle, even when more than one input is routed. It
precedes an optional popup edge. Typing, rejection and same-value submission
stay silent. Input does not explicitly open or close Calendar, restore focus,
introduce an Input Submit queue record, or dispatch application callbacks.
While the popup is open its existing modal scope owns input. Disabling the
DatePicker disables edit and picker together. Removal invalidates old targets
and queued records through the existing node lifecycle.

An independent retained Input would duplicate the draft and validate in
application code after the step. Extending the popup to contain the textbox
would change trigger focus and modal routing. The opt-in sibling uses the
validated immediate editor, preserves current popup behavior and supports
typing or picking the same value through one retained node. Embedded popup
editing, masks, civil DateTime and foreign builders remain separate work.

Verify actual typed and rejected submissions, atomic range edits, legacy poll
projection, calendar recentering, compatibility with presets and clear,
localized descriptions, owner assignment and stale focus after removal or
mode replacement. Run the existing immediate and retained picker regressions.
