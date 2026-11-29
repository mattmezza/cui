# Managed Tooltip groups in C

The pinned [Base Tooltip overlay](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/tooltip.rs)
manages one view per window with a 500ms reveal delay and a 300ms grace
period. The [Styled Tooltip](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/tooltip.rs)
uses a 150ms fade and four-pixel entry travel. Switching between triggers
whose top edges differ by less than ten pixels slides horizontally over
200ms. A trigger press cancels the current hint.

| Path | Ownership, timing and lifetime |
| --- | --- |
| Plain Tooltip, Tooltip observer and composed Tooltip | Caller retains one hover model per trigger. Each submission independently resolves pending and open state. Its descriptor and callbacks are borrowed for submission. |
| Managed group | Caller retains one value per window or independent group. Submit the entire group once per eligible frame after its triggers. The group chooses, delays, composes and reports at most one panel. Retained state contains only IDs, times and geometry. |
| Retained UI bridge and language bindings | Existing text Tooltip keeps its current independent lifecycle. Group authoring is specific to immediate C. |

Use an array of pairs of panel ID and existing Tooltip options/contents.
A group accepts a monotonic host time and an optional keyboard-focus
fallback. Use prior clipped hover bounds and current enabled trigger
semantics. Pointer hover wins, with first array entry winning overlapping
eligible triggers. Mouse and pen can hover. A retained touch coordinate is
never hover. Keyboard fallback uses focus-visible evidence, so touch focus
does not inherit the hover-only window overlay behavior. The ordinary Tooltip
retains its touch-focus support. Call the group within the scope that owns
its triggers, after current modal declarations. Missing, inert or disabled
triggers cannot become active.

A first eligible trigger starts a half-second timer. Moving to a different
one before reveal restarts the timer. A visible panel remains for 300ms after
the pointer leaves and swaps immediately when another trigger is eligible
during that grace period. When a deadline has already expired, resolve that
expiration before applying a newly observed candidate. Removal or a disabled
target closes the active panel immediately. Scoped primary mouse/pen down
on a registered trigger and Escape dismiss and suppress the current candidate
until it changes or loses eligibility. Ignore touch presses for this policy.
No input is consumed or rerouted. Each frame is an aggregate policy sample.
A disabled group can report a final close on an eligible frame. Omission
does not call a handler, and resuming after a skipped frame starts fresh.

Return a deadline on the same clock for pending reveal or grace expiration.
Only running visual motion and intrinsic geometry correction request immediate
redraws. Apply the stated enter and switch motions to the shared Tooltip
panel. Reduced motion jumps to rest. Keep paint and semantics on the same
layout, clamp the animated panel within a small viewport margin, and use
preceding trigger geometry with one corrective redraw when it moves.
Maintain passive content and existing Label/trigger-description semantics.

Expose one synchronous borrowed lifecycle observer after composing the
selected panel. The payload reports previous and next identities; a switch
is one replacement, with UNKNOWN source and eligible frame evidence. The
result identifies the current model and distinguishes panel admission.
Results never replay a callback or change dispatch. Do not retain callback
records, strings or descendant content. Descriptor validation happens before
model work. Reentrant submission and destruction during callbacks are outside
the existing composition contract.

Independent per-trigger calls cannot guarantee one panel because the earlier
call may already have emitted paint before seeing later triggers. A global
Root registry with retained builders would change application ownership and
callback lifetimes. Explicit grouped submission covers the full window case
with ordinary portable C state and preserves all other paths.

Verify delay and grace at exact times, replacement, focus precedence, press
and Escape observation, touch exclusion, removal, scope and omission, elapsed
and reduced motion, content borrowing, and callback/result ordering. The
gallery should exercise mouse, Keyboard, touch and reduced motion where
applicable on the actual shell. Root auto-registration, additional host-role
mapping and foreign bindings remain separate.
