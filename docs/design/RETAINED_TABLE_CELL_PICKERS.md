# Pickers in retained Table cells

| Path | State and lifetime | Input and events |
| --- | --- | --- |
| Immediate Table | Application code owns content and picker state. | Immediate submission keeps its current timing and dispatch. |
| Retained Table live cell | The Table owns a bounded Row or Column under the cell. | Controls submit their own interactions. Select, Combobox, Menu and DropdownButton already use nonmodal portals and retire on explicit ancestor Scrollable movement or cell size changes. |
| Retained pickers | Each node owns its selection or color. A calendar owns its navigation and time draft. A palette owns its copied choices and temporary hex edit. | The ordinary typed value queue reports committed changes. Opt-in picker lifecycle and color preview notices carry the source evidence available from Core. |

## Contract

Allow DatePicker, DateTimePicker and palette ColorPicker under the existing
live cell factory. The controls remain clipped to the cell. Their nonmodal
popups use the host viewport and the existing inline picker placement rules.
Callers can choose a trigger width and cell size that leave room for a Clear
button or date entry. Default ColorPicker uses the bounded palette path in
both Table kinds. Passing a null palette configuration restores its defaults.

Use the existing cell suspension rule on a known move or resize. A popup with
an unavailable anchor retires silently. Committed values survive retirement.
Transient calendar digits, hex edits, and focus ownership follow the existing
picker retirement rules. Escape and outside activation preserve the usual
focus routing. Keep immediate and keyed DataTable behavior compatible. This
slice adds no ABI vocabulary and does not extend language wrappers.

Picker-specific factories would duplicate the live cell authoring path.
Reusing the existing nonmodal presenter keeps calendar controls, typed event
ordering and payload ownership consistent. A general layout prepass and
arbitrary nested viewports remain outside this change.

Verify ordinary date selection, time edits, the palette choice and lifecycle
queue, and retirement with queued input. Run the DateTime example headless in
a static Table alongside its existing standalone and keyed DataTable modes.
