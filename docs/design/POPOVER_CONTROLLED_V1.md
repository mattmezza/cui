# Controlled Popover in immediate C

The [pinned Base Popover](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/popover.rs)
silently synchronizes a supplied open value. Trigger toggles and dismissals
apply a transition and announce it. The pinned Component forwards this policy.
Its animated dropdown helper is separate from the Popover component.

| Current C path | Ownership and dispatch |
| --- | --- |
| Trigger | An ordinary control owns activation and its event evidence. The app opens or requests close on its retained surface state. |
| Popover begin/update | The surface retains open and bounds. Escape, outside press, icon activation and deferred close use the existing synchronous decision hook. Only an accepted dismissal closes. |
| Completed close | Result persists until taken. The legacy callback runs after close and focus handling. The optional lifecycle adapter retains userdata, independent of the decision hook. |
| Retained bridge | The app opens explicitly or enables the routed secondary toggle. The existing queue reports completed close. |

Add a C controlled begin over either placement path. The app supplies the
desired open state and trigger with each submission. A differing owner value
synchronizes silently. On owner close restore focus only if it belonged to the
panel. Focus already on a background control stays there. A trigger remains an
ordinary control and its callback can update the app's open value directly.

Deliver typed dismissal requests synchronously at the existing decision point.
A handler returning true admits the close in this frame with existing focus
policy and result/callback ordering. Missing handler and false both keep the
panel open. The caller persists acceptance in its model, either in the handler
or from the frame result. Owner synchronization in the next call uses that
model. Retain the existing applied close observer and result. Require the
legacy decision hook fields empty in the new entry point to give each request
one decision. Keep original APIs, state layouts and legacy behavior.

The request copies the typed reason, proposed open value, result on acceptance
and available input. Recorded frame/index and source refer to the event already
routed by Core. A deferred programmatic request has no input identity.
Only copy raw pointer and keyboard fields available on the triggering event.
A close-button proposal is reduced before current icon submission, so it has
no accepted activation snapshot. Keep request approval separate from event
consumption and platform defaults. Inert and blocked input do not generate
requests. Accepted closes end the reduction. Vetoed input requests can appear
in order in the same frame. Pending deferred close remains one slot and keeps
its existing priority ahead of new input.

Borrow the decision record and user through this call only. The pointer-free
payload can be copied. The optional legacy completion handler keeps its
existing lifetime. Recursive submission, surface mutation or context destruction
from this policy or close callback are unsupported. The app can update its own
model during the callback. The frame result reports actual invocations and
accepted dismissal outcome, with no replay on result access.

An after-frame observer would miss veto and change focus timing. Replacing the
surface state with application storage would break existing callers. This
opt-in facade uses the existing reducer and current event route. Keep the
retained bridge and language bindings on their present contract for now.
Add deterministic headless input, focus, veto, ordering, invalid preflight and
legacy tests. Include runnable gallery C demonstrating approval and owner
synchronization. Full animation and broader platform evidence are separate.
