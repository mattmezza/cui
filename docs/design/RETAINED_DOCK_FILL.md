# Retained Dock fill sizing

The retained Dock passes positive visual dimensions into Styled Dock. An
unset axis uses the host extent minus root padding. In a workspace Row with
a Sidebar, fill sizing reserves room for the Sidebar before submitting the
Dock. Style callbacks, split ratios and hit geometry need a definite extent
at submission time.

Extend `cui_bridge_set_visual_size` for Dock. Each axis can independently be
positive for a fixed extent, zero for the legacy default, or `-1` to fill its
container. Keep the existing setter, view, model, event queue and layout
packet. Switching sizing modes invalidates a frame and queues no events.

Plan Dock width alongside other growing children in a definite Row. A fixed
Dock can contribute its width to the same plan. A definite Column supplies its
inner width. A Row supplies its inner height. A Column shares its remaining
height among growing Rows, Columns and Docks after accounting for fixed
siblings, padding and gaps. The retained layout pass carries known heights
through nested containers before submitting widgets on every step.

Axes with unresolved sizes use the same clipped allocation box. Submit the Dock in a
zero-flow child so its measured tabs and contents cannot enlarge the box.
Use the most recently measured allocation for unresolved axes. On the first
submission use a bounded seed from the host. A paint callback observes the
completed allocation and requests a follow-up if it differs. It cannot
submit nodes or dispatch events. Fully clipped controls leave the semantic
and focus snapshot. A measured zero extent suppresses actions and cancels
drag handling while keeping the Dock's model and zoom state. A fitting
parent with no other dimensions may allocate zero by design.

Visible widgets run their event reducer once per frame. A structural container
with zero assigned height omits its descendants. When allocation depends on an
intrinsic flow sibling, Dock uses the completed layout for that axis.

Verify first-frame Sidebar and Dock bounds, compact and expanded Sidebar
states, live width and height changes, zero extent, and a separate intrinsic
sibling that settles on a follow-up. Verify nested height sharing, split
geometry, pointer capture and the serialized model during a collapse and
reopen. The C API can author fill directly.
