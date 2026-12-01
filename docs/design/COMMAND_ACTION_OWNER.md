# Command action owner lifetime

The [pinned confirmation path](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L565-L584)
snapshots the item and confirmation, dispatches the action, and defers the
confirmation with the original window. The [pinned Command guide](https://gpui-kit.com/versions/v0.7.1/component/command/#callbacks-and-actions)
specifies that closing the window in the action prevents delivery. Disabled
items neither dispatch nor confirm. An enabled item without an action can
still confirm. The host resolves shortcut scope and runs application actions.

| Current path | Owner and timing | Outcome on retirement |
| --- | --- | --- |
| Immediate Base and Styled C | Caller owns rows, state and callback storage. Item action or V1 hosted dispatch precedes captured confirmation and the typed observer. All run synchronously. | Caller must keep resources live. Confirmation delivers even when the owner signals a close. |
| Retained C | The bridge owns and copies an Item binding and action ID. The app reads typed activation after the step and dispatches outside the UI stack. | The app can validate an owner generation in its consumer. The queue retains its captured history. |
| Python, JavaScript, TypeScript, Go and Rust | Language builders use existing retained queues and own their handler adapters. | No immediate C lifecycle guard or typed host registration is exposed. |

Add a versioned immediate host with the unchanged V1 identity, dispatch and
binding fields grouped under `actions`, plus one optional read-only
`owner_is_current` predicate using the same stable userdata. Call it for an
eligible confirmation before the selected action can run. When it returns
false, skip dispatch and confirmation. If the owner was current, dispatch
the explicit item action or the identified host action and recheck before
confirmation delivery. An enabled item with no action needs only the initial
check. Lookup is live and an unregistered Action can resolve to zero while
its row stays confirmable.

Take the legacy confirmation and event snapshot at the existing boundary.
Admit the existing confirmation and typed observer as a pair after the
post-action check. They retain their order and the typed observer can report
the delivered confirmation even if the legacy confirmation requests a close.
The guard concerns confirmed actions. Selection, query, cancel, input
consumption and keyed focus keep their own rules. A stale owner represents a
logical retirement. The host can mark a generation closed or request a close,
and must keep the callback data, CUI context, editor, state and borrowed
resources alive through the call. Projected UI changes and physical teardown
belong outside the protected call. Owner and action identities can have
separate generations. A re-opened window must use a new owner token.

The Base result distinguishes a confirmation refused before dispatch from a
confirmation accepted and then retired. The former returns false for
`control`. The latter returns true because the action ran. The Styled
`control` field still reports submission. The `activation_count` covers
delivered typed activation observers and never counts a suppressed result.
The dispatch record contains the original copied input evidence. No allocation,
host task queue, physical window API or new input dispatcher is needed.

Extending the V1 struct would silently change its ABI. Moving callbacks out
of submission would change observable timing and the lifetime of borrowed
objects. A global action registry would require ownership and dispatch choices
that belong to the app. A new V2 presenter and Base confirm entry point keep
the opt-in local to the same synchronous boundary and leave V1 callers and the
retained queues compatible.

First commit this contract. Then verify the immediate V2 paths alongside the
existing V1 fixtures. Exercise copied pointer, keyboard, accessibility and
programmatic evidence, a disabled or removed target, multiple inputs after an
owner retires, and a fresh owner generation. In the WASM example, make a Dialog
action retire its session and close after palette submission returns. The test
must observe the action once and no stale confirmation. Update the public
headers, examples, source metadata, skill and roadmap. Arbitrary host action
registration, deferred callbacks and full Command layout coverage are separate.
