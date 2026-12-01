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
