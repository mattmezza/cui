# HoverCard focus ownership

The C HoverCard desktop reducer currently retains an open card when the
focused control's bounds fit inside the panel. This can retain the wrong
card when an unrelated control overlaps it. A logical child in a nested
portal can also sit outside those bounds. Core already records actual
non-modal focus scope membership across frames.

Add paired `cui_begin_hover_card_focus_v1` and
`cui_end_hover_card_focus_v1` functions. The begin accepts the existing
borrowed presentation, release policy and optional model observer. Keep
the ABI of the options, result and caller-owned state. Open and close
timing remains the same. Only an admitted panel creates an active
non-modal scope, and application children submit inside it. Desktop
retention uses focus membership rather than rectangle containment.
Core Tab order remains global. A closed card has no stops, and Tab
and Shift+Tab can leave an open card in either direction. A card with
focus on its trigger opens according to the existing delay and prior
layout requirements.

When an applied close removes the currently focused descendant, restore
focus to the still-submitted enabled trigger through Core, or clear
that focus if no trigger is eligible. Do this before the model observer.
Preserve focus on external controls. Composition failure without a
model close is not a close event. Omitting the component omits its
scope, with ordinary Core focus cleanup and no observer replay.

Use the existing global Escape recognition, outside tap policies,
trigger relationship and lifecycle event timing. Scoped Escape
arbitration would require a separate decision about trigger-owned,
nested and unrelated consumers. Adding an input handler or extending
the V1 presentation struct for focus would respectively alter the input
contract or published struct layout. The paired variant reuses the
existing registry and introduces no context allocation, state model,
dispatch queue, event policy or adapter semantics.

Verify Tab entry and exit, Shift+Tab, an overlapping outsider, a child
laid out in a separate portal, Escape and disability with focus inside,
omission, copied model observation, and the existing legacy fixtures.
The gallery should demonstrate useful interactive content and real
keyboard focus. Immediate C only. Retained presentation and physical
assistive-technology acceptance are separate.

## Verification

- Linux Xvfb passed ten focused CTest checks, including legacy HoverCard,
  scoped resource rejection, C++ header use and the agent skill contract.
- WASI passed both HoverCard and Styled hover-event suites. The generated C
  umbrella built with warnings enabled, and the guide's C excerpts compiled.
- Headless Chromium exercised the WASM **Profile action** with keyboard and
  touch. Escape restored trigger focus, Tab left the card in either direction,
  and an outside tap dismissed the card after a touch activation inside.
- The snippet check compiled 120 displayed excerpts across 80 gallery
  stories. The parity manifest still contains all 78 baseline entries.
