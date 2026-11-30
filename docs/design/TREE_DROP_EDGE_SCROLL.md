# Tree drop edge scrolling design checkpoint

| Entry point | Ownership and results | Dispatch and lifetime |
| --- | --- | --- |
| Immediate single and multi Tree with drop options | The application owns the model, selection, scroll position and drag workspace. The frame result counts drop requests and keeps the last one. | The reducer admits a primary press on an enabled row. A release invokes the borrowed handler synchronously and supplies a copyable typed request. Model edits wait until the frame ends. |
| Custom Base Tree layout | The same application-owned state is passed to reduction and semantic submission. The viewport and rows have their own semantic IDs. | Drop hit testing uses the previous completed layout. Rows in an unrelated layout subtree are ineligible for retained capture. |
| Retained C Tree | The bridge owns the view, Item handles, topology and event queue. The owner applies a move between steps. | A release enqueues a copied record. The first press and actual release identities are preserved using the existing payload. |
| Python, JavaScript, TypeScript, Go and Rust | Existing Tree selection and builder coverage continues. | These bindings have no Tree drop or retained drop payload API. |

When an admitted drag reaches the top or bottom edge of a scrollable viewport,
advance the offset using host frame time. Clamp movement to the existing scroll
range and request the next frame only when the viewport advances or the preview
changes. Use previous completed clipped bounds and existing pointer occlusion
rules. Release still resolves its destination from that event's coordinates.
Edge scrolling produces no synthetic input, callback, or selection mutation.

Permit Core to keep the captured row ID while Tree virtualizes that row. The
private renewal checks the original press identity and the previous semantic
ancestry. The enabled viewport must be submitted in scope every frame. The
reducer only renews while the source is still in the model projection and a drag
is active or awaiting the release after cancellation. Existing release, cancel
and modal input handling retain ownership. The option adds no public fields and
creates no accessible node or action. The existing move operation remains the
keyboard and accessibility route.

Keeping an invisible source row in semantics would publish an unavailable
focus target. Handing capture to the viewport would change the routed ID across
frames and break the existing row release and cancellation contract. A new
dispatcher is unnecessary. Legacy Tree variants skip the drag reducer entirely.

Implement the scoped retention and edge scrolling with headless regressions
first. Exercise the same behavior in the gallery with mouse and touch.
