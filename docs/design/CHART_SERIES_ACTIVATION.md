# Chart series activation checkpoint

| API | Owner and timing | Payload and lifetime |
| --- | --- | --- |
| Immediate Chart hover and hit test | Caller owns model, buffers, rendering state and input loop. The pure hit query takes chart-local coordinates. | Returns a category, dimension, slice or node and its borrowed label. Line, Area and Radar return the primary value at that category. Tooltip rows are generated during rendering and may include extra series. |
| Retained Chart model, pointer capture and datum navigation V1 | The bridge copies and owns the model. Core admits input. Capture and datum navigation are independent opt-ins. The bridge interprets accepted input during submission and enqueues an activation for after-step polling. | The wide V2 collection queue owns the label and a typed datum record. Index and value are historical. A visibility mask changes rendering and the tooltip. V1 activation still reports the primary value. |
| Retained keyed Plot series | The bridge owns copied series and paints their viewport. Pointer, keyboard and accessibility picks report a point. | The existing wide record owns the series and point keys and source coordinates. Its semantics suit a Plot with individually keyed points. |

## Proposed additions

1. Add a pure C query for the nearest series point on a Line, Area or Radar
   Chart, including a view returned by `cui_chart_project_series_v1`.
   Take chart-local logical coordinates and a logical radius. Use the same
   point projection as the raster. Choose the nearest in bounds within the
   radius, preferring the higher visible series index on exact ties to match
   paint order. Within a series, equal distances choose the lower datum index.
   This is a data-point query. No line segments, fills, labels or tooltip
   bodies participate. Return the datum and visible series indices, source
   value and a borrowed datum label.
2. Add opt-in series activation for retained C. Use the existing pointer
   capture and datum navigation opt-ins. Series mode changes each enabled
   path to yield a distinct typed series payload in the existing wide FIFO.
   V1 mode and polling behavior remain the default. In series mode, expose
   the original source series slot, datum index, raw value and copied label
   from the accepted presentation. A press and release must identify the
   same point. Use the previous successful layout, including its visible
   series and measured value-axis gutter. Keyboard horizontal arrows and
   Home/End move through categories. Vertical arrows move through visible
   series. Enter, Space and accessibility Activate use the inspected point.
   Apply the current eligibility checks and copy real source and frame-local
   input index. Omit pointer type for keyboard and accessibility. No
   activation accepts a model value or consumes input.

## Compatibility and bounds

Report a projected slot from the immediate query so an application can
use `source_series` to recover the original slot when it owns a projection.
The bridge does the same mapping before copying a notification. Keep chart
model order and bounds of 256 datums and eight series. Pure picking computes
the value domain once and visits each candidate once. Borrowed immediate
labels are valid as long as the caller's supplied data. Retained polling
copies text and the inline record, owns no caller callback, and uses the
existing frame sequencing and FIFO limits. Changes to model or interaction
configuration invalidate old admission. A model replacement restores category
mode and a visibility edit retires an in-progress press in series mode. A
fully hidden chart has no active target. Programmatic visibility edits are
silent.

Considered changing V1 to always report the nearest visible series. That
would change the value and hit region of existing category drill-downs.
Also considered copying all tooltip series values per event. That would
expand payload storage and leave the identity of the selected point
unresolved. This design uses the current dispatch, semantics, state
ownership and queue. It requires no capture/bubble dispatcher and no
platform APIs.

Immediate C and the retained C bridge are in scope. Python, JavaScript,
TypeScript, Go and Rust keep their existing Chart subsets. Public gallery
and physical assistive technology checks are outside these C slices.

## Verification slices

- Pure geometry and query. Check actual line, area and radar point positions,
  scaling, point ties, radius, invalid input, projected visibility and
  unchanged category hover and ordinary rendering.
- Retained capture and keyboard navigation. Check old and new records in
  order without replay, copied lifetime, press mismatch, hidden series,
  viewed geometry, keyboard and accessible activation, disabled and omitted
  targets and model replacement. Update the dashboard and consumer metadata.
