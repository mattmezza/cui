# Retained DataTable row headers

## Existing behavior

| Surface | Ownership, input and delivery |
| --- | --- |
| Immediate C and gallery | The table model supplies each row key and label. The Table reducer owns routed focus, row selection, and the optional synchronous activation, context and row-mode observers. The presenter draws a numbered leading band or caller-provided content. Observer records are borrowed for the call and copyable by value. |
| Retained C and language builders | The bridge copies keyed rows and source cells. The application sets the selection mode between steps. Cell and column events project into a copied, shared queue. The builders dispatch on the owner thread after step. Rows have no separate header target. |

## Contract

Enable an optional numbered leading band on a bound retained DataTable.
It stays in place during horizontal scrolling. Each mounted header keeps the
stable row key and uses the first source cell as its accessible label, with
the same fallback as immediate C. Zero width requests the Table default.
An explicit width must be between 16 and 256 logical pixels. The setting
survives data replacement. A key-based query returns the last completed
layout bounds for a mounted header, including mounted overscan.

The retained selection mode remains application-owned. In Row mode the
header participates in existing single or set selection and arrow/Home/End
navigation. In Cell and Column mode it remains focusable and invokable,
but row selection is unavailable. This prevents mixed row and cell pairs in
the bridge-owned set. Applications can change mode explicitly between steps.
The immediate reducer's row-mode observer stays available to immediate C
applications that want that policy.

Capture RowHeader ACTIVATE and context REQUEST through a separately negotiated
payload on the existing queue. Each record copies the row key and only the
source and index supplied by the reducer. Secondary press requests context
without selecting or opening a menu. A row selection CHANGE precedes the
activation. Repeated activation is observable even when the selection stays
the same. Focus, setters and data refresh do not enqueue a header record.
App teardown, stale owner handling, overflow, payload ownership and
after-step dispatch use the existing retained contract.

Adding a target to the existing cell/column tag would allow older exact-event
decoders to misclassify a new area. A separate tag permits independent
capability checks and preserves the previous polling mask and queue shape.
Reusing the Table observer and presenter keeps pointer, keyboard, accessibility
and painting behavior in their existing layers. User-supplied retained header
content and alternative sizing styles remain separate work.

## Delivery slices

1. Implemented in retained C. Headless tests cover layout, legacy polling,
   keyboard, pointer, multiple records, keyed refresh, scrolling, selection
   modes and disabled state. Private X11 exercises AT-SPI Click and the
   runnable C inbox exercises one-row invocation and multi-row selection.
2. Implemented in Python, JavaScript and TypeScript. All three expose
   separate capability checks for layout and capture, copied records in the
   shared FIFO and owner callbacks after step. Their inboxes exercise real
   row headers. Older-provider and malformed-record tests cover the boundary.
3. Implemented in Go and Rust. Bundled and dynamic CTest suites cover
   keyed refresh, pointer and keyboard input, mode-preserving activation,
   copied callbacks and manual polling. Provider checks exercise layout
   without capture, an older bridge, and malformed snapshots. Both inboxes
   open a row by key and select a range through the numbered headers.
