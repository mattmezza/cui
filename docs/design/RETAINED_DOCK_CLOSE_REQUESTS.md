# Retained Dock panel close checkpoint

| Path | Owner, timing and evidence |
| --- | --- |
| Styled C | The application owns panel descriptors and the model. The built-in close icon, focused Ctrl/Command+W shortcut and panel menu reduce to a structural operation after scene submission. An operation policy can veto it. A committed close updates the model and invokes the existing observer. A single structural action wins per submission. |
| Retained C | The bridge owns the model and the application owns the decision to remove an Item. The default Dock hides the menu and has no closable tabs. Live panels can already be removed between steps. Selection uses the existing copied Change queue. |
| Language builders and WASM gallery | Language builders use the current fixed panel API. The WASM gallery uses direct Styled Dock and its existing policy. |

Add a retained C setter for whether a live Item offers a Close icon and the
existing focused shortcut. An admitted built-in action enqueues a typed
Request for the Dock with the historical panel handle and accepted input
evidence. It keeps the panel and its subtree live. The application may ignore
it, keep a confirmation prompt open, or remove the current handle between
steps. No pending acceptance token or automatic replay is needed. Removal is
silent, with the same selection fallback and focus recovery as other live
panel removals. Focus recovery also covers a focused Close button belonging
to the removed panel.

Keep the existing Styled reducer, layout and ordering. A private variant
gives the bridge the winning single-close intent through a synchronous,
submission-borrowed callback after scene composition and before a model
mutation. The bridge copies the record into its existing bounded FIFO.
Render callbacks, policy timing, input consumption and legacy committed
close behavior stay as they are. Disabled, hidden and inert controls yield
no new requests. As with other typed-only requests, old polling views skip
the record, and a full queue reports capacity without closing the tab.

Return source and frame-local index only when the accepted input supplies
them. Preserve modifier bits and pointer type when available, and omit
pointer coordinates from this compact ABI record. Acceptance and input
consumption are independent. This path introduces no propagation or
platform-default control. No application callback runs in the bridge
submission path. Foreign wrappers and exposing the Styled bulk-close menu
in retained Docks remain separate work.

Verify pointer, keyboard and accessibility activation, repeat and disabled
suppression, one winning request per Dock submission, stale panel handles,
queue capacity, owner approval, focus after removal and legacy behavior.
