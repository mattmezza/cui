# SDL pointer and wheel modifier checkpoint

The direct C Plot reducer supports Shift-primary drag and Ctrl-wheel. The
WASM gallery already forwards the required evidence. The SDL host gives
Core the ordered modifier mask for key events, but drops it for mouse
buttons and motion and projects only Shift for wheels. Thus native Plot
cannot recognize these shortcuts even when the viewport is composed
correctly. The retained bridge Plot is a separate point presenter and has
no viewport authoring yet.

| Route | Ownership and timing | Evidence and compatibility |
| --- | --- | --- |
| SDL keyboard | SDL supplies a modifier snapshot on each queued key event. The adapter currently borrows that event while translating it. | Continue forwarding the actual snapshot and using it for keyboard text policy. |
| SDL mouse motion, buttons and wheel | Their SDL event records omit modifiers. Motion can be coalesced, and is flushed before a different event. | Keep a value copy of the latest ordered key snapshot per host. Attach it at translation, including before motion is retained. Clear it on focus loss. |
| SDL horizontal wheel | Shift can redirect a vertical step into an otherwise empty horizontal axis. | Keep Shift behavior, existing wheel units and SDL's signed axes. With Ctrl present, keep the native axes so the Plot zoom chord receives its vertical delta. |
| C Plot reducer | The caller retains viewport state. The reducer handles each queued event synchronously before composition and consumes its owned pan or zoom input. | Keep the event order, scale rules and modifier requirements. A pan suppresses the ordinary Plot activation. The adapter adds no consumption or handler dispatch. |
| Retained and language APIs | Existing wrapper input signatures and Plot options are unchanged. | Native consumers inherit the corrected SDL evidence where their components use it. This does not add retained Plot viewport authoring or foreign event interfaces. |

Reading SDL's current global modifier state during polling could assign a later
release to an earlier queued wheel. An ordered per-host snapshot preserves this
sequence. Before the first supported key snapshot, and after focus loss until
the next one, pointer/wheel modifiers are unknown and the adapter supplies no
modifier bits. Mouse-derived events alone get the snapshot in this slice.
Touch remains on the existing Core contact and gesture path.

First add a failing integration case with real SDL event translation in a
hidden software host. Check routed Shift drag, Ctrl-wheel anchor and consumption,
ordinary wheel, focus loss, wheel axes and pointer motion evidence. Reuse the
existing C reducer tests and Shift-wheel Tabs test for compatibility. Apply the
adapter change without changing C11 public types or borrowing rules. Run via
the private-display wrapper. Physical input-device and GPU acceptance remain
separate.
