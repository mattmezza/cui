# Retained MessageScroller anchor edits

The retained bridge currently compares the row count at submission. A smaller
count resets the immediate model to the latest messages. A larger count appends
estimated rows. Count-only reconciliation also misses a remove and add in the
same update. Legacy callers can keep this behavior.

Introduce three retained C operations for conversations that load older history
or remove rows while a reader is scrolled up.

- Enable anchor edits before the scroller is first submitted. Enabling is
  idempotent and allocates the existing bounded model for the current tree.
- Insert a new Message or legacy Item directly before a live row identified by
  its handle. Normal node creation still appends and normal node removal still
  destroys a row and its descendants. In anchor mode both update the model in
  the same operation as the tree. Validation and allocation precede model and
  tree publication.
- Scroll to a direct row by handle or resume following the latest messages with
  a zero handle. This can set the initial position after enabling anchor mode.

Reuse the immediate model's splice and measuring operations. A surviving first
visible row keeps its stable key and intra-row offset, subject to the viewport
limits. Removing the anchored row uses the row now occupying its index, or the
preceding row at the end. An empty conversation re-enters the normal constraint
of a zero offset. A reader following the tail continues to follow it. Retain
the 64-row capacity. The bridge holds no second row list or set of heights.
Edits during a bridge step follow the existing mutation guard.

Existing `Change` delivery stays unchanged. A later frame can queue the final
offset change, including an offset adjustment that keeps the same row on
screen. The calls do not synchronously dispatch or introduce a new event or
payload. Child controls keep their own identity, focus and event stream.

An alternative was comparing ordered row identities each frame. That would add
bounded but redundant storage and would need a reconciliation rule independent
of the order in which the application edited its tree. Applying each splice
synchronously uses the caller's operation order. Turning on anchor preservation
for all callers would change legacy removal and count reconciliation. The
opt-in keeps older C and foreign builders on their tested path. Language
wrappers and moving existing rows remain outside this slice.

Verify a mixed conversation with a measured anchor at a known viewport
position. Insert above and below, remove above, perform equal-count edits, remove
the anchor, and append while at the tail. Verify stable row keys and local focus,
deterministic fallback, bounded capacity, stale handles, and legacy reset
behavior. Use the same headless example to show navigation and loading history.
