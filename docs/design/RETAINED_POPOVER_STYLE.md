# Retained Popover panel style

The [pinned Popover](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/popover.rs)
applies panel refinement over themed paint or a bare surface. It styles the
trigger container independently. Immediate C already has appearance and
paint refinement in `cui_surface_options`. Retained C switches to the themed
paint when configured for anchor placement, with no way to apply those
refinements from C.

Expose copied panel appearance, fill, title color, border, radius and padding
in retained C. Use the existing immediate C refinement validator and painter.
With no override, placement still chooses the default appearance. Explicit
appearance can choose legacy, themed or bare with either placement. Reset
placement and paint independently. The trigger is an ordinary separate node
and keeps its existing styling. Title color is scoped to the built-in panel
title. The description and child controls keep their own colors.

Expose a conditional Popover popup target in the shared retained shadow API.
Use the explicit POPUP role. MAIN keeps its previous capability response so
older bindings never receive an unknown canonical role from a known request.
Accept the existing eight-layer CSS-style
descriptor, including explicit shadow radii. Install it on the actual panel
portal after the themed painter, and only in a frame that submitted the
panel. Empty clears inherited shadows. Reset restores the chosen appearance's
default. Keep the arrow's existing background, outline and separate paint
contract. No shadow changes hit bounds.

A new configuration version combining placement and paint would force callers
to replace unrelated state. An outer bridge box would paint in the normal
layout tree and miss the portal. Use a separate owned value for appearance and
the existing target-list storage for shadows. Each can be authored before
opening. Failed validation or allocation preserves the previous value. No
event is emitted on authoring, and admission, focus, close results and callback
timing stay on the current paths. The public bridge ABI and older functions
remain compatible. This slice covers direct C. It does not add language
builder methods, general style refinement, transitions or platform semantics.

Verify legacy and positioned defaults, appearance-only and target-only
updates, independent resets, input and close results, atomic validation and
allocation failure, fully omitted panels, mixed shadows and explicit empty
lists. Use the already submitted panel geometry and draw list to verify
casters, title/fill/border/radius, inset of body content and arrow fill.
