# Chart series visibility

Line, Area and Radar share datum indices and allow up to eight named series.
The existing renderer, hover visuals and tooltips assume one primary series
and a compact list of extras. The fixed text legend on Line and Area is a
CUI addition. The frozen upstream Chart families have no legend builder.

Use a versioned projection to hide source series without changing public
Chart option or state layouts. Each visible series keeps its source color,
fill and curve. The first visible series supplies the projected primary
values. Datum labels and indices stay in their original order. When that
first series was an extra, the immediate caller supplies bounded scratch for
copied datums. The bridge owns optional storage for this projection.

A legend consists of ordinary controls. Their state and events use the usual
CUI APIs. Applying a visibility mask changes chart presentation, including
its automatic scale and tooltip rows, and emits no interaction event. When
all series are hidden the caller presents an empty state and keeps the
legend usable. Retained Chart provides that empty state in its normal bounds.

The retained datum activation remains linked to the original model and its
primary value. Current-frame hover and keyboard readout describe what is
visible. When at least one series remains visible, a pointer interaction
uses the axes and Chart area from the last successful presentation. Hiding
all series removes the semantic action target for the current submission.
A model replacement resets the visibility mask so it cannot hide a different
series at a reused index.

Using transparent colors alone leaves hidden data in the value extent,
markers and tooltip. Compaction reuses each published rendering path without
introducing a new event type, layout mode or component kind. The standalone
projection and retained setter are C APIs. Foreign builders continue to
expose their existing subset.
