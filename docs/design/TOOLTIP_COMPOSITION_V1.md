# Tooltip content composition in C

The pinned [Styled Tooltip](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/tooltip.rs)
lays out text or caller-built content beside an optional key binding. It uses
the theme's popover foreground and background. Its Root-managed delay, position
switch and transition system are separate from the content row.

| Current path | Ownership and timing |
| --- | --- |
| `cui_hover_update` | Caller owns the state. One reduction updates pending and open state from hover, focus, Escape and elapsed time. |
| `cui_tooltip` | Updates the policy, places fixed-size text using preceding trigger bounds and adds a description to the submitted trigger. The result reports panel admission. |
| `cui_tooltip_events` | Synchronous final-model observation after submission. One optional transition, with UNKNOWN source and an eligible frame. Handler is borrowed only for the call. |
| Retained and language builders | Existing text routes keep their current scope. |

Add `cui_tooltip_present_v1` to `cui_hover_events.h`, using the same
`cui_hover_options`, `cui_hover_state`, `cui_hover_handler` and
`cui_hover_event_result`. A by-value presentation descriptor supplies literal
body text or a synchronous passive content callback, an optional literal
shortcut and an accessible description. The description defaults to the body
text for literal content and is required for custom content. Applications can
use the existing Kbd formatting/lookup API to prepare that shortcut. Its text
is visual. Applications can include the shortcut in the accessible description.

Reuse the existing Tooltip reducer, placement and trigger description handling.
Reuse HoverCard's private fit-height storage and post-layout remeasurement.
A positive width supplies the desired width. At zero/nonpositive width the
literal path measures its text and shortcut up front, with a cap of 256
logical pixels. Custom content starts at that cap unless the caller supplies a
width. Clamp width to the viewport. A nonpositive height fits content and
observes the existing positive `max_height` cap. An explicit height opts into
the existing viewport-clipped fixed sizing. Build a centered row when the
shortcut and body can share the width. Stack when less than 64 pixels would
remain for the body, or less than the full width of a shorter literal body. Wrap within the available width. The application owns
styles and wrapping for its own children.

Paint with popover theme colors, a bounded border and inset, and scoped text
defaults. Keep the custom child subtree inert so visual composition introduces
no focusable controls, input or duplicate child semantics. Existing panel
admission, trigger description preservation and legacy global Escape retain
their meaning. The content callback is called synchronously only when the
panel is admitted, including passive layouts that allow the panel to be
composed. It is borrowed, must balance child boxes and should only submit UI.
The observer runs after composition and applies the existing eligible-frame
and reentry restrictions. Invalid descriptors fail before policy mutation.
No dispatch or Base reducer change is needed.

A generic retained builder or a managed per-window overlay would impose new
ownership and omission rules. A text-only suffix would miss arbitrary
decorative composition. This facade keeps opt-in composition in immediate C.
Existing Tooltips, HoverCards, event wrappers, defaults and layouts retain their
behavior. Managed switching, motion, custom layer order, physical accessibility
and language-builder authoring remain separate and must be tracked explicitly.

Check actual themed paint, text/hint layout, narrow stacking and intrinsic fit,
passive composition and borrowed lifecycle ordering. Include invalid setup,
disabled/focus/Escape, source metadata and copied gallery usage. Keep legacy
regressions. Test the WASM preview through focus and pointer input.
