# MessageScroller row moves

This addition lets an application reorder a live conversation without
recreating rows and their descendants. It uses the existing viewport anchor
and the existing scroll notification contract.

| Entry point | State and lifetime | Results and dispatch |
| --- | --- | --- |
| Base MessageScroller | Caller owns message order and renderer userdata. The bounded scroller owns row IDs, heights, scroll and following state. | Synchronous model operations return success. The presenter reports its usual per-frame result. |
| Styled MessageScroller | The renderer is borrowed during submission. Layout supplies measurements for the submitted rows when the frame ends. | The optional call-local scroll observer reports the final offset and following policy for the submission. |
| Retained legacy MessageScroller | Bridge owns the node tree. Count changes use the existing legacy reset/follow behavior. | Existing queued scalar Change and opt-in typed scroll snapshots. Moves require anchor mode. |
| Retained anchor mode | Bridge owns node and scroller order. Callers pass generation-checked handles scoped to one parent. | A successful move changes order immediately and preserves descendants. Existing offset/following notifications are produced on submission. |

## Contract

- Base moves one live row before a boundary in the pre-move order. The count
  names the end boundary. Submit the caller's records in the resulting order
  and leave mutation until after the frame ends.
- Retained C uses the same boundary convention with live direct row handles.
  An all-zero destination appends. Moving before self or the current successor
  succeeds without changing the model. Reject stale handles, children of another
  scroller, non-row descendants and legacy mode before mutation.
- The row carries its ID and height through the move. Incorporate completed
  measurements before reordering and recompute last-row gap handling. A zero
  content height stays effectively zero in the positive-height virtual index.
  Existing positive sizes are unchanged.
- Keep the first visible row and its exact offset within the new scroll limits,
  including when that row moves. Tail-following remains active. A row made
  invisible follows normal clipping and focus rules. Pointer targeting still
  uses the most recent completed frame.
- The move makes no allocations and does not dispatch or enqueue an event. On
  the next retained submission, existing scroll observers may report the new
  final offset. Queued activations already referring to a moved child retain
  their handles and positions in the queue.

## Alternatives and delivery

Remove and insert assigns new row and child identities. Resetting positional
geometry would lose cached heights and the reader's anchor. A general node
reparent API would introduce cross-owner focus and lifetime rules. The scoped
same-scroller operation keeps state ownership and dispatch unchanged.

Implement the Base model, retained bridge, and a runnable conversation action
with regression coverage for legacy behavior, both move directions, fractional
anchoring, row and child identity, invalid calls, and queued events. Record the
additive C entry points in consumer docs and the bundle metadata. Foreign
language builders and retained batch splicing remain separate follow-ups.
