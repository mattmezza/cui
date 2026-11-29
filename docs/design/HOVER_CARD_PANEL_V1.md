# HoverCard panel appearance in immediate C

The [pinned HoverCard](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/hover_card.rs)
uses the Popover content recipe. Its appearance flag removes the default visual
styling and the content wrapper accepts refinements. Its trigger and state
construction are separate from panel styling.

The [dismissal audit](HOVER_CARD_DISMISSAL_RELATIONSHIP_AUDIT.md) records the
desktop and tap reducers, input routing, event order and callback lifetimes.
The immediate C panel currently applies the legacy theme surface, border,
padding and radius on every admission. Intrinsic sizing uses the same padding
in the portal and the clipped inner content box, with a measured follow-up
when the fitted height moves. There is no explicit panel appearance binding.

Add `cui_hover_card_presentation_v1` and `cui_begin_hover_card_present_v1`.
The record opts into shared Popover appearance and refinement and carries
the existing input and release policies. Use the already validated light/dark
popup recipe, explicit overrides and bounded DROP/INSET layers. Refined padding
will affect both intrinsic measurement and child width. Keep the panel clip on
all appearances. Source and explicit foreground values become scoped text
defaults for participating children, including Label. Bare and empty legacy
presets preserve inherited defaults unless an explicit override is supplied.
Arbitrary children still own the styles their APIs take explicitly.

A NULL record and a zero record use the legacy desktop path, with no new
paint. Resolve and validate the recipe before reading or updating interaction
state or contact storage. Layout and shadow submission inherit the existing
Core capacity behavior. Copy values during submission. Keep the same public
state layouts, trigger relationship, composed children, callback timing,
result semantics and release rules. No styling change dispatches a lifecycle
event. Only actual model transitions trigger the existing borrowed observer.
The standalone distribution will include the shared Popover implementation.

An application can apply shadows by panel ID, but that cannot give the sizing
code the authored padding or supply the bare and themed recipes. Copying the
Popover defaults into HoverCard would create two public contracts and diverging
renderer behavior. The new presentation entry point forwards to the existing
reducer and shares the tested recipe. Keep anchor geometry, advanced focus
ownership and native semantic state as separate slices.

Validate with a strict Linux headless build, legacy and styled state and
placement cases, clipping and content reflow, copied shadow layers, scoped
foreground and result/observer behavior. Add gallery examples with copyable
C and verify the actual browser draw list. Existing bindings keep their
current surface and no retained workspace is added to this API.
