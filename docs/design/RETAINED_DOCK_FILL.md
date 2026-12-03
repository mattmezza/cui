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

Plan Dock width alongside other growing children in a definite Row. A fixed
Dock can contribute its width to the same plan. A definite Column supplies its
inner width. The Row supplies its inner height, and the Column supplies the
remaining height when its other flow children have known fixed extents. This
applies to ordinary nested containers and to the root viewport. Recompute
allocations before submitting the Dock on every step.

Axes with unresolved sizes use the same clipped allocation box. Submit the Dock in a
zero-flow child so its measured tabs and contents cannot enlarge the box.
Use the most recently measured allocation for unresolved axes. On the first
submission use a bounded seed from the host. A paint callback observes the
completed allocation and requests a follow-up if it differs. It cannot
submit nodes or dispatch events. Fully clipped controls leave the semantic
and focus snapshot. A measured zero extent suppresses actions and cancels
drag handling while keeping the Dock's model and zoom state. A fitting
parent with no other dimensions may allocate zero by design.

The fallback preserves one submission of each widget per frame, including its
event reducer. Analytic height allocation covers a definite Row's cross axis
and a definite Column's fixed-sibling cases. Other height allocations use the
same completed layout as other Core consumers.

Verify first-frame Sidebar and Dock bounds, compact and expanded Sidebar
states, live width and height changes, zero extent, and a separate intrinsic
sibling that settles on a follow-up. Verify split geometry and selected tabs
while resizing and confirm that sizing generates no queue records. Update the
runnable workspace and preserve existing fixed/zero behavior. The C API can
author fill directly. Existing foreign wrapper contracts keep their present
capability and layout guarantees.
