# Static Table proportional grid

The [pinned Table](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
combines authored widths with flexible cells whose basis and minimum depend
on span. Immediate C callers resolve their own widths. Retained C currently
reserves all minima, then distributes extra width by weight. It scales all
minima down when they do not fit. Both C routes submit real cell widths and
keep a shared column grid through every section and span.

Add a bounded, pure C grid resolver for proportional tracks. A zero grow
weight holds a column at its minimum when space permits. The other columns
divide the remaining width by weight, holding any constrained columns at
their minima before redistributing. For example, a fixed 80-pixel column
and flexible columns with minima 100 and 60 and weights 1 and 2 resolve to
80, 140 and 280 at width 500. When the minima exceed the viewport, choose
between fitting proportionally or keeping the minima for horizontal
overflow. A fixed grid can leave trailing space. Return the actual Table
width for layout or scrolling. Keep logical pixels, the existing checked
cell dimensions, bounded caller storage and transactional validation.

The retained setter copies the existing fixed-size descriptors with this
additional grid policy. The existing setter still chooses the current
minimum-plus-extra algorithm. Unspecified columns use the existing 1-pixel
minimum and equal weight. Validate preserved minima even for currently
dormant authored columns so valid later tree edits cannot exceed Table's
layout limit. The Table's authored visual width is the viewport constraint.
When minimum overflow is chosen, the actual Table can be wider. Put it in
an application-owned horizontal scroll viewport when the surrounding UI
must contain that overflow. Keep semantic names, indices, spans, child
events, row fills and column alignment. No setter queues events.

Adapting the generic responsive solver in place would change callers that
depend on distributing only the extra space. Giving each row an independent
flex context would let headings and body columns drift. Reuse Table's
existing common grid and add an explicit alternative policy. This covers
proportional and minimum-width tracks. Per-row refinements and full reference
layout and theme behavior still need their own evidence.

Test constrained-track redistribution, fixed-only grids, narrow fit and
overflow, fractional widths, output preservation on invalid arguments,
column limits, legacy geometry, retained resize, span semantics, and valid
dormant columns. Use the same resolver in the WASM gallery and exercised
retained C review queue. Language helper expansion follows the C work.

## Retained viewport

Retained Scrollable currently enables vertical scrolling only, although its
C presenter already implements both axes. Expose the existing axes through
an opt-in retained setter, with zero restoring vertical defaults. Continue
using the authored extent setter. Accept widths up to the Table content limit
with the horizontal axis enabled. Preserve the existing vertical range and
vertical CHANGE records. The host can queue horizontal wheel input through
the current pointer and scroll entry points. Axis changes do not emit events.

Test a 240-pixel retained Table inside a 180-pixel horizontal viewport,
including delivery of a horizontal wheel delta, stable cell identities and
reset to the original vertical policy.
