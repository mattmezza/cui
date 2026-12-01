# Palette ColorPicker in retained DataTable cells

| Path | State and lifetime | Input and events |
| --- | --- | --- |
| Immediate C | The caller owns the inline picker or palette state. | The original inline change and palette callbacks keep their timing. |
| Ordinary retained ColorPicker | The node owns applied RGBA. A palette configuration adds a copied palette and a session-owned hex editor. NULL restores the inline picker. | Change, optional lifecycle and Commit use the existing queue and preserve source evidence. |
| Retained Notification palette | A nonmodal portal leaves the card Close and trigger accessible. The applied color survives card exit. | An outside press keeps its target and focus. Omission retires the popup without dispatch. |
| Keyed live DataTable cell | A Row owns its child controls through sorting, clipping and data refresh. The existing stable address and slot limit apply. | Child events are independent of data-table selection. Bounded picker sessions are retired when their cell moves or becomes unavailable. |

## Additive contract

The existing live-cell Row accepts a ColorPicker child. It starts as an XS
palette trigger with the default swatches. The ordinary inline picker
requires several stacked controls and has no fitting presentation in a
32-pixel body row. A separate cell factory would duplicate the picker API
and make it harder to compose it beside other actions. The default palette
uses the existing retained popup state and bounded node lifetime.

Use the existing RGBA, visual size, design size and palette APIs. NULL
restores the cell's default palette instead of mounting the inline
presenter. Replacing the palette on a cell retires its session silently,
so an old swatch event cannot address a new color. Existing standalone and
Notification setters keep their behavior. The cell width caps the trigger
where that limit is known. The panel can extend beyond the table, with a
vertical band that leaves the trigger hit-testable. Reuse the nonmodal
palette for outside presses, trigger toggle, Escape, swatches and hex entry.

Omission, clipping, disable, loading, movement of the visible cell and
containing surface close retire the session without changing RGBA or
dispatching a user event. A fresh open uses the committed value. The
existing queue delivers Change, lifecycle and Commit in their existing
order. A live picker handle resolves its keyed address. No new binding
authoring API or input dispatch architecture is needed here.

## Verification

Exercise default and replacement palettes, closed trigger fit, touch and
keyboard, accessibility swatch selection, outside click-through, a real hex
draft, stale input during row motion or omission, and reopen from committed
RGBA. Verify the app does not select a cell when a picker commits. Run the
retained C example with the same typed payloads, and keep standalone,
Notification and composed-surface regressions.
