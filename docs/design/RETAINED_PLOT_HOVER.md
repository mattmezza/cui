# Retained Plot hover checkpoint

The retained C numeric Plot projects at most 256 copied points. Activation
uses the last successful press and release geometry. Keyboard inspection
uses source order. The immediate Plot already offers a host-driven,
customizable tooltip via `cui_plot_element`.

Add one optional retained C setting, `cui_bridge_plot_set_hover_radius_v1`.
The radius is in logical pixels, with the same range and tie rule as pointer
picking. Zero disables it. Keep the setting across numeric viewport edits.
Clearing the viewport retires the setting with the other viewport options.

Draw a marker and a compact coordinate badge for the nearest visible point
under the mouse or pen. Use Core prepaint for the current bounds,
occlusion, and modal scope. Keep the commands inside the visible data
rectangle. Insets, resizing, panning, and point replacement take effect in
the frame that paints the dots. Hide on pointer leave, touch, disabled or
inert submission, and while a pointer is captured. Constrained regions can
paint the marker alone.

Use the same projection and distance rules as picking. The small prepaint
payload borrows the bridge-owned points until the end of the step. It copies
the scales and colors. Only primitive paint and copied text go to the renderer.
The pass reserves six commands and uses no extra retained point array. Hover
needs no timer, callback, keyboard focus, input consumption, or queued event.
It does not change the keyboard inspection cursor or point-pick history.

Using the historical pick snapshot would lag behind model changes, resize
and zoom. Requiring a pick radius would couple appearance to input routing.
Current-frame prepaint gives hover an independent opt-in and preserves the
existing event contract. Custom marks and tooltip content remain available
through immediate C. This slice covers the built-in retained coordinate
badge, with custom retained content and touch long-press left open.

Verify the actual marker and text commands, nearest and tie rules, resize,
changed and offscreen points, active capture, disabled and modal scope,
mouse and pen hover, touch rejection, and pointer leave. Keep the same
runnable C example and generate the API references after implementation.
