# Retained Notification card shadows

This checkpoint proposes an extension to the existing retained shadow target
API. The emitted card is a portal in a shared Notification stack. The tree
node has no private outer box. The immediate C API already names the card
with `cui_notification_part_id`. Its stack scope and logical ID are separate
from its retained node handle. [Compound shadow identities](COMPOUND_SHADOW_PARTS.md#future-bridge-mapping-main-is-not-automatically-root)

## Ownership and timing

| Route | Identity and storage | Paint and events |
| --- | --- | --- |
| Immediate Notification | Caller owns entries. Descriptors borrow their strings, callbacks, and user pointers. The existing Settings policy selects a default shadow. | The stack advances and submits cards in order. Legacy shadows use separate portals behind the card. Source shadows attach to the open card box. |
| Retained Notification | The bridge owns the node, opens an entry with logical ID `{1, node_id}`, and records the node as the entry's private user pointer. The entry borrows from that node until removal. | The bridge submits one stack after the retained tree. Click and completed Close queue their existing owner events. Children use their own handles and records. |
| Closed or hidden card | The retained node can exist before the entry or after its exit completes. The stack can omit an entry or submit its box for layout only. | The shadow is conditional on paint. Inert ending cards retain their paint until the exit fade finishes. Capability does not report current presence. |

The existing immediate shadow and compound-part fixtures cover the default
rendering and owner identities. The bridge action and composition fixtures
cover mouse, touch, keyboard, accessibility, close timing and child removal.
[Immediate fixture](../../tests/unit/test_notification_shadows.c)
[Retained fixture](../../tests/unit/test_bridge_notification_action.c)

## Proposed contract

- Append `CUI_BRIDGE_SHADOW_CARD` to the existing V1 roles. For a retained
  Notification at the app root or under Row/Column ancestors, `MAIN` and
  `CARD` refer to the same slot. Discovery reports canonical `CARD` and
  `CONDITIONAL_SUBMISSION`. `ROOT` remains unsupported for Notification.
  The old six-root setters and reports keep their existing scope.
- Reuse the same copied mixed DROP/INSET style value and allocation path.
  An authored list replaces the card's default shadow. An empty list
  suppresses the default. Reset restores the configured default. Styles
  survive dismissal and reopening and are freed on node removal or reset.
- Supply the internal Notification painter with a private style provider.
  It reads the current retained entry's owner during submission and copies
  the stored layers into a bounded frame-local record. The painter suppresses
  either default shadow route for that card and attaches the override to the
  actual card box at its resolved animated bounds. It scales custom shadow
  alpha by the card's current transition and stack visibility, once, using
  the same opacity conversion as the card surface. Core still applies
  ordinary ancestor opacity. The authored caster radii affect the shadow.
- Omitted, fully hidden and layout-only cards retain authored values without
  a paint target lookup. A card fading out can still paint with scaled ink.
  An invalid replacement or allocation failure preserves the previous value.
  A paint submission failure takes the existing bridge frame-error path.
  Accepted input reductions and queued events keep their timing.
- Keep C wire record sizes and immediate structs stable. Bindings extend
  their existing typed role enum and capability helpers. Old providers
  still accept the old role values. Before using the new role with an old
  shared provider, consumers can query Notification `MAIN` for support.

## Alternatives

- Styling the retained node ID would miss the shared portal. Styling the
  stack would change sibling cards. Both routes would hide which box owns
  the effect.
- A post-stack setter can attach extra layers but cannot suppress the
  separate legacy shadow commands. A per-card override at the point where
  the default is chosen handles both existing policies and the explicit
  empty-list case.
- A new public style struct could also expose card fill, border, content
  and Close styling. Those need their own precedence and part rules. The
  existing target and shadow value can deliver card shadows with an additive
  enum and no new public function.

## Review slices

| Slice | Verification |
| --- | --- |
| C target and painter | Compare actual card draw commands with defaults and explicit suppression. Verify independent sibling cards, animated and hidden paint, current bounds, alias/reset, copied ownership, removal and invalid input. Retain immediate and bridge event regressions. |
| Language bindings | Verify the typed role, capability query, empty and reset operations, and older-provider behavior for Python, JavaScript, TypeScript, Go and Rust. |
| Remaining card styling | Define and verify surface fill, border and Close/content part composition separately. System notification appearance remains host-owned. |

## Implemented paths

The C target and all five binding facades use the existing V1 getters and
setters with the added role. The language builders expose the conditional
submission flag. A matching shared provider and the bundled Go and Rust
providers exercise the retained override and alias. A real older provider
with the target functions returns an unsupported `MAIN`. The Reports
examples apply the preset before user interaction. Other card style
properties and renderer-specific pixel checks remain open.
[Consumer guide](../NOTIFICATION_COMPOSITION.md#style-the-card-shadow-in-the-language-builders)
