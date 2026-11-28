# Retained Command notification checkpoint

Status at 263d8afc. This proposal refines the retained Command row in the
component event coverage and the immediate-mode contract in
[Command observers](../COMMAND_EVENTS.md).

Implemented in retained C and all five language builders.
[Current API and examples](../BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation)

## Current behavior

| Operation | Owner and result | Existing callback and FIFO snapshot | Evidence available from immediate C |
| --- | --- | --- | --- |
| Query rebuild | The bridge owns the query editor, row array, and selection. Initial rebuild and unchanged model refresh are silent. Setting a new query with the retained text setter can cause a change on the next submission. | The legacy Command query hook queues one root CHANGE with the copied query and then-current selected Item, if any. If the rebuild selects a different eligible row, the selection hook and its root CHANGE precede the query hook and its root CHANGE. | The query observer runs before the old hooks. It supplies PROGRAMMATIC on an external edit, keyboard evidence for Escape clearing the query, or a frame-only aggregate edit. |
| Selection | The reducer selects an eligible path and the bridge assigns the corresponding Item slot before enqueue. Selection loss is silent. The bridge publishes final selection for the getter after submission. | The legacy selection hook queues a root CHANGE with selected Item slot/generation, scalar slot, and copied query. Hover and keyboard can produce more than one selection within a step. | The observer immediately follows the old hook. Keyboard motion has source/index, accepted pointer or accessibility input may have evidence, and stationary/ambiguous hover may have neither. |
| Confirmation | The reducer snapshots the confirmed path. Retained Items have no immediate C action function. Repeated confirmation of one Item is allowed. | The legacy confirm hook queues a CLICK owned by the Item, with empty text and default scalar/value fields. It may follow a root CHANGE if the same interaction also selected the Item. | The observer immediately follows the old hook and supplies actual keyboard, pointer or accessibility evidence when established. |
| Cancellation | A populated query can clear on Escape. An empty query has no retained cancel hook. | No separate retained cancel or host-close record. | The optional immediate cancel observer represents a request. Enabling it in the bridge could change behavior on the empty-query branch. |

The reducer continues to own acceptance and input consumption. Callbacks in the
bridge are synchronous implementation hooks. The app receives copies after step
by draining the ordinary FIFO. Legacy polling skips records whose origin slot or
generation is stale. A surviving root record may identify a removed Item.
The queue owns the existing bounded query copy, up to 4096 UTF-8 bytes plus NUL
per CHANGE. Allocation or capacity failure may occur after state mutation.

## Proposed compatible contract

Add one opt-in COMMAND tag to the existing V1 value union. QUERY and SELECTION
project the existing root CHANGE and text. The related handle identifies the
selected Item at enqueue, or is zero for a query without selection. ACTIVATE
projects the existing Item CLICK and the historical Command owner as its related
handle. Its text stays empty. Include source and frame-local event index only
when immediate metadata proves them. An explicit PROGRAMMATIC source has no
input index. The enclosing frame records the bridge submission, even for a
programmatic change. Immediate-only previous paths and activation snapshots stay
on the immediate API.

Retain the original hooks as the only enqueue sites and the original queue
records, order, capacities, and allocations. Borrow stack userdata for one
submission. The immediate query observer saves only pointer-free metadata until
the legacy query hook. The selection and activation observers can annotate only
the payload returned by their preceding successful enqueue. They never read a
prior queue entry after failure. When no observer fires the snapshot has absent
evidence. Empty-query Cancel, model-only selection loss and retained ownership
rules stay as described above. Unrequested or older polls retain CHANGE/LEGACY or
ACTIVATE/NONE and all original fields. Polling dispatches no callbacks, repeats
no action and does not accept a change or affect input/platform defaults.

A final-state diff would lose multiple transitions and row identity. Enqueuing
on the early query observer would reorder existing events. A dedicated queue
would add duplicate delivery and different capacity behavior. Projecting only
the query string would leave selection indistinguishable from an edit.

## Slices and verification

1. Add the retained C payload and tests for legacy and negotiated order,
   Unicode query snapshots, programmatic and keyboard evidence, pointer and
   accessibility paths, surviving and stale handles, full FIFO and small caller
   buffers. Keep the immediate Command regression suites.
2. Add the category to the unified Python and JS/TS streams. Verify mixed
   streams, old providers, and dispatch coexistence. Legacy polls stay callable.
3. Add the equivalent Go and Rust snapshots and verify bundled/shared providers.

The language builders expose the copied snapshots through their shared typed
poll. Python, JavaScript and TypeScript also offer
[opt-in typed callbacks](RETAINED_COMMAND_CALLBACKS.md).
Existing Command setters, Change and Item Click continue through the legacy
projection. Tree selection/checked mutations and Sidebar reselection have
different producer rules and require separate coverage and design.
