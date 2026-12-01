# Retained Plot categorical axes

The existing viewport owns two numeric scales, including their gesture
policy and reset domains. It also owns copied numeric ticks. Dots, grid,
hover and historical activation must agree about the data rectangle. The
immediate categorical helpers already define Band geometry and Point
positions. Their arbitrary integer keys stay available in immediate C.

Add a versioned per-axis setter on configured retained C Plot. A finite
whole number in a point is the zero-based category index on that axis.
This preserves the existing point setter, getters and activation record.
Each category's copied label and discrete position produce an axis tick.
Band uses the center of the base Band geometry and Point uses the base
Point positions. The numeric viewport maps those positions to pixels so
both axes retain pan, zoom, reversal and reset. The original points remain
available for source-order inspection, including points outside the current
view and points without a matching category.

A bounded optional allocation per axis owns the category list and the prior
numeric domains. Clearing a category axis restores those domains and the
original authored numeric ticks. Numeric viewport reconfiguration clears
categories while preserving numeric ticks and the existing interaction
options. Replacing categories requires a fresh presentation for input.
No configuration call queues an event. Invalid input or allocation failure
preserves the previous settings and input evidence.

An alternate numeric-label implementation would place Band and Point dots at
the same coordinates and leave their meaning to the caller. A separate retained
point payload for arbitrary category keys would require a parallel point store
and new queue decoding. Use indices within the existing doubles to preserve
exact values and compatible event decoding. Foreign builders continue to use
the pixel-coordinate presentation.
