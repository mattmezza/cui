# Retained C Sheet configuration

| Route | State, results and callbacks | Timing and ownership |
| --- | --- | --- |
| Immediate C Sheet | Caller owns `cui_surface_state`. Options cover edge, size, resize, dismissal and motion. Optional `decide` receives a close request and may veto it. `on_close` observes the resulting close. `cui_surface_take_result` consumes the result latch. | Close approval runs in submission. Successful close and focus restoration can be deferred until exit finishes. Callback users follow the [surface lifetime contract](../SURFACE_EVENTS.md). |
| Retained Sheet | Bridge owns the same state. An application opens or requests close with `cui_bridge_set_open`. Body children remain ordinary retained nodes. The bridge paints the default left-edge Sheet and queues one Close result. | The bridge submits children inside the Surface body, takes the close result during the step and copies the owner handle and scalar result into the shared FIFO. Public pollers consume the record after the step. There is no retained Sheet close veto. The existing `bridge_components` regression covers default open and close. |

Add `cui_bridge_sheet_configure_v1` for a closed Sheet. Like the retained
Dialog and Popover configuration APIs, it copies a versioned, fixed-size C
record. `edge` selects one of four positions. `thickness` sets logical width for
Left/Right and logical height for Top/Bottom. Zero uses the Surface defaults.
Flags independently suppress the resize handle, Close button, Escape dismissal,
outside dismissal or motion for a reduced-motion host. `animation_seconds`
selects the ordinary Surface transition, with zero preserving immediate
opening and closing. Reset with size zero and `NULL`. Configuration or reset
clears the previously dragged thickness. Invalid requests preserve the prior
record. The bridge owns one bounded record per configured Sheet.

Reuse the existing Surface layout, dismissal, input and focus path. Retained
Close remains a notification of the completed close. During exit `get_open`
remains true, and polling does not finish the exit or repeat the event.
Opening a configured Sheet that is already opening or open cancels a pending
programmatic close and keeps progress. Opening during exit reverses through the
existing Surface path. The bridge adds no callback, queue kind or event payload.
Removing a Sheet follows existing tree removal and does not enqueue a Close.

An open Sheet has live geometry and modal capture. Closed-only configuration
avoids remapping a held resize handle, changing axis during motion, or creating
new focus or ordering rules. Reusing generic width and height setters alone
would leave position, motion and dismissal unaddressed. New appearance
and child-region APIs can be reviewed independently.

The scope is retained C with a runnable example. Python, JavaScript,
TypeScript, Go and Rust keep their existing default Sheet APIs and Close
delivery. Dedicated builders for these options are follow-up. The immediate C
and gallery paths already use Surface options directly.

Verify all four edges, bounded sizes, resize suppression, dismissal controls,
copied configuration, rejected updates and reset. Exercise queued Close across
entry, exit, reversal and reduced motion, retain legacy coverage, and check
removal and child input during exit. Native automated tests use private Xvfb.
