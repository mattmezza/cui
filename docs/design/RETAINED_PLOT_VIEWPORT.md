# Retained Plot viewport checkpoint

The numeric dot viewport is implemented in
[`cui_bridge_plot.h`](../../include/cui/cui_bridge_plot.h). The
[consumer guide](../PLOT_INTERACTIONS.md#add-a-viewport-to-a-retained-plot)
describes the supported calls and provides a runnable example. The table below
records the design baseline.

| Route | State, callbacks and lifetime | Input and result |
| --- | --- | --- |
| Immediate C Plot | The app owns viewport, scale ranges and projected data. Its view can synchronously activate using the previous presented geometry and borrowed userdata. | The viewport reducer consumes Shift-drag, Ctrl-wheel and touch gestures before projection. Its current domains are readable independently of activation. |
| Retained C Plot | A Plot node owns a bounded copy of Cartesian points. Point getters provide the original values. | Coordinates are already logical pixels. Composition submits themed dots. There is no viewport, picking, callback or interaction queue record. |
| Python, JavaScript, TypeScript, Go and Rust | Retained point presentation and readback are the supported subset. | Modifier-aware SDL changes benefit native input in general. There is no foreign Plot viewport builder. |

## Proposed C API

Use a separate `cui/cui_bridge_plot.h` for the C-only viewport config and
readback. Keep the existing FFI header and ABI version stable. A versioned
descriptor supplies numeric X and Y domains and axis orientation, plus
existing viewport navigation options, bounds and touch yield policy. The
node copies this bounded config and owns the evolving viewport. Failed
configuration leaves the prior one intact. Passing NULL restores the
original pixel-coordinate Plot. Replacing points leaves the viewport
intact. Points keep the existing validated count and coordinate limits.
Log axes skip nonpositive data when projecting.

In the configured route, map in-domain points into the node's logical
extent. Reuse the dot painter inside a clipped surface with an image
semantic and real gesture capabilities. Read back both scales in one
value snapshot. Provide reset and a bounded programmatic transform so
ordinary Buttons or menu actions can pan and zoom without simulating
input. Configuration, reset and commands run on the owner thread between
steps and add no queue records. Querying never alters state or dispatches.
Validate both axes with the existing Plot model and use its atomic transform
and limit policies.

## Dispatch, lifecycle and compatibility

The configured route reuses the existing Core gesture reducer. It handles
normal host events before projection in submission order. Gesture ownership,
input consumption, and the host's platform default decision keep their
existing contracts. No replay or new callback. Use the previous successfully
submitted geometry to interpret input already queued when the app resized
the Plot, then project with the current extent. First presentation,
omission, failure and disabled or inert state retire the old drag without
applying stale input. Tests will exercise these branches.

Pure app changes can use the same programmatic transform on a host that does
not expose all pointer or touch delivery. Native SDL supplies modified pointer
and wheel evidence. Existing headless or embedded Bridge input signatures
remain compatible. A future general host input API is a distinct decision.
Touch vertical yield retains the original target for the host to handle under
the current Core contract.

Changing the interpretation of existing points globally would break callers
that already project pixel coordinates. A retained callback-driven bitmap
would require the app to thread rendering and borrowed resource lifetimes
through paint. The first slice adds a copied, opt-in numeric viewport with
one rendering and event path. Hover, point picking, custom axes and path
style authoring remain separate acceptance work. Any future typed picking
payload must specify identity, historical geometry and ordering relative to
geometry changes before implementation.

## Validation

Add a retained C example for copied data and app-owned pan, zoom and reset
controls. Headless tests must check pixel-route compatibility, anchored
wheel or pinch, drag capture and retirement, disabled and failed-frame
behavior, input with resized extent, typed scale snapshots, filtering,
configuration failure and removal. The native SDL Plot regression remains
the input-adapter proof. Update public docs, agent sources, generated
resources, SDK snapshots and the feature ledger without promoting full
Plot coverage.
