# Retained MessageScroller history splices

A history page can insert or replace several rows together. Trimming history
can remove a range. Each operation updates the retained tree and virtual
scroller together under the existing 64-row limit.

| Entry point | State and lifetime | Dispatch and results |
| --- | --- | --- |
| Immediate C splice | Application owns records. The bounded scroller owns stable IDs, estimated and measured heights, and the viewport. | Synchronous model result. Keep the existing fallback to the old numeric index or the final row when an anchor is removed. |
| Existing retained C edits | Anchor mode updates the same model for ordinary create/remove, insert-before and row moves. The bridge owns the tree. | Existing scroll observations happen on submission. Removed handles become stale and surviving handles stay live. |
| Retained C range splice | Borrow UTF-8 row descriptors and copy their contents. The bridge replaces a half-open interval of direct children with new Message or Item rows. Caller owns the output handle array. | No edit event or synchronous callback. The subsequent submitted offset and following policy use the existing Change and typed collection queue. |

## Contract

- Use two pre-edit boundary handles. The first is inclusive and the second is
  exclusive. An all-zero boundary names the end. Equal boundaries insert,
  including append at the end. The endpoints must belong to this scroller.
- Copy an explicit kind, required nonempty key, and optional text and detail
  for each new row. Equal keys among additions or with surviving nodes are
  invalid. Keys belonging to removed rows or their descendants can be reused
  with new handles. Attach ordinary Message slots after a successful call.
- Validate arguments, final row and node capacity, key uniqueness, and the
  existing owner/lifecycle restrictions before mutation. Stage owned strings
  first. Reuse slots vacated by the removal when needed. Failure leaves model,
  tree, focus, queue and output handles alone. The edit adds no retained
  transaction state. Scratch space is bounded by existing bridge capacities.
- Preserve surviving row and descendant handles and the model's latest
  measurements. If the anchor survives, keep its intra-row offset within
  scroll limits. If removed, use the immediate C splice rule. Keep following
  when already at the tail. Focus and clipping follow existing submission
  rules, and removed subtrees use normal resource and anchor cleanup.
- Commit one model splice and one tree update between steps. Queued events
  keep their original handles. Polling continues to discard stale origins,
  including origins in removed subtrees. Typed scroll observations describe
  the next submission.

## Alternatives and verification

Calling one-row factories in a loop can fail midway and can require extra
live slots or repeated viewport restoration. General tree transactions would
change mutation and ownership across unrelated components. A scoped factory
can share ordinary node initialization and subtree cleanup without changing
legacy edits or adding asynchronous dispatch.

Test survival and removal of the fractional anchor, reading and following
modes, full-capacity replacement, stale and nonlocal boundaries, allocation
failure after staging some rows, copied data, and queue compatibility. The
retained conversation loads one history page with this API. Immediate C and
foreign language builders keep their existing entry points.
