# Retained typed Slider palette checkpoint

Immediate typed Slider accepts the owned palette resolved from any of the
four CUI skins, 38 named source presets, or app colors. Retained typed
Slider currently takes the app theme's palette on every frame. It also has
independent Draw V2 phase overrides, which cannot configure the palette's
ring or the relative track and fill colors.

Add `cui_bridge_slider_set_palette_v1` for retained typed Slider handles.
Copy a validated `cui_slider_palette` between steps. NULL restores the
app theme. Use the existing Styled presenter and its layout, motions and
disabled-thumb policy. Existing phase-specific brushes override the
corresponding palette surface when Draw V2 backgrounds are enabled.

Solid palettes work in either frame format. Use the actual negotiated
Draw V2 support when the thumb is a gradient and the frame enables
backgrounds. A V1 frame or a V2 frame with backgrounds disabled paints
the first authored stop as a solid thumb, and retains the original
gradient for the next compatible frame. An admitted V2 frame with
insufficient support reports the existing presenter error.

The copied palette is paint state. Setting, clearing or failing validation
does not revise request authority, reset focus or motion, or enqueue work.
The palette survives value and model changes, and is retired with the typed
node. The legacy scalar Slider and language builders keep their existing
routes. The optional retained override does not change shared theme,
ownership or input delivery.

Verify palette copying, preset gradient paint and palette replacement in
the software Draw V2 and V1 paths, disabled thumb omission, per-part
override precedence and acceptance of an already copied request receipt.
Keep the existing typed Slider examples and generated references current.
