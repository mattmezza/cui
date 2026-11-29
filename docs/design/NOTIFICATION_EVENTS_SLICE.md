# Notification event slices

## Existing contract

| Operation | State owner and result | Dispatch and lifetime |
| --- | --- | --- |
| Push or replace | The caller owns the bounded entry workspace and registry. Booleans report accepted pushes. Host send can reject before insertion. | Descriptors are copied with borrowed strings and userdata. Replacement restarts the entry without a close callback for the displaced record. |
| Explicit dismiss, dismiss type and clear | In-app entries start exit. The separate system registry may retract. Booleans and counts report the original operation. | Host retract runs synchronously after registry compaction. A request can return before any in-app removal. |
| Advance | One pass updates phases, one removes finished entries, and one computes the next deadline. The advance result summarizes work in that call. | The legacy `on_close(user, id)` runs after compaction for each removal. It can inspect the compacted manager. The pure advance loop then sees existing supported app mutations. |
| Styled Notification and Root | Styled handles in-app input and drives the same model clock. Root calls Styled after application and overlay content. | Card click dismisses then calls the legacy click hook. Standard action calls the legacy hook and leaves dismissal to the app. Completed close comes from the model advance. Root preserves the notification wake result. |
| System response | System registration and retraction belong to the app's host. An in-app path can also exist. | Host activation, retraction and legacy click are synchronous. Native input provenance and a system close acknowledgement are absent. |
| Retained C bridge and language builders | The bridge owns its manager and offers the existing queued Close and child events. | The models and queue lifetimes remain unchanged. These new direct C callbacks are omitted. |

## First slice: completed in-app close

Expose a pointer-free `cui_notification_close_event` with shared
`LIFECYCLE` metadata, the exact logical ID and cause `EXPLICIT` or
`TIMEOUT`. The cause comes from the entry's existing `explicit_close` bit.
It describes how exit began. The completed event carries no claimed gesture,
originating input index or activation timestamp. Its target is the stack's ID.
Pure Base updates accept a caller-supplied target. Styled uses its stack ID
and includes the completion frame when available. Root uses its existing
derived stack ID.

Deliver the record at the removal point immediately after the legacy close
hook, before processing the next entry. Copy the ID and cause before invoking
legacy code. The handler and userdata are borrowed for the one operation.
The event is valid during the callback and can be copied by assignment.
Users must keep callback code and userdata live through dispatch. The existing
model/descriptor lifetimes still apply, including a separate system
registration that survives in-app timeout.

An observed update can finish several entries in removal order even if they
are invisible. A zero owner suppresses observation and leaves ordinary clock
updates intact. A blank handler selects the existing behavior. The Styled
observer requires ordinary frame submission. Inert or layout-only ancestry can
still advance existing timers. A clock completion there has no frame evidence.
Leaving out the update or renderer does not retain a handler or produce a
callback. Time is applied next time the application advances the manager.

Use the existing entry storage, settings and result layouts. Leave push,
dismiss and command policy unchanged. Do not add an event when a card is merely
marked for exit, replaced, or when a system-only registration is retracted.
Inputs, their consumption and platform defaults retain their independent
ownership. Reading the result does not run any callbacks. Use one path for a
given side effect. Ending the frame, destroying the context, reentering the
same manager advance, or freeing active storage during a callback is unsupported.
During Styled/Root callbacks, queue structural changes until after frame end to
preserve tracked bounds. Pure Base legacy callbacks retain their current
behavior when they push a replacement after compaction.

A per-entry retained handler would change public layouts and extend userdata
lifetimes. Polling the before/after arrays misses removals followed by same-ID
replacement and changes dispatch timing. Implement an opt-in handler in the
existing advance reducer and forward it through Styled and Root. No extra
storage, intake path, or dispatch queue is required.

Verify old and new callback order, duplicate and batch behavior, replacement
inside a pure legacy callback, explicit/timeout distinctions, paused clocks,
system-only exclusion, caller-owned copy, omission, inert clock completion,
Root scheduling and error handling. Test that the gallery reports completed
close only after exit, including a real accessible Close control.

## Separate activation follow-up

Audit card-body activation and the built-in action/Close controls under the
existing input routing. Add copied admitted activation metadata at the
actual legacy dispatch sites only after deciding how to preserve each site's
existing coalescing. Keep origin-free clock completion separate. Custom child
controls continue to own their events. OS request transport and native response
metadata need a separate host contract.
