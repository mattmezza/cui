# Tree lazy branches

Checkpoint at `5a0b83dd`. The frozen Tree inventory includes dynamic and lazy
loading. The model currently infers a branch from at least one submitted
descendant. Apps can replace a preorder snapshot, but an unloaded folder has
no expand control unless the app adds a placeholder child. That child occupies
a model index and appears in the semantic hierarchy.

| Surface | Existing behavior | Additive behavior |
| --- | --- | --- |
| Model | Create owns two fixed-capacity banks. Rebuild borrows the nodes and expansion flags. | Accept an optional parallel branch-state array. `AUTO` uses descendants, `UNLOADED` and `LOADING` keep the expand control available before the first child. A successful rebuild borrows the array along with the nodes. |
| Input | Enabled branch controls, Right and Left apply expansion and emit the existing typed change. | Unloaded and loading folders follow those same rules. An expanded folder with no children leaves keyboard focus in place on Right. Closing during a load remains available. |
| Presentation | Styled Tree draws branch state and label. Core publishes row hierarchy and expansion. | Publish an expanded loading row as busy. Styled default rows show loading feedback. Custom passive content can inspect branch state through the model accessor. |
| Async data | The caller owns loaded data, stable keys and scheduling. | A handler can record a folder key for work after the frame. The owner can schedule, cancel or reject stale results. Apply the successful model rebuild on the UI thread between frames. |

The new rebuild shares validation and bank swapping with the original. Errors
leave the previous mapping and borrowed arrays in use. `cui_tree_set_expanded`
keeps the current branch metadata. A successful legacy rebuild returns to
inferred branch status. No per-node allocation, event kind, handler lifetime
or ABI changes to existing public structs are needed. Avoid mutating the
model from an observer. Programmatic expansion remains silent.

A dummy child would affect navigation and accessibility. Adding a field to
`cui_tree_node` would change existing binary layouts and positional initializers.
A CUI-owned loader would impose filesystem, task and cancellation policy.
The parallel array adds model state without any of those dependencies.

## Delivery and verification

Immediate Base and Styled C share the model. The WASM file explorer publishes
its local fixture on a host deadline after opening docs. Collapsing before the
deadline cancels that pending fixture. Once loaded, reopening uses the same
stable children. Chromium verifies the busy state and stable branch focus.
Native headless tests cover transactional rebuild, enabled and disabled
branches, repeated Right, keyboard and targeted expansion, loaded and empty
results, and legacy rebuilds. Real data loading stays application-owned.

Retained C and language builders keep the existing authored Item hierarchy and
net expansion events. Retained lazy loading needs insertion in preorder or an
equivalent subtree update API that preserves Item handles. It is a separate
slice. Filter projection and multiple selected keys are separate parity gaps.
