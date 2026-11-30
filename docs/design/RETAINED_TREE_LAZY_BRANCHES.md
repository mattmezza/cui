# Retained Tree lazy branches

The retained Tree uses flat Item handles in preorder. Item step status stores
depth, checked stores expansion, and Tree selection and keyboard focus use
stable IDs. Changing the order currently requires removing and recreating
Items. This loses handles and can discard focus and selection. Immediate Tree
already has explicit unloaded and loading states.

| Surface | Existing contract | Additive contract |
| --- | --- | --- |
| Item order | Generic creation appends an Item to the flat Tree. | Append a logical child using its parent Item handle. Insert after that parent's last descendant and derive depth from the parent. Existing IDs and handles survive. |
| Branch state | The model infers branches from authored descendants. | An Item defaults to Auto and can opt into Unloaded or Loading before children exist. An expanded Loading folder is busy and uses the default loading label. |
| Updates and events | The bridge owns authored data. Step queues net selection and expansion. | The setters and insertion run between steps and queue no events. Opening an unloaded folder queues the same typed Item expansion as opening an authored folder. Apps apply completions on the UI thread. |
| Scope and lifetime | The owner thread authors up to 64 Items per Tree. Depth ranges from 0 to 63. | The same limits and key uniqueness apply. The bridge owns its scalar state and copied keys. No request data or background work is retained by CUI. |

Add a versioned Tree-specific insertion function and a versioned Item branch
state setter. Extend the retained renderer to use its existing bounded model
with one owned parallel branch-state array. Both public calls keep existing
ABI layouts and legacy creation semantics. An insertion that fails leaves the
tree and the output handle unchanged.

An arbitrary sibling insertion API would require applications to track depth
and locate the correct insertion point. Nested retained Item nodes would
require changing or translating today's flat authored model and its removal
rules. Logical-child insertion reuses the internal create-before support
and lets the caller use the expansion event's Item handle. It preserves the
existing generic removal contract, which removes one flat Item. Removing a
logical subtree remains an application operation, deepest descendants first.

## Qualification

Check pointer, keyboard, and accessibility expansion against the legacy
notification queue. Check pending, loaded, empty, and collapsed states,
stable focus and selection, independent sibling ancestry, invalid handles,
duplicate keys, and bounded capacity. Include a compilable application
example for the expansion-to-completion flow. Immediate C and the WASM
gallery keep their existing model-based API. Python, JavaScript, TypeScript,
Go and Rust retain their authored Item APIs. The new calls are available on
the retained C bridge.
