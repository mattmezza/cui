# Escape in a selectable TextView inside a surface

## Coverage at the checkpoint

| Entry point | Ownership and timing | Problem |
| --- | --- | --- |
| Styled `cui_text_view` and `cui_text_view_with_link_events` | The caller owns the selection and workspace. A focused document collapses its selection synchronously during submission and consumes that key. Link callbacks and their borrowed evidence use the existing link action path. | The structural scope owns Escape even with a collapsed selection or focus on an inner link or action. |
| Optional shared selection | The application owns the manager and registered member storage. Its update reduces input once before painting members and can clear an active selection spanning multiple documents. | The document scope needs to preserve the active manager's turn to handle Escape. Empty shared views need a route to the surface through a passing application scope. |
| Retained C TextView | The bridge owns document and selection storage and queues its existing Change when a submission changes the selection endpoints. | It uses the same Styled scope and can block its composed Dialog or Sheet. |
| Composed surfaces | The parent reduces Escape before child submission, with a single target per event selected from the completed frame's scopes. Resolved dismissal and trigger restoration use existing state, policy and evidence. | A parent cannot recover an event that was routed to a child scope and went unhandled. |

## Intended behavior

Keep the TextView scope for pointer selection, focus ancestry and descendant
actions. Record a private Escape policy before ending the scope. An enabled,
selectable TextView with a nonempty selection owns Escape only if the document
itself has focus at routing time. A nonempty shared selection can also claim
Escape when its owning document has focus. A collapsed selection or a focused
child link or action leaves the enclosing surface free to handle Escape. An
application scope grouping shared views can explicitly pass Escape with the
existing focus scope options.

Store the policy in the completed-frame scope snapshot and resolve it against
focus during existing event routing. Two keys routed while the completed frame
shows a selection keep that owner. The first can clear it, and the second is
never redispatched to the parent. Once the cleared state has been submitted, a
fresh Escape can dismiss the surface. A selection first made during submission
does not retarget an earlier routing decision in that input batch.

Preserve per-view and shared selection storage, the existing consumption point,
the parent's dismissal policy, evidence and queue order. No public structure,
callback, userdata lifetime or payload changes. Existing language builders that
submit the same retained TextView inherit routing from the rebuilt C provider.
No new binding API or independent language coverage is proposed.

## Alternatives

Always passing Escape would let the parent's begin phase dismiss a selected
document before it can clear its selection. Keeping the unconditional owner leaves
the surface stuck after the selection is gone. Replaying unhandled Escape would
require new dispatch and could change surface callbacks or input order. Using the
existing scope snapshot keeps this change local and preserves the routing model.

## Slices and acceptance

Commit this checkpoint before production source changes. Then add headless tests
for empty and selected retained documents, repeated keys in one frame, keyboard
close evidence, focus restoration, and focus on a descendant link while document
selection remains. Exercise the existing Base, standalone and shared selection
regressions. Update consumer guidance and generated distributions in the same fix.
