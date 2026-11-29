# Retained DataTable boolean cells

The retained table owns a virtualized matrix. A row key and a source column
identify the same cell across sorting, column movement and keyed refreshes.

| Existing surface | State owner and value | Delivery and timing | Lifetime |
| --- | --- | --- | --- |
| Matrix cell | The table owns copied text and selection. Selection and row activation are table interactions. | Immediate C can observe typed table interactions synchronously. Retained C queues copies during a step. | Matrix data can be replaced between steps. Copied records follow the existing queue contract. |
| Passive body slot | Table-owned Row with passive leaf content. The matrix text supplies the cell's accessible name. | No action or value callback. | Shares the table's 64-slot budget. The slot stays allocated when its key is temporarily absent. |
| Keyed Button | The child owns Button state. Activation addresses the child independently. | Button dispatch runs during submission. The retained queue carries the established cell-Button notice and legacy click projection. | Child setters and removal use the ordinary retained handle rules. User code polls after a step. |
| Ordinary retained Checkbox, Switch and Toggle | The child owns a binary value. User interaction updates the value through the existing control path. The programmatic setter changes the value without enqueuing a notification. | The regular Boolean payload reports the resulting value after that control's submission. The extended legacy poll projects a change. These share one queue. The retained Boolean record has no per-input source or event index. | Scalar value and node identity are copied. The handle remains usable until removal or shutdown. |

Add Checkbox, Switch and Toggle leaves to keyed body addresses via a dedicated
factory. Their checked values, labels, size, disabling and notifications use
the existing retained controls. A query resolves the table, original row key
and zero-based source column from any live keyed control handle, including a
Button. The query remains valid while the address is dormant and writes its
outputs only on success.

Loading, missing addresses and positional snapshots suspend submission. A
disabled table, row, column or child follows the corresponding control's
disabled semantics. The padded cell clips the descendants. To avoid submitting
a stale action for a partially scrolled row, a boolean control is presented
while its centered content is vertically reachable and the padded width
intersects its column's viewport. Visible, eligible controls participate in
normal focus order with their own accessible names and roles. The parent cell
continues to supply the matrix name. Activating the child does not select or
invoke its table cell. A disabled Boolean control also shields its cell
from a click on the control itself. Touch drags can still scroll the table.

A live leaf shares the existing slot address, allocation limit and removal
rules with passive content. Programmatic writes and user interaction follow
ordinary retained state ownership. There is no new per-event acceptance
mechanism, callback, queue type, dispatch stage or retained userdata. Input
consumption stays with the existing control and table routing. Selectable
Radio groups and controls that open portals or edit text have additional focus
and lifetime requirements and are outside this slice.

A general live container would need policies for multiple focusable
descendants, popups, virtual row teardown and nested scrolling. A separate
DataTable boolean event would duplicate the existing value payload and could
suggest unsupported input evidence. Reusing the Boolean notification and a
live-handle address query keeps Button delivery and its wire format compatible.

The production slice covers the additive retained C API, its C example,
and headless interaction and geometry checks. Immediate C continues to use
the existing DataTable cell renderer callback. Python, JavaScript, TypeScript,
Go and Rust have no new builder or address-query wrappers in this slice.
