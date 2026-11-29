# Retained Notification event checkpoint

| Route | Existing state and result | Dispatch, ownership and evidence |
| --- | --- | --- |
| Immediate Base | Caller-owned bounded stack advances entries through entrance, presentation and exit. The existing synchronous close observer distinguishes explicit removal from timeout. | The legacy close hook runs after removal, then the observer runs before the next removal. Handler and typed record are borrowed. Neither the timeout nor an explicit close establishes an input source at completion. |
| Styled and Root | Each card, built-in action and Close control can accept its own input. Dismissal and completed removal are separate events. The middle-click shortcut can also start exit. | Each built-in activation coalesces within its control's submission. A single accepted activation can supply pointer, keyboard or accessibility evidence. Multiple inputs provide a count and frame. Custom children keep their own handlers. |
| Retained C | The bridge owns the node and stack entry. A card-body activation dismisses and queues one owner Click. The Close control dismisses. Completed exit queues one owner Close with `CLOSED`. | The bridge uses the same bounded FIFO for ordinary action buttons, value changes, card activation and completion. Callers poll after stepping. Body and Actions children keep their own handles and types. Removing a card or its ancestor drops unread origin records and removes the entry silently. |
| Retained language builders | Python, JavaScript, TypeScript, Go and Rust support body activation, ordinary child events and completed Close through the existing bridge provider. | Managed callbacks dispatch after a step. They keep the original Click and completed Close views in this slice. The new typed views and optional Close-control notification are exposed in C. |

Existing regression tests cover panel geometry, keyboard and touch action
admission, focus pause, auto-hide, re-opening, and stale child handles.
[Bridge fixture](../../tests/unit/test_bridge_notification_action.c)
[Immediate activation contract](../STATUS_COMPONENTS.md#observe-activations-in-c)

## Proposed contract

Add two bits to the existing wide collection poll. The typed activation view
of the existing card-body Click reports Card, accepted activation count, and
optional source and frame-local index. The typed completed Close reports
Explicit or Timeout after the exit phase. It carries no initiating input
evidence. Keep Click and Close in their existing queue positions and preserve
their previous projections for other polls.

An owner may also enable `cui_bridge_notification_set_close_activation_v1`
for the in-app Close control. This is an additional typed-only ACTIVATE,
queued at the actual accepted Close interaction. It precedes that card's later
completed Close. When both built-in controls accept input in one submission,
Card precedes Close control, matching the immediate reducer. Other pollers
skip the extra activation and still receive the completed Close. A control
can coalesce several accepts in one frame, with source and input index omitted
when a single input cannot be identified. Child controls continue to publish
their own events. The middle-click shortcut reports the same explicit
completion, and the owner setter and timeout generate no activation.

Reuse the existing Base completion and Styled activation observation sites.
Private retained hooks can carry the existing descriptor's owner userdata
through synchronous observation. They run under the bridge step; no caller
handler or extra retained pointer is added. One copied queue record represents
each existing Click or Close. Activation and lifecycle records hold no text
or allocated data. Usual queue capacity errors apply. Overflow keeps the
original input and state mutation behavior, and a discarded record does not
replay. Use one queue route per side effect. Programmatic close, removal and
shutdown do not synthesize an activation. Owner disable and hidden/inert
routing retain the existing behavior of the respective card and child controls.

## Compatibility and slices

Guessing expiry from frame time or the auto-hide setting fails after focus
pause and explicit dismissal. A standalone queue would split action and
lifecycle ordering. Adding a legacy Click for the built-in Close would invoke
old application handlers. A second immediate registration would give apps two
ways to dispatch the same state change. Project the existing records in the
wide FIFO, and gate the separately identified Close-control activation both at
production and decoding. The Base/Styled public layouts and the bridge
notification wire sizes are unchanged.

1. Commit this audit before code changes.
2. Add private forwarding and C projections, then exercise both exact and
   legacy paths, coalescing, queue capacity, stale ownership, pause, explicit
   dismissal and timeout in headless tests. Extend the runnable Reports card.
3. Update the C guide, source metadata, distributions, and agent skill.
   Dedicated language helpers, OS notification delivery, and physical input
   and assistive-technology acceptance remain separate.
