# Stacked bar composition

The pinned Plot guide builds a stacked bar chart from a Band scale, a
numeric value scale, natural-order Stack output, and Bar marks. CUI has
each primitive. Joining them currently requires projecting every
baseline and value end at each category in application code.

Add `cui_plot_project_stack_series` to Base. It maps one row of
`cui_plot_stack` output into the existing bar sample type, declared
in Base so the projection works without the styled renderer. Existing
includes still expose that type. The caller supplies one cell per
distinct Band key in first-occurrence order. Cross positions are
Band starts. Both value endpoints use the supplied numeric scale,
including reversals, extrapolation and clamping. Zero-length and
signed segments retain their positions. Reserved empty bands add
no samples. The existing Band geometry remains the authority for
bar width.

Validate both scales, inputs and numeric projections before writing.
NULL with zero capacity queries the required count. Invalid or
overflowing input leaves output and required count untouched.
Capacity reports the needed count without writing output. Input and
output are disjoint. There are no allocations, callbacks, state
ownership changes, or changes to the Stack algorithm.

Extend the shared Weekly deployments recipe with a two-series view.
The gallery keeps the existing single-series and numeric navigation
examples. Stack Staging under Production in a shared Band and Linear
frame, show the totals at the value ends, and identify both series
with a responsive legend and an accessible data summary. Series
names, colors, and any interaction remain application-owned. This
example provides a complete composition of the frozen documented
workflow. A retained multi-series chart or legend manager, per-mark
focus, and independent signed stacks remain separate.

Native tests cover reversed scales, zero/missing and signed cells,
invalid rows, and transactional capacity. Chromium verifies the
stacked marks share edges, totals and swatches at desktop and mobile
widths, the accessible breakdown, and the existing Plot examples.
