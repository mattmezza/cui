# Connected retained Plot marks

The retained viewport owns one copied point list. Its last successful
presentation supplies pointer picks. Keyboard browsing, accessibility actions
and mouse or pen hover use that list and the existing typed events and tooltip
contract.

Add a copied, versioned presentation for Line and Area alongside the existing
Bars option. Linear and Step After reuse the Base path rules. Connect projected
samples before clipping so an edge remains visible when both samples leave the
viewport. Split the path at unmappable samples. Area fills to a numeric Y
baseline and requires monotonic X to avoid overlapping translucent strips.
Categorical X remains supported. Optional dots use the existing painter.
Natural curves, multiple series, and stacking remain separate work.

Fill and stroke borrow bridge-owned triangle buffers through render completion.
Storage grows with point capacity and is freed when the mark is switched off,
the viewport clears or the node is destroyed. Keep painting between the grid
and point overlays. Clipped caps and bounded joins reuse the existing mesh
command and renderer clipping. The immediate Plot and legacy pixel builder keep
their existing allocation and rendering paths.

Presentation changes leave the last successful pick snapshot in place. A point
remains pickable within the configured radius even when dots are hidden.
Painted segment interiors have no synthetic datum, and toggling a presentation
queues no new event. Copy the configuration between owner steps, validate edits
before replacing the live model, and preserve older entry points and event
timing. This slice covers the C bridge.
