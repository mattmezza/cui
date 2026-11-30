# Drag autoscroll for bounded Tabs

| Route | Ownership and timing |
| --- | --- |
| Base and Styled Tabs | The caller supplies drag state, selected ID and Item order. The reducer records an observed primary release as a move proposal. The selection observer still runs during submission, before the Styled panel. |
| Retained C | The bridge owns the scroll and drag state. It queues one copied proposal, after a selection change if one occurred. The application may apply the move between steps. |
| Gallery | Styled C drives all three layouts. The WASM example applies an admitted proposal to its local Item array. |
| Language builders | The existing selection APIs and typed notifications remain available. Drag authoring is currently a retained C API. |

For a Styled bounded strip with drag already enabled, scroll toward the start
or end while the captured pointer rests within its visible edge zone. Use frame
time and request another redraw only while the offset can advance. Clamp to
the scroll range. The existing pointer capture and pane hit rules govern the
gesture. This includes stationary mouse and pen input. Touch scrolling and
gesture ownership keep their existing policies.

Resolve a bounded drop by tab midpoints on the main axis. Gaps and the visible
tail are valid, including appending at the trailing edge. Keep the insertion
preview current as the viewport advances, using the same rule as release. An
observed release resolves against the last completed frame. Wheel and scrollbar
input keep their existing cancellation behavior. Pausing outside the viewport
does not produce a request. A hidden, disabled, or occluded strip never drives
autoscroll. Selection stays attached to its original ID.

We considered growing the public drag state to store coordinates. Core already
owns the live pointer capture, including device and contact, so the Styled path
can query it privately and preserve ABI. Base can still reduce drops from the
supplied geometry. Base does not schedule autoscroll on a viewport it does not
paint. The unbounded hit rule, existing input ordering, handler lifetimes and
queue schemas stay in place. Cross-strip transfers are separate.

Verify both axes and directions, a stationary pointer, an offscreen source,
append or insert-before, unchanged selection, request provenance and one-time
delivery, leaving or cancelling, and bounded versus unbounded handling.
Exercise the actual WASM gallery headlessly.
