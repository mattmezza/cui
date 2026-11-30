# Retained Plot authored axis tick checkpoint

Retained C Plot has linear and logarithmic viewports and automatic numeric
ticks. App code needs an axis that can show its existing dates, localized
numbers or category names while data points and events keep their numeric
coordinates. Immediate Plot already has Band and Point scale helpers.

Add `cui_bridge_plot_set_axis_ticks_v1` for either axis of a configured
viewport. Copy up to 64 strictly ascending finite values and their optional
UTF-8 labels. A NULL label uses the numeric formatter. An empty label draws a
grid line when enabled and omits text. A zero count restores automatic ticks
on that axis. Reject invalid input atomically. Bound labels to 128 bytes.

The scale projects these positions in data units each frame. Domain edges
are inclusive. Offscreen values stay configured and are offered again when
the domain returns. Reversed axes preserve the existing physical ordering,
label collision rules and common gutters. Labels and grid lines use the
same position. The descriptor survives viewport and axis presentation
changes, and clearing the viewport frees its owned labels.

An explicit data-space list makes labels usable for categories encoded as
numeric positions. This avoids calling app formatting code during
submission and keeps the same model for numeric coordinates, grid paint
and picking. Automatic retained Band and Point domains, callbacks for
formatting the automatic tick sequence and custom tooltip content remain
separate. The setting emits no events and leaves hit geometry and focus
alone.

Verify exact grid and label positions, copied ownership, independent X and
Y behavior, reversal, log scales, pan/zoom filtering, invalid replacements,
clear and bounds, and unchanged ordinary numeric axes. Add time labels to
the request activity example and refresh the generated references.
