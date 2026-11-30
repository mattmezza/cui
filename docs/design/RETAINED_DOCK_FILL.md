# Retained Dock fill sizing

The retained Dock passes positive visual dimensions into Styled Dock, or uses
the host width and height minus 32 logical pixels for unset axes. A Dock
cannot use that fallback alongside a Sidebar because the two widths add up
to more than the Row's allocation. The native workspace example uses a fixed
580-by-344 Dock. Style callbacks, split ratios and hit geometry need a definite
extent when the view is submitted.

Extend `cui_bridge_set_visual_size` for Dock. Each axis can independently be
positive for a fixed extent, zero for the legacy default, or `-1` to fill its
container. Keep the existing setter, view, model, event queue and layout
packet. Switching sizing modes invalidates a frame and queues no events.

Under the root Row or Column, resolve fill immediately if all other direct
children are fixed Docks or retained Sidebars, including the compact Sidebar.
Reserve sibling extents and layout gaps. The direction of submission must
not affect allocation. A lone Dock also resolves immediately. Recompute these
extents from the live logical viewport on every step. This covers the app
shell and divider layout without a second composition pass.

Other bounded containers use a clipped allocation box. Submit the Dock in a
zero-flow child so its measured tabs and contents cannot enlarge the box.
Use the most recently measured allocation for unresolved axes. On the first
submission use a bounded seed from the host. A paint callback observes the
completed allocation and requests a follow-up if it differs. It cannot
submit nodes or dispatch events. Fully clipped controls leave the semantic
and focus snapshot. A measured zero extent suppresses actions and cancels
drag handling while keeping the Dock's model and zoom state. A fitting
parent with no other dimensions may allocate zero by design.

Keeping all sizes fixed would preserve layout overflow. Replaying widget
submission after layout would run ordinary controls and their reducers twice.
Using only prior geometry would give the Sidebar workspace a wrong first
frame and make resize lag by a frame in the common known case. Explicit
arithmetic is limited to declared fixed-sibling cases. The fallback uses the
same completed layout as other Core consumers.

Verify first-frame Sidebar and Dock bounds, compact and expanded Sidebar
states, live width and height changes, zero extent, and a separate intrinsic
sibling that settles on a follow-up. Verify split geometry and selected tabs
while resizing and confirm that sizing generates no queue records. Update the
runnable workspace and preserve existing fixed/zero behavior. The C API can
author fill directly. Existing foreign wrapper contracts keep their present
capability and layout guarantees.
