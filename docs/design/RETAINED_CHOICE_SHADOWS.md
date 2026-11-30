# Retained choice shadow targets

| Owner | ROOT and MAIN | POPUP |
| --- | --- | --- |
| Select, Combobox and Menu under the ordinary Row/Column tree | The trigger or text-entry frame | The open list or menu panel |
| DropdownButton under the ordinary Row/Column tree | The box around the split control | The main menu panel |
| Dedicated retained Select in a keyed DataTable cell | The fitted trigger | The open options panel |

Expose the existing semantic target roles on these paint paths. ROOT and MAIN
refer to the same control box. POPUP describes the conditional panel and reports
capability before that panel opens. Apply shadow records only to boxes submitted
in the current paint frame. A missing control or popup during measurement,
virtualization, clipping or suspension leaves the record available for the next
paint. Trigger and popup reset independently. Existing root APIs retain their
allowlist. The API allocates one bounded part record for a popup and reuses the
existing root storage. It introduces no public types or ABI changes.

The split control uses its existing outer box as the caster. Independent split
halves, submenu panels and Settings field routes require their own capabilities
because they use different owners. Keep all choice state and event admission
unchanged. Placement, focus, IME and selection use the original reducers.
Keep the existing rule that renderer failure does not roll back accepted input.

Deriving paint IDs in the application would expose private bridge details.
Adding shadow state to the choice models would make every consumer carry it.
A private current-frame query can qualify existing box identities without
changing model size, drawing order or visibility. This also handles a prior
open model during a frame in which a popup cannot be laid out.

Verify independent bounds, copied input, reset, closed and reopened panels,
pointer and keyboard outcomes, measurement and omission. Preserve legacy
setters and verify the fitted Select through DataTable suspension.
