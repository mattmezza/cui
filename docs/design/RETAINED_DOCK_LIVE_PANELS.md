# Retained Dock live panels checkpoint

| Path | State, notifications and lifetime |
| --- | --- |
| Base and Styled C | The caller owns the model, view and panel registry. The model inserts and removes stable keys, collapses empty splits and preserves surviving selections. Styled Dock calls panel render hooks while submitting the frame. Its optional observers report user changes after their model operations. |
| Retained C | The bridge owns the model, view and panel descriptors. Item handles select existing tabs, and the shared queue copies Selection Change. Programmatic activation enqueues the same legacy Change. The direct panel list and titles freeze at first submission to protect registry storage. |
| Language builders | The published builders support their existing Dock panel definitions and selection. Live panel authoring is C first. |
| WASM gallery | The existing Dock example uses the direct C model. The retained example runs through the C bridge. |

## Proposed contract

An idempotent C opt-in opens the direct Item collection to ordinary
`cui_bridge_node_create`, `cui_bridge_set_text` and
`cui_bridge_node_remove` between steps, including after first display.
Ordinary children supply panel contents. Panel identity stays tied to the
Item handle. New panels append to the group of the Dock's currently reported
active panel. The first panel in an empty Dock becomes active. Existing
panels keep their split structure, sizes and selection. Removing a panel
also removes its subtree, and the model collapses empty splits. If the active
panel is removed, prefer the surviving active panel in that group, then
the first surviving group in layout order. A previously focused removed tab
can return focus to an eligible surviving tab. Other focus follows Core
reconciliation. Disabled presentation leaves panel membership owner-controlled.

Owner-driven membership and title changes are silent. The existing pointer,
keyboard and explicit activation paths keep their current Change delivery.
Applications can connect ordinary Buttons to panel creation and removal after
step. Native tab close requests and persistence restore are separate contracts.
Trust the model operation before committing the retained tree mutation.
Preserve generation checks, capacity, old handles and outputs on rejection.
Use the same 64-panel model and rebuild its bounded descriptors for live
submission. Panel strings and controls remain owned by the retained tree.

Replacing the model on every change would lose active panes, sizes and
split identity. Keeping a permanently duplicated title cache would add
new lifetime synchronization. Reusing in-place model inserts and removes
and refreshing only the opt-in registry preserves existing frozen callers
and uses the current architecture.

Test default freeze, enabling an already rendered Dock, panel creation,
rename, movement and removal, selected/focused fallback, last-panel close,
stable split geometry, queued stale input, capacity and a runnable C
workspace with ordinary Open and Close actions.
