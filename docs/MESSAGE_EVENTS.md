# MessageScroller exact offset and following-tail observers

Include `cui/cui_message_events.h`. `cui_base_message_scroller_events` and
`cui_message_scroller_events` append a borrowed `cui_message_scroller_handler` to
the old arguments. Their result carries the exact old return in `control_result`,
`valid`, independent `offset_changed`/`tail_changed`, delivered zero/one
`offset_change_count`/`tail_change_count`, and `count_overflow` (always false).

Use `cui_message_scroller_events_with_jump_style` when styling the built-in jump
button. It accepts the same handler and uses the same observer order and result.
[Immediate and retained jump styling](MESSAGE.md#style-the-built-in-jump-button)

Offset payload `cui_message_offset_change` contains metadata and double
`previous,value`. Tail payload `cui_message_tail_change` contains metadata and bool
`previous,value`; tail means the model's following policy, not proximity, rendered
visibility or receipt of a message. Exact double inequality determines offset
change; the existing reducer's tail tolerance remains unchanged. Float scrollbar
and semantic coordinates do not replace the double snapshot.

Each wrapper snapshots before any legacy maintenance, including Styled width
remeasure and Base previous-row-bound reconciliation/layout. It executes the old
operation exactly once and freezes both payloads after completion. Offset callback
runs first, then tail callback if each changed and its handler exists. Styled
observers run after legacy row/jump-content callbacks, tracked-bound registration,
paint and box closure. Base observers run after the complete old reducer. There is
no nested Base observer, second layout call or new allocation/listener storage.

`control_result.changed` includes row measurement and opacity animation; it does
not gate these observers. Offset can change during reconciliation before the
legacy reducer's local old-offset snapshot. Conversely, animation-only changed,
wake scheduling, or total/window changes with stable offset/tail emit nothing.
Tail can change while offset stays zero. Both payloads describe the same completed
operation, independently of callback activity on unrelated application state.

Metadata is CHANGE, UNKNOWN source, with genuine nonzero frame only. Aggregate
layout/measurement/wheel/key/bar/jump effects do not establish one input cause,
index or activation. Non-submission entry rejects before work. Ordinary admitted
inert/layout-only frame-zero maintenance preserves legacy results and change flags
but suppresses callbacks. Missing handlers also leave flags intact and counts zero.
Invalid legacy operations emit nothing; unsupported nonfinite internal offsets do
not generate fabricated previous values. Omission retains no handler.

Explicit reset/splice/append/prepend/measure/remeasure/to-item/to-end/scroll/layout
operations remain synchronous and result-only. Their changes before wrapper entry
are the new baseline, without a delayed event on the next draw. Changes caused by
maintenance inside the observed call are included with UNKNOWN origin. Repeated
submissions observe each call independently; result reads never replay callbacks.
Choose results or observers for application side effects.

Wheel and touch scroll deltas honor earlier event consumption. At an edge, a
delta that leaves the offset unchanged can go to an eligible parent and leaves
the conversation's following policy unchanged. [Nested scrolling](MESSAGE.md#pan-a-conversation-nested-in-a-scrollable-pane)

Payloads are pointer-free values: copy by assignment into caller storage and use
the copies after callback, frame or context destruction. This does not extend
active model lifetime. Handler/user are borrowed only through return. New observers
may copy payloads and mutate unrelated application data, but cannot mutate/free
active state, records, options/theme or input, recursively submit or destroy
context. Existing legacy renderer/jump callback behavior and restrictions remain
unchanged. State and collection must still agree and remain stable until
`cui_end_frame` completes because tracked bounds write into live state then.
Defer teardown accordingly. Later bounds reconciliation does not retain handlers.

The immediate observers report the scroll model. Application-specific read
receipts, transport, render completion and veto policy stay with their owners.
MessageScroller uses a different lifecycle from VirtualList's deferred finish.

`tests/unit/test_message_events.c` compares legacy and observed Base/Styled results,
row counts, consumed input and exact offsets through anchor/layout/width changes.
It exercises double offsets beyond float precision, tail-only changes, frozen
callback order, animation-only silence, passive/missing/invalid/omitted calls and
copied payload lifetime, and runs existing message regression assertions. Native
execution uses `python scripts/test_local.py --build-dir build -- -R message`.

## Observe offset and following policy from retained C

Probe `cui_bridge_collection_notification_payloads_v2()` for
`CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2`, then opt in on a scroller.

```c
uint64_t mask = cui_bridge_collection_notification_payloads_v2() &
                CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
if (mask)
    check(cui_bridge_message_scroller_set_scroll_notifications_v1(app, history, 1));
```

After stepping, include that bit when draining
`cui_bridge_poll_collection_notification_v2`. For a
`CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL` record, read `event.notification.node` and
`event.notification.payload.message_scroll`. The pointer-free payload contains
previous and final double offsets and following values. Check
`CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1` and
`CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1` independently. A short history
can change its following policy while both offsets stay zero. Capture works
with and without anchor edits.

At most one record summarizes a submission, including any offset or policy
changes the owner applied between steps. An opt-in offset record retains the
existing legacy Change in the same queue position. A following-only record is
available only to a poll negotiating the capability. Drain the shared queue
once and choose one delivery path for application side effects. Reading
`cui_bridge_message_scroller_get_following_v1` or `cui_bridge_get_value` returns
the latest submitted values without draining anything. Initially these are
following and zero. Animation alone produces no change. Frame-zero
maintenance may update the stored observation without a typed record. An
omitted scroller does not observe a new value.

The record reports applied state and carries the frame when known. Its
aggregate offset and policy can reflect layout as well as input, so it carries
no origin or input index. It follows the scroller's child events and precedes
events from later siblings. On `CUI_BRIDGE_CAPACITY` from `step` the
declaration-order prefix and applied state remain. The current getters can
resynchronize the app.
Queued records survive disabling capture. Copy a snapshot by value before reuse
of the poll output. Language builders use the existing scalar projection.

The runnable C conversation changes its toolbar from “Following latest” to
“Reading history”, then returns to the live end on a Button click.
[Conversation example](MESSAGE.md#compose-a-conversation-in-retained-c)
