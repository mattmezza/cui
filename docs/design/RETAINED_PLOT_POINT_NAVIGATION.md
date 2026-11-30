# Retained Plot point navigation checkpoint

The configured retained Plot owns a numeric viewport and a copied point
array. Its optional pointer pick records use the last successful projection
and independent press and release evidence. The existing image is out of the
Tab order. Pointer activation and viewport motion are independent.

Add `cui_bridge_plot_set_point_navigation_v1` to opt a configured Plot with
points into one Tab stop. Navigation owns an inspection index, not a selection
or scroll target. Arrow keys move in source order, with Home and End going
to the first and last entries. The index clamps and Arrow repeats work. All
authored points are available, including points outside the currently visible
data rectangle. Point browsing never pans or changes the domains. Focus
departure or a size change preserves the index. Changed point data resets it
to the first point and requires a fresh presentation before handling input.
Reapplying identical points keeps the index and admission. A replaced viewport
configuration preserves the index but rearms admission after a successful step.

Enter, a matching Space sequence, and Core's targeted accessibility Activate
generate the existing typed Plot ACTIVATE with copied coordinates, the source
index and actual frame-local evidence. Unknown pointer type is used for
non-pointer sources. Plot emits one record per accepted activation, in the
same per-Plot event order as pointer picks. Keyboard or assistive input is
observational on activation. Arrows and Home/End consume only their admitted
navigation events, even at a bound. Plain navigation emits no records. After
queue exhaustion keep reducing navigation keys, as retained Chart does.
A change of input source never moves the inspection index implicitly.

Preserve pointer selection of the last successfully presented point when data
changes before the next step. Keyboard and accessibility activation wait until
the new data has been presented so they cannot invoke the newly indexed value
with old focus evidence. Omitted, disabled, inert, fully clipped or failed
presentations do not admit browsing. A successful frame with the new model
rearms. The app can still reject or interpret the resulting activation in its
own selection model without affecting input consumption.

Keep one image semantic with a current point description and opt-in focus and
Activate availability. While focused, draw a perimeter indicator, a readout
and a ring on the point when it is inside the data region. Use a short
outside-view description when a point cannot be plotted. Give small regions
the focus indicator and semantic description even if the readout cannot fit.
Pointer input does not move focus to this image. Existing unconfigured Plot
and foreign-language behavior stay passive.

Per-point Tab stops would change routing and make dense plots cumbersome.
Following viewport order could remove points from the keyboard path as scales
change. One read-only inspection index uses the same input and copied event
vocabulary as retained Chart. Reuse Chart's ordered navigation and source
admission; keep existing Chart behavior and tests. A full data table and
physical screen-reader verification remain separate.

Land this design first. Verify the mixed input FIFO, repeat/bounds handling,
offscreen readout and semantics, focus handoff, stale and omitted submission,
bounded queue, and the ordinary pointer and Chart paths. Extend the working C
example and generated API references.
