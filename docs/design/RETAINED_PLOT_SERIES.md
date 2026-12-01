# Keyed series in retained Plot

## Existing contract

| Surface | Owned state | Output and timing | Lifetime |
| --- | --- | --- | --- |
| Points and mark setters | A copied point array and one optional bar or connected presentation | Immediate owner-thread status. Errors preserve the model | Through replacement, viewport clear where applicable, or node removal |
| Pointer activation | Last successful mark geometry and source coordinates | An optional typed ACTIVATE in the existing FIFO during the next step. Both ends of the gesture must hit the same mark | Copied in the queue. An older poll skips the opt-in record |
| Keyboard and accessibility | One optional inspection cursor and a previously presented focus target | Source-order navigation. Enter, Space and targeted Activate deliver the existing typed ACTIVATE | The cursor is viewport-owned. A point-array change invalidates prior keyboard targets |
| Pointer tooltip | Current geometry, copied style, borrowed callback and user | One paint-time callback for an eligible mouse or pen hit. Coordinates and builder are callback-local | Registration ends at replacement, clear or teardown. No owner operations during the callback |

## Additive contract

A configured Plot can replace its single point list with a copied set of keyed
series. All use one viewport and can independently paint dots, bars, lines or
areas. Descriptor order determines paint order and resolves distance ties.
Each series owns its style, optional UTF-8 label, visibility and point array.
Limit the set to eight series and 256 total points, including hidden points.
Nonzero series keys are 8-bit, and nonzero point keys are 16-bit and unique
within their series. The pair identifies a datum across data refresh and
reorder. The compact key widths leave room for both double coordinates and
existing input evidence in a V1 notification without changing its layout.
Use the C owner model to map external identifiers to the keys.

Replacement validates the whole set before releasing live data. Clearing the
set restores single-list authoring with an empty list. Single-list point and
mark setters report invalid state while a series set is active. Visibility
updates leave domains and data intact. The optional keyboard cursor keeps
the same visible keyed datum when it survives a change. Hidden and removed
points retire their keyboard targets until the new presentation succeeds.
Pointer capture still refers to the last successful paint, including after
an owner edit. The historical typed record keeps both keys, the unprojected
values and the actual source, event index and pointer type. It shares the
ordinary collection FIFO. Polling observes one record and performs no action.
The component emits no selection or value mutation.

The current tooltip hit identifies a series and datum by the same keys.
The stock readout includes the series name. A series-aware builder borrows
its userdata under the existing tooltip lifetime and reentrancy rules.
Existing single-list calls retain their results and event layouts.

## Alternatives and slices

Creating one Plot per series would duplicate navigation, grids, focus and
semantics. Flattening all marks into one anonymous array would lose paths,
style ownership and historical identity. Enlarging the common notification
union would change installed C and foreign layouts. The additive payload
uses the existing optional mask and queue.

First qualify independent marks, visibility, copied identity, historical
picks, keyboard/accessibility activation, and current tooltips together.
Stacking needs a shared value baseline and separate validation for
cross-series joins. Legend composition can use ordinary controls and the
visibility commands. Broader mark and animation coverage is tracked in the
beta roadmap.

This slice is for C. The current Python, JavaScript, TypeScript, Go and Rust
Plot builders keep their documented pixel-coordinate coverage. Their public
builders do not expose retained viewport or keyed series authoring.
