# Select in a retained DataTable cell layout

The dedicated keyed Select remains a full-width, cell-fitted editor. A live
keyed Row can also contain one or more ordinary Select controls, including
inside a Row or Column. Each Select owns its option Items, copied selection
notices, trigger and popup. The cell retains its matrix label and address.
Selecting an option leaves the table selection unchanged. Ordinary typed
notifications, size, scrollbar style and both named shadows remain available.
Language builders keep their existing coverage.

Use the same retained Select reducer and portal as an ordinary Select. Its
trigger takes the ordinary intrinsic size; the detached popup can paint and
receive input beyond the table viewport. Only keyed body cell layouts gain
this child kind. Options must be leaf Items. Static Table cells and summary
footers still use their current allowed child kinds.

When the table reducer moves a cell within its pane, intersect its current
visible padded region with the last published trigger geometry relative to
that cell. Exclude a trigger translated fully out of the pane before reducing
its input or any option's input. Keep inert trigger paint in the composition
so sibling layout is preserved. Ordinary input uses the last completed
layout, including after unrelated changes to child geometry. Validate the
actual trigger and portal at layout completion. An omitted, disabled or
fully clipped trigger cannot keep its popup open; the value stays stored.
Follow the dedicated Select's scheduled placement update when its anchor
moves. Reappearance starts closed and does not restore focus to an omitted
trigger.

Reusing the dedicated control's fixed cell size would assign the same space
to every sibling. Drawing the popup in the cell would clip its options and
change keyboard and pointer behavior. Reuse the existing layout, reducer
and frame-correction mechanisms without a second dispatch pass.

Verify a real on-screen-shaped headless editor with sibling content, portal
hits outside the table, typed selection and stable addresses, access actions,
same-frame partial pane clipping and stale option input, and input after
reveal. Preserve the tests for the dedicated control and other live layouts.
