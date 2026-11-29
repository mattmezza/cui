# Retained Command groups checkpoint

| Path | State, results and timing |
| --- | --- |
| Immediate C | The caller supplies entries, including Group headings and their item arrays. The Base model borrows descriptors until rebuild. Styled Command derives positional row IDs. Query, selection and confirmation callbacks run during submission. |
| Retained C | Command owns its editor, action descriptors, bounded row workspace and selected handle. Direct Items map to section zero. Typed and legacy polls share one FIFO. Query selection precedes the query notification. Pointer and keyboard confirmations use the action Item as origin. |
| WASM gallery | Immediate C already demonstrates grouped, full-width palettes, including groups that disappear when every action is filtered out. |
| Python, JavaScript, TypeScript, Go and Rust | Flat retained palettes and copied notifications are supported. Group creation and the fill-width option will be available in C first. |

## Proposed contract

Add an explicit group factory for a passive Item heading directly under
Command. It accepts ordinary Item actions as children. Keep direct actions
and their public APIs, and allow direct actions and groups in the same
palette. Reuse native Command headings, filtering and disabled navigation.
Empty groups hide. The group title is copied through existing Item text
authoring, with the key as fallback. Disabling a group disables its actions.
The total bound remains 64, counting each heading and action, with capacity
checked before changing the tree. Restrict groups to one level.

Once groups are enabled, use each action's retained ID for input and layout.
The active highlight follows the surviving action handle through topology
changes. Removing the selected action clears the old handle. The reducer
chooses its normal fallback on the next step. Adding the first group
withdraws old positional input targets on the next frame. Queued pointer
input targeting an old ID cannot activate a replacement at the same index.

Selection, query and confirmation use the existing copied payload and legacy
projection with actual action and owner handles. No heading gets its own
activation. Preserve original event ordering, timing and field lifetimes.
Group editing is owner-thread work between steps and sends no new event on
its own. Row bounds name actions and reflect the completed layout. Initial
or filtered-out rows can lack bounds. Headings use the existing visual Group
presentation. Native heading announcements and custom row composition are
separate acceptance work.

Allow width `-1` on the existing retained Command visual-size setter to fill
the parent through the native grow-width path. Zero and positive dimensions
retain their existing defaults and fixed-size behavior. Preserve width
validation for other component kinds.

## Implementation and checks

A dedicated factory keeps legacy direct Items and ignored child content
compatible. A resolver at the styled row submission seam keeps the immediate
ABI and positional legacy renderer stable. Freeze-on-first-frame, positional
activation across updates and a new notification queue were considered. Live
keyed actions use the existing input and notification lifetime rules.

Verify grouped and mixed palettes, keyboard and pointer input, disabled items
and headings, full-width row hit bounds, filtering, stable selection across
insertion or removal, stale handles, capacity and legacy flat events. Provide
a runnable C workspace. Use the private-display test wrapper.
