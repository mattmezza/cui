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

## Retained C authoring

The owner can set a copied UTF-8 query between steps. Keep one bounded buffer
per configured Tree and apply it to the model only after the next Tree
snapshot is rebuilt. This matters when a label is replaced or removed
between steps. The prior model can still hold a borrowed address for the old
label. Mutating its projection directly from the setter could read an expired
label. An empty query clears the projection and the retained Tree uses the
same hierarchy and keyboard rules as immediate C.

The setter uses the existing bridge validity and UTF-8 checks. Errors
preserve the pending query. Tree and Item handles, checked and selected
values, the typed poll and queued notices keep their existing contracts.
Filtering hides rows from the semantic snapshot but leaves them in the
authored Tree. Lazy completion and label edits refresh the same query on
the next step. The optional filter is a C bridge addition. Language
builders continue with their existing API.

Verify an Input's copied Change through a runnable retained file explorer.
Exercise setting a query before the first step, copied ownership, clearing,
invalid input, expired handles, stale targets, selection and activation
evidence, and reloads after replacing or removing labels between steps.
