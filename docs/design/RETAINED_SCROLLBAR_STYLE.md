# Retained C scrollbar style

## Coverage before implementation

| Path | Appearance ownership | Scroll interaction and lifetime |
| --- | --- | --- |
| Immediate C | The caller owns the theme and optional borrowed scrollbar skin. Components choose gutter or overlay geometry. | The owner keeps offset and drag state. Core owns bounded fade timers. The skin is borrowed for the call or copied for paired surface composition. Wheel, touch, keyboard and semantic actions follow the component's existing routing. |
| Retained C | Scrollable, Sidebar, VirtualList, Tree, DataTable, Carousel, MessageScroller, text editors, TextView, Command, choice popups and surfaces use the app theme. | The bridge owns widget state. The existing queue reports the same events as the immediate controls permit. Styles do not generate events. |
| Retained List and Tabs | The current bridge renders their unbounded paths. | They expose no local viewport or scrollbar. Adding their bounded variants is independent work. |
| Foreign builders | Existing scrolling and style defaults work through the bridge. | Per-node style authoring is initially a C API. |

Use one copied, versioned appearance record with supported-kind discovery.
A null style clears the override. Take existing theme defaults for unflagged
colors and component defaults for zero thickness, minimum thumb and timing.
Keep the four shared policies, track and thumb radii, explicit transparent
colors, trackless paint, and reduced-motion support. Validate the record
before overwriting the live style. Allocate only on configured nodes. Retain
the copy through the node's lifetime and use the immediate style path under
each renderer. Apply overrides only to the target's own viewport.

Hidden bars omit scrollbar interaction and keep content scrolling. Idle
auto-hide uses the component's existing geometry and the same core timer.
A style change leaves ownership, event timing, results, input evidence,
consumption and offset clamping to the current component. The API adds no
handler or userdata. The input record is copied synchronously and can go out
of scope before step. Node removal releases the style.

A global theme setter would prevent independently styled panels. Adding a
separate native scrollbar renderer per component would duplicate hit testing
and timers. Passing the shared immediate style into existing options covers
the native geometry and interaction. Command reads a private theme copy for
its internal viewport. Authored descendants keep the app theme.

1. Add the copied bridge API and route it into all currently bounded
   retained owners with existing shared skin paths.
2. Verify visible and hidden geometry, custom art, auto-hide, reset, and
   continued input in a composed headless fixture.
3. Document the supported kinds, binding omissions, and real C usage.
