# Retained DataTable Input cells

A retained DataTable uses the row key and the zero-based source column to
identify a cell across sorting, column moves, and keyed refreshes.

| Surface | State and payload | Timing and lifetime |
| --- | --- | --- |
| Immediate DataTable | The model and table state belong to the caller. The renderer callback can submit an Input with caller-owned edit state. | Runs during cell submission. The caller manages state and observes the immediate APIs. |
| Retained matrix and passive slots | The table copies the matrix text. A passive slot replaces painted content. The table owns its selection state and sends copied table notifications. | Table requests and notifications use the existing step and queue ordering. Missing cells do not submit content. |
| Retained cell Button and Boolean controls | The keyed child owns its action or checked state. It uses the existing Button or Boolean notification contract. | Child submission queues records during a step. Live addresses survive suspension. |
| Standalone retained Input | The child owns its draft, selection, and editing history. Change reports applied text. Opt-in Submit copies the text at each Enter and any available keyboard evidence. | Each Submit queues in dispatch order. At the end of Input submission, one Change summarizes any applied edits and carries the final value. Both share the retained queue. |

Add a native C factory named `cui_bridge_data_table_cell_input_create_v1`.
It returns a regular single-line Input. Its key supplies the accessible name. Its draft, placeholder, size,
read-only mode, shortcut configuration and notifications use the same
interfaces as a standalone Input. The existing address query also accepts
this child. It returns the original row key and source column even while the
field is suspended. One slot per address and the existing bounded slot count
apply to all factories. Failure leaves the output handle unchanged.

The keyed child owns its draft. A keyed refresh can replace matrix text
without resetting the draft. The matrix supplies the parent grid cell's
accessible name and is painted when the field is absent. Applications apply
any durable model edit after a step using the copied Submit snapshot or the
applied Change, choosing one path for each side effect. Programmatic writes
raise no event. The existing queue supplies copied payloads and the usual
poller capacity rules. There is no new acceptance decision, propagation
stage, snapshot type, or retained callback userdata. Removing the child or
destroying its app uses the existing retained lifetime and thread rules.

The field centers vertically and fits within the padded cell. Positive
authored width and height cap the dimensions. It starts at XS and fills the
padded width by default. Submit the field only when its entire edit box can
fit in the visible column pane and body viewport, so that focus, caret and
IME geometry do not attach to a partially visible edit surface. A pane that
is too narrow shows the matrix value until the field fits. Loading, missing
keys or columns, positional snapshots, and clipping suspend the field and
retire its focus and composition through the normal omitted-widget path.
The draft remains live. Read-only mode keeps focus and selection available.
A disabled field retains its role and shields its grid cell from pointer
activation on the field. Table scrolling is independent. The textbox has its
own accessible name and focus action. Editing does not select its grid cell.

A dedicated DataTable edit event would duplicate the existing typed text
payload and create a second submission path. An editor represented as a
passive label could not receive native text input, focus, or selection.
A general interactive container could address additional controls but
requires policies for multiple focus targets, popups, and nested scrolling.
Keep those policies independent of this single-line leaf.

The implementation slice covers the additive retained C factory, typed
queue use, input and geometry tests, and a runnable C inbox. Existing
standalone Input and table behavior is exercised alongside the new path.
Immediate C continues to use its existing renderer callback. Python,
JavaScript, TypeScript, Go, and Rust have no new Input cell builder or
address-query wrappers in this slice.
