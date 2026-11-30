# ColorPicker palette keyboard navigation

The palette popup exposes each swatch as a radio and gives it a Tab stop.
Opening focuses the hex editor. Swatch activation and valid hex submission
are terminal operations. Escape and outside press take precedence. The
reducer accepts a swatch only when Core accepted its activation in the
current submission. Keyboard users can traverse a long palette with Tab,
but arrows do not move through the grid and scroll clipping can hide focus.
Exact duplicate chips also all report checked for one committed color.

Use the resolved column count for left and right within a row, up and down
in the same column, and Home and End for the palette endpoints. Keep the
existing Tab stops. Only consume uncaptured plain navigation directed to a
swatch. Leave the hex draft, hover preview, HSLA sliders and committed
color unchanged on focus moves. Reveal newly focused swatches in a short
popup without overriding a stationary focus during ordinary scrolling.
Choose the first exact match for checked paint and semantics. Every
duplicate remains activatable and can report its own index on commit.

Reduce navigation and swatch activation together in input order. Several
keys addressed to the same swatch can advance from the locally updated
cursor. Enter can confirm that cursor in the same batch. Space confirms
the swatch that held it when pressed, provided focus has not moved since.
Keep the original accepted Core activation snapshot. When keyboard
navigation selects a different swatch, report its ID as the commit
recipient and the chosen palette index, with the original activation
target and key geometry in the nested snapshot. Tab, pointer press or
explicit accessibility focus ends a pending navigation chain. These
rules use existing dispatch and admission rather than synthesizing a
new activation or redirecting pointer/accessibility actions.

Reuse the current popup layout, state and observers. Keep the legacy
entry points and trace timing. The retained C popup inherits the
keyboard and paint behavior from the same reducer. Language builders
still expose the inline picker. The gallery demonstrates the real
palette keyboard path. Browser screen sampling remains a host action.

Verify wide and narrow grids, a partial final row, a clipped popup,
batched movement and confirmation, cancellation/rejection behavior,
raw event evidence, duplicate chips and the legacy pointer/accessibility
and hex paths. Include headless Chromium keyboard and mobile checks.
