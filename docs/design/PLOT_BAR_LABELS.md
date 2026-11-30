# Plot bar value labels

The frozen Bar at 87d10ae5e1299d1be18670a37570c5402f952e34 calls
a label builder after each eligible datum's fill builder. The callback
receives a value-end anchor, can supply several labels, and chooses their
text, alignment and positions. Bars paint in data order, then labels paint
on top. Missing cross or value skips both callbacks; zero length is valid.
CUI already computes the anchor in `cui_plot_bar_layout`, with source
orientation, sign and baseline-equality rules.

## Additive C API

Keep `cui_plot_bar_options` and `cui_plot_bars` intact. Add
`cui_plot_bars_with_labels` with a typed label handler. It receives the input
sample and index, full relative geometry including the label anchor, and
alignment. The component supplies a callback-local scratch span. The handler
writes labels there and returns the number produced. Each label
uses the existing `cui_plot_label` type, so the application can use the
anchor, offset it or choose a different origin. The aggregate budget is
256 labels. String bytes must remain live until submission returns. Core
copies the text for rendering. Callback-local string storage is unsuitable.

The new labeled path validates all input geometry first, then collects
fill and label output in source order (fill then labels per eligible
sample). It measures the collected labels using the existing label
layout. On overflow or invalid labels it submits no nodes and returns a
status. Earlier callback side effects are outside this transaction.
Success paints all bars before labels. A layout-only ancestor gets the fixed
extent without running draw callbacks. Keep the old path's fill timing
and layout behavior. Each callback is synchronous during submission, may
update independent bookkeeping, and may not mutate borrowed inputs or
compose UI. There is no retained callback or allocation. Fixed scratch
storage is bounded by 4096 fills, 256 label descriptors and their layout.

This is a rendering callback. It is separate from activation, pointer
consumption and change events. This API has no hit or selection behavior.
The retained bindings keep their existing Plot presentation.

## Acceptance

The shared Weekly deployments C recipe paints visible value-end labels.
Native tests cover callback order, missing/degenerate data, anchor
positions, multiple labels per bar, invalid inputs and capacity, and
legacy fill behavior. Chromium verifies value label placement using
the actual WASM recipe at desktop and mobile widths. Native arbitrary
Background fills, automatic label collision avoidance, and per-datum
selection remain open.
