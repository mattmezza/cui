# Close nested retained surfaces with their owner

| Route | State and existing events | Timing and lifetime |
| --- | --- | --- |
| Retained Dialog, AlertDialog and Sheet | Each node holds its own open state, pending close, and trigger. Slots and descendant data live in the retained tree. Explicit and accepted dismissals queue ordinary Close, with the existing typed projections where available. | Dialog and AlertDialog finish on submission. Animated Sheet keeps its scope until exit finishes. The closing surface handles focus restoration. |
| Child pickers and anchored panels | A surface close already clears descendant popup models without user events. | Exit of an animated Sheet clears those models from the first exit frame. |
| Child Dialog, AlertDialog or Sheet | Their open models currently survive the ancestor's close. | Omission removes their geometry but allows the old modal to return on reopen. |

When a retained ancestor surface accepts a close, retire the open Dialog,
AlertDialog and Sheet descendants along with its other overlays. In an
animated Sheet this happens at the start of exit, including if exit later
reverses. Retain the authored subtree, control data, style, callbacks and
user-resized sheet dimension. Discard presentation state and unfinished
dismissals. Reopening an ancestor starts with its retired child surfaces
closed. The application can explicitly open a child again after the ancestor
is open. Scope teardown applies to the structural subtree. Standalone
surfaces, including a sibling with an omitted anchor, keep their existing
contracts.

The ancestor's Close uses its existing event shape, focus and timing. Child
Close or dismissal records are reserved for child interactions that completed
according to the existing contract. Ancestor teardown adds no child event and
leaves previously queued records available to poll. A descendant cannot take
focus during the ancestor's exit. Abandoned presentations leave the input
snapshot through the existing Core frame and focus lifecycle.

Keeping a hidden modal open would require the application to find and close
every nested owner in the correct order. Calling each ordinary close
would schedule independent animations and intermediate focus transfers
to triggers under a closing parent. Keep the existing ancestor-owned
teardown and extend it to nested retained surfaces. This requires no new
dispatch architecture, owners, public records or allocation.

First reproduce the stale model in the retained Dialog test. Cover composed
and legacy child models, animated Sheet exit, ordinary child-first Escape,
held and same-frame input, trigger restoration and preserved child values.
Update the retained C example and public guides. Existing language builders
that construct a retained Dialog or Sheet through this provider share these
lifecycle rules. No added binding method or immediate Root policy is part
of this slice.
