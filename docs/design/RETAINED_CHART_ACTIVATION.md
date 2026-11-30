# Retained Chart datum activation checkpoint

| Path | Ownership and dispatch | Evidence and limits |
| --- | --- | --- |
| Direct C Chart | Caller owns data, raster and state. Base hit testing is pure. Styled current-frame prepaint publishes hover after layout. | Hover uses the current visible pointer. This is neither an input event nor a committed selection. |
| Legacy and model V1 retained Chart | The bridge copies data. Core already routes primary pointer releases to an admitted Chart image. | No Chart datum activation currently reaches the app. Neither the pointer's final position nor the final hover index identifies an individual release. |
| Proposed retained C opt-in | Each admitted primary release over the same valid datum as its press produces an ordered, owning ACTIVATE record. No Chart-owned selection. The application polls the ordinary collection FIFO after step. | Mouse, pen and touch use genuine Core activation evidence. Both positions are interpreted against the most recent successfully painted Chart's hit geometry. |

Capture belongs to the Chart node and can be enabled before data is installed.
Only model V1 renders participate. A new or replaced model must be painted
successfully before interpreting positions again. Enabling capture similarly
requires a new paint. A press held through a repaint uses the last presented
geometry for both coordinates. The press does not confer a durable datum handle.
Disabled, omitted or inert charts, cancelled gestures, misses, different endpoint
datums, consumed releases, and releases with no matching successful Chart frame
produce no record. Secondary releases, keyboard and accessibility actions cannot
supply a datum position through this path.

Use the same normalized options as painting, including Sankey's measured
gutters. Use the last Chart bounds and bitmap size alongside Core's admitted
activation and previous visible routing region. Do not use the prepaint hover
index or recompute Chart selection from the final pointer. Enqueue in input
index order within the Chart's submission. Capture is observational and does
not consume input. Reuse the retained FIFO's submission-time queue behavior and
bounded record/text ownership even if a later part of the frame fails.

The record includes the model kind, datum index, Chart hit value, pointer
source/type, frame/index and a separately copied UTF-8 label. A Candlestick
hit's value is the close price, and a Sankey node's value is throughput.
Datum index belongs to the captured model. Delivery after a model edit is still
historical. Removal before draining uses the normal stale-origin rule. Older
poll APIs skip these optional records and preserve their existing layouts.
No renderer, public Core dispatch, selection ownership or callback timing is
changed. Direct C retains pure hit testing. Foreign builder support is omitted.

An earlier alternative could read final hover after step. That collapses
multiple releases and ignores each release's evidence. Another could run
handlers during prepaint. That changes mutation and lifecycle constraints and
does not account for input routed against the last presentation. The opt-in
FIFO view uses the existing consuming poll and keeps both legacy paths intact.

Land this checkpoint first. The implementation adds the optional capture, runs
headless rejection/order/copying and legacy checks, and extends the dashboard
example and generated consumer guidance. Interactive legends and independent
keyboard and accessibility datum navigation are separate work.
