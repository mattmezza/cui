# Sparse DataTable row windows

## Current contracts

The Base and Styled table borrow a dense array of keyed rows. The model's
capacity bounds that array and its two-bank key index. Viewport results already
report logical offsets and the visible half-open range. Paint and accessibility
submit only the visible rows and overscan, but the array and key index still
cover the entire data set. The retained C bridge owns copied dense matrices.
Its existing page claim appends at the end and preserves already loaded data.
Neither path can show a position in a large result set before preceding pages
arrive. The dense behavior, page claims and their binding coverage stay intact.

## Proposed C contract

1. Add an immediate C bind for a borrowed row window at a zero-based offset in
   a logical result set. One bounded array spans the current working window.
   A zeroed row is a hole. Rows outside the window are also unloaded. The model
   indexes actual nonzero keys and allocates from window capacity. Validate and
   bind transactionally. The logical count limit for this version is 100,000;
   scroll offsets still use CUI's ordinary logical-pixel float representation.
2. Use logical positions for geometry, viewport results, paint callbacks and
   semantic row indices. Loaded rows keep their real IDs, navigation, input
   evidence and existing callbacks. Unloaded space has fixed row height and no
   cell, selection, activation, or invented key. A Shift selection spanning a
   hole is rejected atomically. Keep applied selections keyed across eviction.
   Base navigation stays within available rows. A host can use the reported
   viewport or explicitly adjust the scroll position to request a different
   window. Near-end append requests are a property of the dense mode.
3. Add a retained C window with owned copied strings and a bounded byte and row
   allowance. Add copied range demand after a successful step with an explicit
   claim, response and cancellation contract. Evaluate an unclaimed demand
   against the most recent submitted viewport. A source change invalidates
   earlier work. Clients own transport, filtering and ordering. An authored
   offline app will show delayed loads, fast scroll, failure and retry. Review
   full-range keyboard navigation separately so unloaded destinations cannot
   be mistaken for an applied selection. Do not copy async callback lifetimes
   into the Base controls or require a network service from the framework.

Keep row keys stable for an item within one result set. Base window descriptors
and row strings are borrowed until rebind or destruction, including through
submission and the documented draw-list lifetime. Only mounted rows can be
found by key. Cell callbacks are still call-local. The first implementation
slice is immediate C; the retained API and language authoring remain follow-up.

## Alternatives

A dense placeholder row for every result position would be simple to index, but
would allocate by the server's total and introduce synthetic IDs into ordinary
selection and accessibility. An arbitrary row-provider callback would add
lookup, mutation and lifetime rules to the reducer, and might accidentally put
I/O on the UI thread. A borrowed window and the existing post-submission result
let an immediate caller schedule fetches independently. A later retained
controller can own the bounded copy with explicit requests.

## Verification

Keep dense Base, Styled and retained behavioral regressions. Use a far-offset
window in the new tests and check window memory admission, duplicate and invalid
bind rollback, exact logical coordinates, missing-row gaps, callback admission,
wheel behavior, real-key typed activation, atomic range rejection and stale hit
rejection after cache eviction. Check loaded and unloaded frames through the
same reducer and renderer. Exercise retained demand, source changes and copied
response lifetime separately when the retained API is implemented.

## Retained C ownership and requests

The retained C bridge will replace a table's source with an empty sparse
window and a known logical count. The owner chooses a resident capacity up
to the existing retained row limit. Source replacement clears selection,
resets vertical position and retires outstanding requests. Compatible column
geometry, sort indicators and event configuration survive. A dense bind can
replace the sparse source. The resident rows, strings and key index share the
existing app-wide DataTable byte budget, independent of logical total.

A successful eligible submission records its exact visible range. The owner
claims a contiguous buffered range around that viewport only when part of the
visible slice is unavailable. If the viewport is taller than capacity, demand
covers its leading rows up to capacity. At most one claim is current. The claim
contains copied bounds, a globally unique ID and the originating frame. Claiming
and fulfilling it use the owner thread between steps. The app supplies a complete
contiguous response for that receipt with unique nonzero keys and current source
columns. The bridge validates and copies it before replacing resident data.
Replacement within the same source keeps vertical position and applied keyed
selection even when the selected rows leave the cache. Successful completion is
silent. Failure leaves the receipt and previous data available for a retry.

Rapid scrolling retires a claim if its range can no longer cover the visible
slice. A programmatic row jump also retires an existing claim when it changes the
scroll offset. A disabled, loading, omitted or unsuccessful step prevents a
previous observation from authorizing a response. Retry cancellation permits a
fresh ID for the same range. Cancellation without retry suppresses demand for the
current viewport until its visible range changes. Cancellation is logical;
transport and threads stay application-owned. Responses to old or mismatched
receipts are rejected. Reading a hole by logical index returns EMPTY. Body cell
bounds likewise report EMPTY for holes. Existing keyed child, selection, sort
and context records retain their payload, order and lifetime. Query APIs do not
dispatch callbacks.

An owner-provided cache callback would add in-frame mutation and lifetime rules.
An explicit app-driven window setter would transfer viewport races and stale
request checks to each app. The retained bridge instead records the completed
viewport and accepts data only against its matching current claim. The first
retained version caches one contiguous range. Test delayed arrival, window
replacement at a distant offset, request invalidation, retry, allocation and
validation rollback, dense compatibility, and live cell behavior on eviction.
The supported calls and runnable implementation are in the
[retained C guide](../BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window).
