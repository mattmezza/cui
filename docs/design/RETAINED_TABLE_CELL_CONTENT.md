# Retained Table cell content

The frozen [Table source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
accepts authored content inside heading and body cells. Immediate C already
lets the application compose inside a checked cell begin/end pair. Retained C
draws only the Item text even when legacy creation allows an ordinary child
under the Item.

Add an explicit retained C cell-content factory with the same ownership
pattern as the passive DataTable content factory. It returns a retained Row
under an existing heading or body cell Item. Accept one slot per cell and use
the app's existing node, key and depth limits. A failed creation leaves the
original content and the output handle untouched. Removing the slot or all
of its children restores built-in text. Removing the Item removes its slot
and descendants. Direct legacy children keep their existing behavior.

Give the content the cell's padded, clipped space and the first column's
horizontal alignment. Vertically center the Row within the existing height.
Preserve the cell's ID, accessible name, grid coordinates and spans. Item text
remains the accessible name. Use the existing DataTable passive descendant
set and inert paint path, so content emits no semantic descendants, focus
stops or actions. Slot text defaults and child-specific styles can style
composed text. The cell style's label color continues to apply to the
built-in label. Keep ordinary Table and DataTable behavior when the factory
is unused.

Implicit rendering of legacy children would change existing applications.
DataTable's keyed address would duplicate the Table Item handle and impose a
separate lookup. A callback would reintroduce borrowed frame lifetimes into
the retained tree. Interactive retained control insertion and explicit
retained section/footer structure require their own layout and semantics
contracts. Language facades are follow-up.

Verify compound heading and body paint, style insets, resize and span geometry,
one cell name with no extra focus target, and restoration when content leaves.
Exercise application capacity, stale handles, allocation failure and rejected
interactive descendants. Author the same pattern in the runnable C review
queue and show its immediate equivalent in the browser Table preview.
