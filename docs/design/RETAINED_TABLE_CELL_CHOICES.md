# Choice controls in retained Table cells

| Existing owner | Input and state | Payload and lifetime |
| --- | --- | --- |
| Static Table live cell | The application owns the row and the cell's accessible name. The retained Row owns ordinary in-flow children, reduced during submission. The cell clips child hits. | Children queue their ordinary typed values. No keyed DataTable address or table-selection change. |
| Select and Combobox | The bridge retains the selected Item and Combobox text. The popup uses the last completed anchor. A disabled or omitted anchor cannot activate. | Select queues its Item selection. Combobox queues distinct query and selection records. The queue copies the normal payload. |
| Menu and DropdownButton | The bridge retains the last successful Item. The ordinary inline mode uses nonmodal popups. Escape or a command returns focus to the trigger. | The copied Menu command identifies the Item and carries available input evidence. The split primary action keeps its ordinary Click. |

Admit all four choice kinds in existing live Table cell Rows, including structural
descendants and heading cells. A choice owns only Item children, and those Items
accept no nested content in this slot. The same child kinds work in bound C
commands and owner settings. Fit the trigger to the cell and use ordinary nonmodal
popup drawing, selection, dismissal and focus rules. Keep passive slots, cell
names, grid layout and keyed DataTable behavior. No public record or wire change
is needed. Foreign Table builders retain their current authoring surface.

Retire a popup if its anchor is disabled, omitted or fully clipped. If an
enclosing retained Scrollable moves during submission, suppress the cell's
queued choice input for that frame before rendering. Apply the same rule when
the current cell changes size. Re-admit the closed trigger using the completed
layout. Existing prior-paint input semantics still apply to arbitrary sibling
reflow. Avoid a second layout pass or a private copy of the event protocol.

Check actual pointer and keyboard selection, Edit query changes, typed commands
and split activation, focus return, moving or disabled triggers, stale popup
input and paint outside the cell clip. Add a choice to the runnable review
queue. Date and color pickers use separate civil-value, field or palette
contracts and are outside this slice, as are nested viewport nodes.
