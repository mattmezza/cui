# Retained Plot bars

Retained C Plot owns one copied point list and an optional viewport. The
viewport currently paints dots between its grid and axes. Pointer activation
uses the last successful paint and commits through the existing typed queue.
Current-frame mouse and pen hover and source-order keyboard browsing use the
same numeric and categorical scales. The legacy pixel-coordinate Plot is
independent of the viewport.

Add copied bar presentation to the existing viewport. The X coordinate is
the band center and Y is the value for vertical bars. Horizontal bars use Y
as the center and X as the value. The value axis uses a numeric baseline.
The cross axis can be numeric, Band or Point. Default thickness follows the
actual Band width when present and uses logical pixels otherwise. Explicit
thickness is in logical pixels. Painting uses the existing projected bar
geometry and viewport clip. Reversed axes and partially visible bars use
the same projection as the tick labels.

Bar activation uses the painted rectangle and preserves the source index and
unprojected coordinates. Both press and release must hit the same mark. Later
painted bars win overlap. The existing positive radius settings enable input
and hover. Bars use their rectangles in both cases. Keyboard and accessibility
activation continue to browse source order and use the same event payload.
Switching marks uses the previous successful pick geometry until the next
paint. Changes to the viewport or category scales retain their existing input
invalidation rules. Setters report no interaction records.

This adds a presentation descriptor and setter. The point setter, event
payload and provider ABI remain compatible. The foreign builders keep the
pixel-coordinate subset. The immediate C bar API owns authoring for multiple
series, stacking and custom per-bar rendering. A later retained extension can
introduce series identity and multiple mark groups after verifying their
ownership and payload rules. The retained bar configuration requires a
numeric value axis and a positive baseline on logarithmic axes.
