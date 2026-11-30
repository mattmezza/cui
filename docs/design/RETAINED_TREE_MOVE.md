# Retained Tree subtree moves

Tree's C model consumes preorder snapshots. Its retained bridge owns a
bounded list of Item handles and their depths. The bridge can rearrange a
complete subtree without dropping those handles or rebuilding the owner
application's state.

| Route | Ownership and accepted value | Timing and results | Lifetime |
| --- | --- | --- | --- |
| Immediate Base and Styled C | The application owns the preorder array, keys, expansion storage and selection | The application can stage and rebuild an edited snapshot. No implicit input event | Preserve borrowed arrays until a successful rebuild |
| Existing retained Tree | The bridge owns the Item list and depths | Between steps, clients can append a child or set depths. Input still uses the Tree's existing typed events | Generation-checked Item handles survive normal steps |
| Retained Tree move | The owner supplies a live source Item, an anchor in the same Tree, and a placement. The bridge validates and moves the full block before, after, or into the anchor. Into appends under an Item or to the Tree root | Synchronous owner operation between steps. Invalid, stale or cyclic requests leave the list unchanged. Successful moves enqueue no callbacks or records. The subsequent step renders the new hierarchy | Item handles, decoration, checked flags, selection, and pending copied notifications survive. No allocation |
| Language bindings | Existing Tree builders | No new mutator in this slice | Existing Tree APIs and ABI stay compatible |

Before and After put the source alongside the anchor. After skips the
anchor's descendants. Into adds the Item as the anchor's last child.
The Tree itself accepts Into and appends the block at depth zero. Relative
depths within the block remain unchanged. A source cannot target itself
or its logical descendants. Cross-Tree moves and a malformed authored
preorder are rejected. A move to the current position is a silent success.
The move preserves expansion, including collapsed destinations, and leaves
reveal as an explicit owner operation. Existing focus repair still applies
when a move hides the focused Item. Moving beneath an expanded row changes
the accessible parent and sibling metadata on the next submission.

A checked success or rejection from this setter is distinct from input
consumption, propagation and platform defaults. A future drag gesture can
propose a destination, with the application deciding whether to apply this
operation. This slice changes no input dispatch, event ordering or borrowed
callback rules. An ordinary context action can use the same operation for
keyboard and assistive technology users.

An in-place sequence of public depth setters could expose an invalid
intermediate tree. Removing and re-adding descendants would invalidate
handles and drop queued activation origins. One bounded staged traversal
validates the original hierarchy, calculates insertion and depth, then
rewires only the retained list. Append-child and existing setters remain
available. First ship the owner operation with a runnable accessible
context action and focused headless tests. Pointer and touch drag/drop
admission and placement feedback are a separate implementation slice.
