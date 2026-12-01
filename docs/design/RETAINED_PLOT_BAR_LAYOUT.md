# Grouped and stacked retained Plot bars

## Interaction and lifetime

| Surface | Owned state | Output and timing |
| --- | --- | --- |
| Keyed bar series | Copied marks, coordinates and visibility | Owner writes are silent. Render, hover and focus use the current bar geometry. |
| Pointer activation | Last successful rectangles and source coordinates | Both gesture endpoints match the same mark. The existing typed FIFO copies the source coordinates and keys. |
| Keyboard and accessibility | One source-order inspection cursor | Activation uses the inspected source point and existing input evidence. Grouping and stacking leave that identity intact. |

A bar layout is an optional copied viewport setting. Overlay keeps the existing
independent bars. Grouped divides the full band or fixed-width cluster into
slots in visible series order, with an optional fractional slot gap. Slots
follow the cross-axis direction and retain their positions at sparse
categories. Hidden and empty series take no slots. Split the unclipped band
before clipping. Vertical and horizontal series have independent layouts.

Stacked uses the Base signed cumulative stack reducer. Each source value is
a contribution to a shared starting baseline. Series with a missing cross
coordinate contribute zero. A series may supply one point per cross
coordinate. Equal coordinates, including categorical indices, share a stack.
Hiding a series recomputes stack endpoints. A negative contribution can return
across a previous segment. Existing later-mark hit priority applies to overlap.
On log scales an unmappable segment is skipped.

Arranged series of the same orientation share a thickness setting. Stacked
series also share a baseline. Hidden descriptors obey these rules so showing
one remains predictable. Keep pairwise key validation and the existing point
budget. Prepare candidate arrangements before replacing live state. Viewport
pan, zoom, reversal and resize project the same layout through the current
scales. No arrangement changes the domains.

Pass NULL to restore overlay. The setting persists across compatible
viewport and series replacements. Clearing the viewport also clears the
layout. It applies only to keyed bar series. Traditional single-list bars,
connected marks and dots keep their behavior.

Activation, tooltips and keyboard readouts retain the actual source values.
The current tooltip position and pressed target follow the arranged geometry.
There are no new event kinds, record layouts, callback lifetimes or
dispatch rules. The C authoring API and runnable example ship first.
The language builders currently expose their existing pixel Plot subset.

Overlaying manually offset source data would change the activated values.
Keeping separate geometry for the painter and event paths would let a pick
disagree with its mark. Use one projection path and the existing Base stack
math. Diverging stacks and explicit group membership can be added separately
if needed.
