# Replace a mounted composed Sheet in Styled Root

## Existing coverage

| Route | Owner and lifetime | Input and closure |
| --- | --- | --- |
| Root with a composed Sheet | Root keeps one borrowed V1 or V2 descriptor. The app owns the Surface, children, strings and userdata through reclamation. | Normal requests consult the decision callback during submission. A completed close has one synchronous observer and a readable result. Exit can span frames. The old registration occupies Root's slot until reclamation. |
| Root with a legacy Sheet | Root copies one entry and borrows its state and content. | The legacy open call closes a different legacy occupant using the ordinary Surface operation. The composed APIs preserve their separate admission rules. |
| Retained and standalone Sheet | The bridge or app owns the model. | They use the existing typed dismissal, event queue or immediate Surface contracts. Root-managed replacement extends Styled C only. |

The [frozen Root reference](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/root.rs#L295-L335) swaps the active builder and carries the original focus return handle across replacement. CUI also needs to retire previously routed input and complete an outgoing, possibly animated lifetime.

## Proposed contract

Add `cui_root_sheet_replace_composed_v2(root, ui, next)`. In a Root application-content callback, it replaces the previous completed frame's mounted composed Sheet with a closed V2 descriptor of a distinct Surface and ID. Both V1 and V2 registrations can be replaced. The new Sheet mounts through the ordinary facility pass of the same frame and may animate its entrance. Its subsequent close uses the original opener. If the outgoing Sheet owned focus and the successor is fully nonmodal, restore the eligible opener as part of the transfer. Otherwise the new keyboard trap and any independent Root dialogs use the normal scope reconciliation. Nested scopes emitted by the outgoing Sheet disappear with it. Root's independent dialog registrations retain their ownership.

Check the replacement descriptor and both scopes before mutation. The operation requires a live submitting frame before either Sheet has been submitted in it. It rejects a missing completed outgoing scope, a second replacement before the successor has rendered, a layout-only or inert branch, and attempts during another replacement close observer. Application code can record an intent between frames and apply it in the next Root content callback.

Discard undelivered events and held pointer, touch, virtual viewport and key state owned by the outgoing scope through the existing Core cancellation path. Clear outgoing focus and composition ownership. Keep unrelated input and already-delivered effects. The normal completed-frame input snapshot is still the evidence for this frame. The replacement supplies no synthetic pointer or keyboard event and consumes no input solely because the new panel covers it.

Replacement is an explicit application operation. It completes the outgoing Surface immediately with `CUI_SURFACE_CLOSED`, or with its already accepted exit result during an animation. It supersedes any undecided close request. Finish the outgoing state and install the new registration before calling the detached outgoing observer exactly once. The result remains available through `cui_surface_take_result` with its existing destructive-read semantics. Callbacks may update application state and queue later work. Keep both descriptors and their referenced storage live through the calling frame. The old close callback borrows its userdata for the synchronous call. It may inspect the finished state. Recursive Root composition, direct manipulation of the two transitioning Sheet lifetimes, or disposing Root during the observer is outside the callback contract. The context refuses destruction and frame completion while invoking this observer. Shutdown outside dispatch continues through the existing APIs.

## Alternatives and slices

Waiting for the outgoing animation delays a same-frame workspace switch and needs a pending descriptor. Treating the swap as a new ordinary open loses the opener; calling ordinary close immediately can leave an orphaned exit in Root's single slot. Retiring the old scope before input dispatch would require a separate host-side transaction. Applying within the established Root content phase reuses the already routed events, the existing capture cancellation and the current application/Sheet composition order. The existing public structs, legacy entry points and foreign builders keep their layout and behavior.

1. Connect the synchronous C handoff to existing scope and Surface operations. Verify invalid input leaves both descriptors intact, pending/accepted close handling, callback timing, held input and targeted accessibility reusing a child ID, opener inheritance, fresh focus, nonmodal behavior, geometry and the ordinary open/close APIs.
2. Demonstrate the application pattern in the C guide and expand gallery coverage where Root renders the same API. Distinguish Styled C from standalone and retained language authoring. Refresh source metadata and generated distributions.
