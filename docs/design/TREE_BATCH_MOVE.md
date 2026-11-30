# Retained Tree batch move checkpoint

| Path | Ownership and dispatch | Compatibility |
| --- | --- | --- |
| Immediate C Tree | The application owns the hierarchy and selection set. A typed drop names the captured row and invokes the borrowed handler synchronously. | The owner can consult its selection and apply a move after the frame. The request payload and selection reducer stay the same. |
| Retained C Tree | The bridge owns Item topology and Tree-local selection. Drops queue one typed proposal per release. `cui_bridge_tree_item_move_v1` edits one subtree within its current Tree between steps. | The single-Item function keeps its existing valid destinations, return codes, and synchronous silent mutation. History stays readable and identifies the original Tree. |
| Python, JavaScript, TypeScript, Go and Rust | The current builders cover authored Tree Items and supported selection events. | The new operation is retained C only. |

Add `cui_bridge_tree_items_move_v1` for one or more Item handles from a single
source Tree. Accept an Item anchor or a Tree root in the same app. Use the
existing Before, After and Into vocabulary. Validate all handles and both
authored hierarchies before modifying either Tree. Reject duplicate handles
and anchors inside any moved subtree. If both a node and its descendant are
requested, include the descendant once through the ancestor. Preserve original
preorder and relative depths; the order of the input array has no effect.
Preflight the existing 64-Item and depth limits. Use bounded stack staging
and leave both Trees unchanged on error.

The mutation runs between steps on the owner thread and emits no interaction
records. Item handles, passive children and expansion flags survive.
Within one Tree, selection stays intact. When transferring, remove all moved
members from the source selection, including descendants. Leave destination
selection unchanged. The caller can set a destination selection separately
according to its existing single or multiple mode. The source's pending
Reveal for any moved Item is discarded. Queued records keep their historical
owner. No gesture or change payload gains implicit batch or cross-Tree intent.

Repeated single moves leave intermediate state on failure and make placement
order-dependent. Adding a vector to the drop event would impose a selection
policy and change queue contracts. This operation reuses one transactional
planner for the existing single move and the new batch move. A separate
cross-Tree pointer drop protocol requires a destination admission contract.
Exercise the operation from an app-owned accessible button as well as
headless tests for selection and subtree preservation, ordering, rollback and
existing single-move behavior.
