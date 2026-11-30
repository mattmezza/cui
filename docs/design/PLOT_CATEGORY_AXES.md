# Plot category axes

The frozen Plot module at 87d10ae5e1299d1be18670a37570c5402f952e34
exports Linear, Band, Point and Ordinal scales. CUI already implements all
four plus a logarithmic scale. CUI can paint caller-authored axis labels and
generate numeric ones. A caller using a categorical scale currently has to
pair the strings with projected coordinates and account for bar width.

## Contract

Add two typed helpers in `cui_plot_view.h`. The caller supplies one string
per domain slot and storage for the resulting `cui_plot_axis_text` values.
Band uses first-occurrence domain order and centers each label on the
painted band, including when a maximum width narrows the bar. Reserved
bands have no label. Point uses positional order, preserves duplicates and
follows range direction. Text stays borrowed. Output defaults match numeric
axes and can be edited before submission. The existing label limit and
coordinate limits apply. Size queries report required capacity, and failure
leaves the output array intact.

Explicit strings preserve application localization and avoid callbacks or
label ownership in Base geometry. Ordinal values have no positional mapping.
The existing direct axis API remains available for sparse, custom or
manually placed labels.

## Delivery and verification

The Plot gallery adds a weekly deployment chart composed from the same C
recipe it offers to copy. The recipe uses the Band scale for both marks and
label anchors, a Linear Y axis, renderer rectangles for the bars, and a
named image semantic with a text description of the data. Existing numeric
navigation examples keep their viewport controls. The categorical chart is
passive and lets the browser handle scrolling.

Native tests cover capped widths, reserved bands, reversed ranges, repeated
point keys, empty categories, and error and capacity behavior. Headless
Chromium checks the named labels against bar geometry before and after
resize, and runs the existing numeric pan and zoom checks. The direct C
helpers are additive. Retained bindings continue to expose their existing
Plot presentation. Series and legend composition, per-datum interaction,
and physical accessibility remain open.
