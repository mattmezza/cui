# Retained Dock layout persistence checkpoint

| Path | Persistence and event contract |
| --- | --- |
| Base C | The caller owns the Dock. Numeric serialization preserves layout, ratios, tab order and each group's current tab. Restore stages changes and invalidates model node IDs only on success. |
| Styled C | The caller also owns view state and panel descriptors. The portable model format covers the layout. The area-level persistence and factory API is a separate composition path. |
| Retained C | The app owns Item keys, titles and content. The bridge owns the center layout and its session-local panel IDs. Existing serialization returns the model text. Existing user selection and explicit activation queue a copied Change. |
| Language builders and WASM gallery | Builders have their existing Dock APIs. The gallery uses direct C. This checkpoint adds a retained C route. |

## Contract

Save and restore use an opaque, versioned byte buffer between owner-thread
steps. Save advertises required capacity and leaves a short destination
untouched. The packet includes exact Item keys and the currently reported
active panel. The existing model codec preserves split ratios, tab order and
each pane's selection. Store those pane selections independently of the
reported Item. Moving a tab between panes can change the destination's visible
panel without a new Change event. A caller recreates the same set of direct Items before
restoring, independently of creation order, current titles or numeric handles.
Key comparison uses the original UTF-8 bytes. Store and read the packet as
binary. File I/O, panel construction, content and settings belong to the app.

Restore may run before the Dock's first visible frame or on an existing Dock.
It checks the full bounded roster, validates the model in temporary storage,
and maps its panel IDs to the current Items before installing it. Malformed or
mismatching data leaves the current model, selection, handles, view and queue
intact. Successful restore keeps Item handles, replaces the layout, resets
view-local scroll/drag/zoom state and schedules repaint. It emits no events.
Existing events in the queue stay historical. An existing focused tab remains
subject to ordinary frame focus reconciliation. There are no new callbacks,
lifetimes or dispatch paths. Panel membership continues to follow the separate
live-panel option. A successful early restore establishes the roster for a
default frozen Dock.

The packet is bounded to 64 panels, existing Item key limits and 512 KiB.
The bridge reuses the Base legacy binary-split model codec and adds a private
ID remapping operation. The legacy bridge serializer and Base wire format
keep their behavior. Deriving numeric IDs from key hashes would require a
collision policy. The typed Base schema also represents sizes differently
from the retained bridge's binary ratios. An exact key table around the model
bytes keeps those ratios and avoids either change.

Verify save and restore in a new app with reordered creation, changed titles,
fresh IDs, distinct selection in each pane, a global active panel and exact
split placement. Include an empty layout, packet capacity and rollback checks,
legacy serializer and event regression tests, and a runnable retained workspace
example. Keep language and gallery omissions explicit.
