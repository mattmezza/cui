# Direct assistive Sheet resizing

Sheet exposes a focusable Slider for its width or height. Styled C now
supports direct Set Value through Core and the optional Linux numeric adapter.
Custom Base layouts use their existing resize keys.
[Consumer contract](../SURFACES.md#resize-a-sheet-with-assistive-technology)

| Path | Input and state today | Submission order |
| --- | --- | --- |
| Standalone Base update | The caller owns `cui_surface_state`. Pointer and keyboard input update `sheet_size`. Close decisions run inline. | The update can run without painting or creating a scope. |
| Composed Base | The same state and close result. The caller chooses whether to create a sized resize portal and calls `cui_base_surface_submit_resize` inside it. | The reducer runs before opening the scope. The resize semantic is submitted later by the caller. |
| Styled, Root and retained C | Styled owns resize portal composition. Root and the bridge delegate to Styled. Retained applications receive the existing queued Close. | Close policy and resize events reduce before panel geometry and child composition. |

## Decision

Keep one ordered reducer. A direct Set Value must be evaluated at its original
event index so later dismissal decisions see the same state they would see
after keyboard resizing. The current numeric claim requires a submitted
semantic in a live scope. For Sheet that semantic arrives too late.

Prototype a private Core claim for a declared Sheet resize handle. Use the
existing numeric queue, scalar payload validation and consumption. The claim
evaluates the exact intended Sheet scope before it opens. The declaration is
local to a single guarded Styled submission that owns the resize portal. It
carries the handle ID, scope ID, orientation and existing input policy. It
requires each of the following conditions.

- The exact handle was numeric-capable in the last valid snapshot. Its role,
  owner, orientation and scope ancestry still match the proposed submission.
- The current scope would be admitted under the existing rules, with a unique
  ID, a live parent, room for the scope and semantic registration, and a
  valid paint submission. Re-evaluate against current scopes for each claim.
- The Sheet is open and settled, its visible handle has a positive extent and
  its effective range is adjustable. The input remains unconsumed and an
  earlier pointer event has not started or continued a live resize gesture.

This adds a narrow way to validate the current target for one reducer. Scope
creation, focus transfer, paint and semantic publication still run at their
existing positions. An omitted, inert, covered or disabled handle has no
claim. A refused claim leaves the input untouched. Once claimed, a finite
value clamps to the current logical-pixel range. A request equal to the
current thickness consumes the input without changing the saved size or
scheduling repaint. Earlier pending close requests keep their precedence.
An accepted close retires the rest of that Sheet's batch. Keep the existing
borrowed close policy and the caller-owned size. The numeric value uses a
scalar copied by Core and adds no retained application data.

## Compatibility and slices

1. Prove private admission and shared claim checks, including focus and modal
   scope capacity, earlier consumed events, reset, axis and scope changes and
   the order of values relative to accepted and rejected close requests. Run
   legacy traces around the same events. Keep the new claim private.
2. Enable the completed-snapshot capability in Styled, including Root and
   retained C. Test queued values in all four placements, with nested modal
   and trapped focus, during transitions and during a real mouse or touch drag.
   Verify the advertised range and a fractional request through Linux AT-SPI.
3. Keep existing custom Base functions and standalone updates on their
   keyboard path. An additive managed Base entry point can declare and submit
   its own handle if custom Base consumers need direct values. Foreign builders
   may inherit capabilities through the native host. No new foreign builder
   API or queued resize record is proposed. The browser now projects a native
   range control for the managed handle and queues its input with the same
   CUI Set Value API. Chromium coverage checks the accessibility tree and
   the input boundary. Physical assistive technology remains a separate check.

Opening the real scope before reduction would let legacy close callbacks
observe a different modal and focus state. Registering a temporary semantic
could advertise a zero-bounds control after omission or failure. Claiming
after `cui_base_surface_submit_resize` would move the value past later close
decisions and leave the already-composed frame with the old width. Injecting
keyboard input would lose fractional values and fabricate input evidence.
The private declaration keeps the earlier callback order and the current
validation explicit. If it requires a broader change to focus or dispatch,
return to this checkpoint before introducing that change.
