# DatePicker Escape ownership and popup lifetime

The shared DatePicker gives the active picker two Escape stages. The first
returns the month or year chooser to days, and the next closes the popup.
Composed DatePicker actions and DateTimePicker have another boundary: when
the popup closes or the selector changes through Escape, their submitted
preset, scoped Delete and time targets cannot carry into the new state.

The selector prepass currently reacts to any matching Escape, including
consumed keys. The composed reducers independently retire previous popup
targets on every Escape in the frame, including repeats and keys the popup
does not accept. This can suppress a valid preset or time edit even when
the same popup and view remain open.

Use the routed scope ID, dispatch flags and consumption for selector Escape.
Keep multiple accepted keys from the same snapshot at that stage. Restore
the visible month toggle if it opened the month view, or the year heading
for the year-led chooser, matching standalone Calendar navigation. Capture
only actual withdrawal, trigger toggles and selector Escape as reasons to
retire the previous popup targets. The shared trigger pass already observes
these transitions. Calendar activation after that pass keeps its existing
action ordering and confirmation rules.

This is an internal reducer correction across Base, Styled and retained
paths. Public types, state ownership, callback ordering and binding
allowlists stay compatible. Popup lifecycle events continue to describe
actual open-state edges. Native tests cover delivered and ignored Escape,
focus restoration and retained eligibility. The WASM DatePicker exercises
the behavior with keyboard input.
