# Retained Dialog and AlertDialog styling

The immediate composition resolves a panel and six slots from
`cui_dialog_refinement_v1`. Retained C already uses that composer for both
modal kinds. It supplies a centered Footer for AlertDialog but offers no
application refinement and no conditional panel shadow target.
Retained Popover already exposes a copied appearance and a `POPUP` target.

| Layer | Current ownership | Proposed retained projection |
| --- | --- | --- |
| Panel | The composed surface owns a portal and the painted modal box. | Copy masked fill, border, width, radius, padding and gap into the existing resolver. |
| Named slots | The outer containers belong to the composer. Named children keep their own layout and paint. The composer paints fallback Title and Description. | Copy the same slot fields. Padding, gap and alignment affect the slot's composition. Font size and foreground apply to fallback text. |
| Footer | It composes live Buttons and may apply an independent named container gap. AlertDialog centers its Footer by default. | Keep the centered default unless the owner requests an alignment. Keep an explicitly configured container gap. |
| Shadow | The panel box already has an immediate Core paint identity. | Reuse the retained `POPUP` capability and existing bounded copied shadow lists. Apply only to the submitted panel. |
| Open and close | The existing modal reducer updates focus and queues its typed actions and completed close. | Setting and clearing paint never participates in input dispatch or changes the queue. |

## Scope and compatibility

Add a checked fixed-layout refinement record with explicit numeric
`0xRRGGBBAA` colors and six slots in the same order as the slot-creation
roles. Translate to the immediate record and reuse its validation. Copy
the validated value into the existing optional composition storage. NULL
with size zero restores theme defaults. The call requires an existing
composition configuration and works while closed or open. Failed setters
leave the previous styling. Layout and event wires stay compatible.

The existing POPUP shadow role gains conditional capability on composed
Dialog and AlertDialog. This role represents the modal panel across its
supported retained mount paths. Layers survive close and reopen. Explicit
empty layers suppress panel shadows. Reset removes the override. The
default composed modal currently has no shadow. Clearing composition while
closed clears the panel styling and shadow configuration. Legacy implicit
modals keep their existing paint contract.

The application can style named Buttons through the existing Button API.
No slot typography cascade, backdrop styling or foreign-language convenience
setter is introduced. The existing generic shadow API can probe the new
role at runtime.

## Approach

Reusing immediate refinement keeps dimensions, validation and placement
consistent. Extending existing layout options with colors would either
change their public record or add a second resolver. Per-child style
mutation would bypass built-in fallback labels and shadow identity. Using
the painted panel ID after successful submission keeps the backdrop and
the shadow independent. Before-frame-only setters preserve the existing
retained owner and queue timing.

Verify default and authored geometry and paint, invalid updates,
reset/removed lifetimes, zero-count shadow suppression and both modal
types with existing focus and typed-action regressions. Provide a runnable
retained C recipe with no desktop display requirement.
