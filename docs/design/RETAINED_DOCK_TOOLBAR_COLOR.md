# ColorPicker in a retained Dock toolbar

| Route | State, dispatch and ownership |
| --- | --- |
| Immediate C Dock toolbar | The app submits the picker in the active panel's synchronous toolbar callback and owns its state. Ordinary ColorPicker results and handlers run during submission. |
| Retained C bounded ColorPicker | The bridge owns the committed RGBA, editor and copied palette. An admitted selection queues Change, then the optional Lifecycle and Commit records. Polling the shared FIFO after the step copies records and text to the caller. |
| Retained C Dock toolbar | One Row belongs to a direct Dock Item. Only active, visible panels submit their toolbars. The bridge already suppresses stale editing or popup input during layout transitions and retires popups with omitted anchors. |

Admit ColorPicker beneath the existing toolbar Row. Reuse the palette-only
default and nonmodal portal used by constrained Table cells. The portal
belongs to the picker's visible trigger. Use the picker value, sizing and
popup-config setters on the owner thread between steps. A null config
restores the theme palette. The app can opt into the unchanged typed popup
records. Panel movement, tab switches, clipping, disabling or palette
replacement retire the popup silently. The committed value survives.
Escape and outside presses retain the ordinary inline popup focus policy.

The inline saturation and hue editor needs vertical space and remains in the
panel body. A toolbar-specific value model or event stream would duplicate
the existing picker contract. The change adds an eligible child kind to the
retained C toolbar and changes no dispatcher or ABI layout. The five language
builders keep their current Dock subset.

Verify the existing ordinary, Notification and Table picker tests alongside
a Dock scenario that exercises touch, keyboard and targeted accessibility,
including FIFO order, draft retirement, focus, and copied configuration.
Demonstrate the committed color in the Reports workspace.
