# Retained Plot point activation checkpoint

Retained pointer activation is implemented in
[`cui_bridge_plot.h`](../../include/cui/cui_bridge_plot.h). See the
[consumer guide](../PLOT_INTERACTIONS.md#show-details-for-a-point-in-retained-c).
The table records the design baseline.

| Route | Ownership and timing | Input and result |
| --- | --- | --- |
| Immediate C | The app owns projected values and supplies the existing borrowed activation callback. | The view supplies an admitted bitmap coordinate. The app resolves its own mark identity. |
| Legacy retained C and five language builders | The node owns up to 256 copied pixel-coordinate points. | Rendering and readback only. |
| Numeric retained C viewport | The node owns scales, bounded data and navigation options. The viewport uses the previous successful frame for gestures. | Pan, zoom and reset produce no queue records. |
| Proposed retained C opt-in | A separate bounded snapshot contains only marks inside the last submitted viewport, with their copied data coordinates and original indices. | Each admitted primary pointer release over the same nearest point as its press yields an owning ACTIVATE record. |

Use a checked radius in logical pixels, with zero disabling capture and positive
values up to 32. Require a configured numeric viewport. Use the circular radius
only inside the previous Plot region admitted by Core. The closest center wins.
Exact ties favor the last input point, which is painted on top. Projected points
outside either domain are excluded. Marks are measured in the last presented
scale and local origin. A held press and its release compare against the same
most recent frame. A press does not acquire a persistent point identity.

Points, scale changes made through the transform command, and resize can be
authored after the last presentation. The owned snapshot preserves the values
the user could see when queued input was routed. Reconfiguration, disabling,
capture radius changes and reset require a fresh presentation. Omission, failed
paint and inert state also retire the snapshot for input. A later successful
paint rearms it. The unchanged legacy path adds no memory or semantics.

Run the existing gesture reducer first so a claimed Shift drag or touch pan
cannot activate a point. Admit only the current semantic plus accepted Core
primary pointer snapshots. Process release records in input-index order within
the Plot submission. Activation is observational and leaves the event
unconsumed. No callback runs during submission or polling. No selection is
stored. Document app-owned details or selection driven by the filtered
collection poll. Mouse, pen and single-contact touch report the actual input
type. Focus and keyboard or accessibility datum navigation need a separate
documented point traversal contract.

Use the existing wide collection FIFO with one opt-in mask bit. Payload fits
the existing 24-byte union, including both double coordinates, bounded point
and frame-local input indices, and actual pointer evidence. Use the shared
source and index flags. Report the index only when representable. Index is
historical and has no meaning against a later point array. The notification
carries the normal event frame and full Plot handle. No allocation per record
and no strings. Existing poll views skip opted-in Plot records. Preserve the
usual bounded capacity, stale-node handling and submission-time enqueue timing
even if a later frame operation fails.

An endpoint-only pick would turn a press on empty space into an activation.
Using the final pointer or post-step scale would conflate two releases in one
frame and could pick an unseen point after a wheel event or a data update. A
callback at paint time would introduce different owner and mutation timing.
The owned snapshot keeps interaction compatible with the existing renderer
and notification contract.

Land the checkpoint before production changes. Verify press/release matches,
misses, coincident points, pointer types, batches and independent Button
delivery, point replacement, wheel and resize in the release frame, touch and
Shift suppression, disabled/omitted state, stale origin and capacity. Extend
the runnable retained viewport example and consumer metadata. Leave foreign
builders, hover, axes and physical-device acceptance explicitly open.
