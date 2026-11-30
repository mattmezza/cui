# Tree label filter

The frozen Tree search example compares lowercased labels, retains matching
subtrees, and expands matching folders and the ancestors that lead to matches.
It restores the full source when the query is cleared. [Pinned Tree guide](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/website/component/tree.md#search-and-filter)

CUI can preserve node indices, keys, selection, and authored expansion by
projecting the full model into a visible row sequence. The query is copied
into bounded model storage. An empty query clears it. The same substring
matcher used by Command and Settings handles Unicode lowercasing. A direct
folder match keeps its known subtree and temporarily opens the folder.
Descendant folders inside that subtree follow their stored expansion. Ancestors
of individual matches temporarily open to reveal just the matching paths.
The semantic hierarchy and sibling positions describe the projected rows.

Forced-open folders show the open state without an active toggle. Left moves
to the parent and Right moves to a visible child. Input still edits expansion
for ordinary branches, including unloaded childless folders. Projection emits
no selection, expansion, or loading event. Search covers the current snapshot.
Applying a new snapshot reevaluates the copied query. The application owns
search input, optional scroll restoration, and any data loading.

Replacing the borrowed node array with a filtered copy would change event
indices and require new storage throughout the app. Reusing the visible-row
list and one byte per model item leaves source indices and legacy APIs in
place. Failed rebuilds or bad queries leave the active projection intact.

Verify Base and Styled C with and without a filter, case-insensitive matches,
nested folders, cleared and empty queries, disabled rows, saved expansion,
accessibility metadata and navigation, and lazy snapshot updates. The WASM
file explorer should expose a search field and verify its results in headless
Chromium. Retained C can layer a copied query setter over the same projection.
Foreign-language filter APIs and multiple selection are separate slices.
