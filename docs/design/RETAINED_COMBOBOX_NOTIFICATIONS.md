# Retained ComboBox notification design

Checkpoint against `f0b6ffa2`. This slice distinguishes two existing bridge
notifications. See the [family event coverage](COMPONENT_EVENTS_REMAINING.md)
and the [original producer audit](BRIDGE_VALUE_NOTIFICATIONS_SLICE.md).
The [C view](../BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons) is implemented.
The owning language views in slice 2 are proposed.

| Enqueue site | Model and event boundary | Existing queued snapshot |
| --- | --- | --- |
| `result.query_changed` in `bridge_render_group` | The C edit reducer owns query mutation through the retained ComboBox's editor. Multiple edits in a step can produce one aggregate Query record. Bridge enqueue happens after the widget returns. | Current plain query bytes, plus the previously stored selected Item slot and generation when valid. |
| `result.changed` in the same function | The C widget can confirm a different Item. The bridge maps its Core ID to a direct child before enqueue. Keyboard and pointer use the same aggregate record. | Current plain query bytes and the newly stored selected Item slot and generation. |
| Programmatic text/selection setters, disabled input, repeat selection | Setters update the model silently. The existing disabled and unchanged cases produce no reason or change record. | No notification. |

When both aggregate flags are set in one step, the bridge enqueues Query first
and Selection second. This is bridge enqueue order, irrespective of which
underlying input arrived first. These calls already return committed outcomes.
The retained model, Core reducer, event consumption, capture/focus handling and
post-step delivery rules stay as they are. There is no request, submission,
callback veto or independent selection index, nor reliable event-specific
input evidence at this seam. Enter can select an Item through the existing
widget behavior. A result with the same selected Item has the existing
reducer's unchanged behavior. Matching text, highlighting or opening the list
never implies selection.

## Proposed compatible view

Add `CUI_BRIDGE_PAYLOAD_COMBOBOX` at unused tag 11 and advertise its bit as
`CUI_BRIDGE_VALUE_COMBOBOX_V1`. Use the existing V1 CHANGE envelope and a fixed
payload containing a reason (Query or Selection) and the historical selected
Item handle from the same legacy snapshot. The existing separate copy of the
complete plain UTF-8 query remains the text transport. Query reason reports
typing even if a selection exists. If both records exist, the Query record
keeps the earlier selected handle; its text is the already shipped aggregate
query snapshot. Neither copy owns the underlying node, and a selected handle
can become stale independently of the origin. Zero means the snapshot has no
resolved selection. A Selection reason requires a mapped live selected Item
when enqueued.

Use explicit reason arguments at the two render enqueue sites. Classification
by node kind alone cannot recover the reason. Reading the latest getter on
polling would lose ordering and historical values. Reusing TEXT and SELECTION
would expand the meaning of masks older applications already use. A distinct
bit lets those applications keep their established LEGACY projection. The V1
union already has enough room, so a new envelope version or queue would add
cost and complicate interleaving without improving accuracy.

Legacy polls, the original notification poll and any mask excluding the new
bit keep the previously shipped projection and all fields. A requesting
consumer drains the same queue once. The exact size, buffer retry, origin
generation checks, bounded text copy, queue-full behavior and owner-thread
rules of the V1 bridge still apply. The extension adds no per-event allocation.

## Implementation slices and proof

1. Add the C reason, capability bit and snapshot at the two existing enqueue
   sites. Preserve the complete old projection, including order and
   multiplicity. Drive real query-only, selection-only and same-step activity
   headlessly. Cover UTF-8 ownership, historical handles, disabled and silent
   setter behavior, capacity retry, old-poll interleaving and overflow.
2. Add owning, explicitly opted-in manual views in Python, JS/TS, Go and Rust.
   Older-provider capability probes, old wrapper masks and callback behavior
   must remain compatible. Verify against a current provider and a provider
   without the capability. Legacy on-change handlers continue using legacy
   events. Direct C selection observers and host input evidence remain separate.

Commit C and binding changes independently and update the current binding
matrix, usage guide, metadata and generated consumer resources with each slice.
