# Retained MessageScroller notifications

The retained bridge queues a legacy scalar Change when the submitted offset
differs from the previous bridge value. It does not expose the following-tail
policy, including when the policy changes while the content fits and offset is
zero. Immediate C already observes offset and policy independently around one
submission. Bridge mutations can also occur between submissions and the old
Change already includes their final effect.

Offer a per-scroller opt-in capture setter and a getter for the last submitted
following policy. The getter starts at true, matching the initial model, and
never dispatches. Use `cui_bridge_get_value` for the existing scalar snapshot.
Both reads observe the last submitted state even after the owner navigates
between steps.

Use the existing wide collection poll to negotiate one copied Change payload
with the previous and final double offsets, previous and final following values,
and independent offset and tail flags. A submission changing both fields queues
one record. A tail-only change is typed-only. An offset change keeps its original
queue position and scalar projection for legacy or unnegotiated pollers. No
alteration to the public record size, queue allocation or compatibility masks.

Capture after one styled submission, including coalesced between-step edits
and in-submission input or layout. Initial baseline is offset zero and following
true. Animate-only changes are silent. Frame-zero maintenance can update the
baseline and existing legacy offset projection but produces no typed event.
Omitted scrollers do not submit or observe. Disabling capture leaves already
queued records intact. Queue capacity retains its existing prefix and Step
reports capacity while the resulting view remains applied. Copied records have
no pointer, source, event index, handler or retained userdata. Aggregate effects
do not establish reliable input evidence. Child events and policy remain
independent.

Separate typed records for offset and tail were considered. A combined record
preserves the single legacy offset entry, avoids doubling admission pressure,
and holds one coherent view. The existing 32-bit mask is full. A new queue or
wider V1 record is unnecessary because the collection poll already uses a
64-bit mask and the payload fits the frozen union. Foreign builders continue
using their old projections. The immediate callbacks retain their original
call-local and mutator rules.

Verify offset-only, tail-only and combined changes, including no duplicate
legacy observations. Check frozen ABI, polling capacity and copied lifetime,
animation and inert or omitted behavior, and queue capacity. Exercise a
conversation UI that displays the live-follow policy and returns to latest.
