# Retained Sheet footer composition

| Route | Ownership and events | Timing and lifetime |
| --- | --- | --- |
| Immediate C Sheet | The app owns the state, scrollable body content and optional footer. `cui_surface_footer_begin` moves subsequent children to the fixed lane. | Footer controls use their own callbacks. Sheet close policy and completed result stay with the owner and can be deferred by the exit animation. |
| Retained Sheet | The bridge owns the Sheet state and child tree. Direct children are submitted inside the scrolling body in creation order. | The shared queue copies ordinary child events and the Sheet's completed Close. No way to place a retained action outside the body. |

Add `cui_bridge_sheet_footer_create_v1`, a single named Row under a Sheet.
Create or remove it between steps. Use ordinary retained operations to add
children and configure the Row. An empty footer reserves no space. Submit all
direct body children first and the footer afterward, independently of when the
footer was created. The same native `cui_surface_footer_begin` holds it outside
the scroll clip. The Row uses a normal retained handle and node-capacity slot.
A failed factory leaves the output and the existing tree undisturbed.

The footer is a layout region. An Apply Button queues its ordinary Click. An
app can validate form data and call `cui_bridge_set_open(..., 0)` while handling
that Click after the step. The resulting Sheet Close is queued after the exit
completes. No borrowed callback, special Button role, implicit close, or new
record changes existing dispatch. During exit the existing Sheet policy blocks
footer input. Removing descendants or their footer follows normal stale-handle
and omission behavior. No retained event is synthesized on removal.

A second arbitrary positioning API would require clients to know where the
body clips and keep footer hit tests and accessibility order in sync. Implicitly
pinning the last row would change existing layouts. The explicit factory keeps
existing direct children in the body and follows the named composition used by
retained Dialog. Full named title/header customization remains independent.

Retained C owns the new factory. Existing language builders continue to expose
their standard Sheet and child controls. Dedicated footer factories in those
builders are follow-up. The browser preview uses the existing immediate C
footer and includes it in its copied source.

Verify a long body with bounded scrolling, a stable footer action, normal Click
ordering followed by one completed Close, suppression during exit and removal.
Check legacy direct children, uniqueness, and recreating a removed footer.
Verify the actual WASM preview over a scrolled body in headless Chromium.
