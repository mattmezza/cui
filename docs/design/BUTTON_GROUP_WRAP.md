# ButtonGroup shells and wrapping

The existing Styled ButtonGroup owns its outer box and a single horizontal or
vertical join. Retained C shares segment properties and phase paint through the
same presenter, and hands a child Click followed by its applied group Change to
the existing FIFO. Immediate C owns selection and can accept each synchronous
request. Neither path currently splits a join across rows. The immediate outer
`cui_box` already styles the group independently of its segments.

Add an opt-in immediate C entry point using the existing surface workspace and
Draw V2 options. A positive nominal segment width makes a horizontal group flow
onto multiple rows. A positive width on a child takes precedence. Use the current
width of a definite non-clipping column, an explicit group box width or a group
max width. A box cap also applies to an inherited width. Padding comes out of the
budget. A segment wider than the inner width fits on its own row; a single
oversized segment follows the normal fixed-width Button clipping policy. If the
parent width is unresolved and there is no explicit group width/cap, use one row.
This deliberately does not guess widths inside sibling-dependent rows.

Join corners and shared borders within each visual row. `box.gap` sets only the
inter-row gap. Keep the shell as the original named group box, and use anonymous
rows for layout. Register the same semantic parent and child IDs in author order.
Compute row breaks without submitting or replaying content callbacks. Keep event
handling before child paint, legacy hit geometry, callback/result timing, and
selection ownership. Changing the width or paint has no event on its own.

Retained C gets a versioned copied shell record for an optional width cap,
wrap width, inter-row gap, padding, radius, solid fill, and border. Use the
existing named box-shadow API for drop and inset shadows on the group shell.
Width is resolved during composition in a definite column or taken from the
current viewport for a root group or the direct child of a root Column. For an
unresolved parent, use an explicit cap when wrapping is required. A vertical
join can have a decorated shell. Vertical and wrapped joins cannot be selected
together. NULL clears the shell configuration and leaves shadows independent.
Invalid changes preserve the previous record and allocation. Foreign builders
retain their existing per-segment and selection APIs.

An intrinsic-width packer would need to run arbitrary child layout callbacks
before knowing where to break or extend the general layout solver. A nominal
width plus child overrides provides a deterministic first-frame result without
changing the staged Base API or calling application callbacks twice. Reuse the
same Styled presenter from retained C and the WASM gallery. Verify that resize
changes rows and corners, preserves keyboard order, and keeps the same child
Click and group Change sequence. Cover prior single-row callers separately.
