# Scrollable DateTime popup in C

The retained DateTime picker currently shrinks Calendar cells in short windows,
omits presets, and disables the trigger if the remaining controls cannot fit.
The original immediate Styled functions reject an undersized viewport before
changing state. Base callers own popup layout. All three use the same reducer,
including modal focus, preset routing, applied value callbacks, and popup edges.

Add an opt-in immediate Styled entry point with a borrowed scrollbar style.
Use it by default in retained C through the existing per-node scrollbar setter.
Keep Base and the original immediate entry points compatible. The new route
fits Calendar width down to its existing minimum cell size and preserves the
configured number of months, time controls, and presets. When height is the
constraint, use a vertical Scrollable inside the existing popup, with a clipped
body and an independently styled scrollbar. Keep the standard invalid-viewport
policy when an interactive viewport or the minimum width is unavailable.

The existing scroll owner reduces wheel, touch, and scrollbar input. Use the
last completed content layout to refine the scroll range after the first open
frame. Reveal newly focused popup controls and recheck focus when the available
height changes. Ordinary scrolling can move the active control out of view.
The new presentation includes presets in its Tab sequence at any height.
Reopen at the top before revealing the initial Calendar focus. Keep private
scroll state in a bounded context sidecar for the open, overflowing popup.
Scrolling changes geometry without producing civil value or lifecycle events.

Shrinking cells indefinitely would make calendar targets unusable and still
leave fixed time and action rows. A second modal or separate action scroller
would split focus and make dates and time less discoverable in small windows.
Reusing the bounded Scrollable keeps ordering and child semantics in one popup.
There is no new dispatch, persistent callback, public state layout change, or
foreign-builder expansion.

Verify short and full-height transitions, wheel and touch clipping, keyboard
reveal, scrollbar visibility overrides, preset activation and event order,
invalid viewports, and the original immediate compatibility path. Exercise the
new API from the gallery and a compilable copied example.
