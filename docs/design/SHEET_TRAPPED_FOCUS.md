# Sheet with trapped keyboard focus and background pointer input

Core, immediate Base and Styled C, retained C, and Styled Root are implemented. The WASM gallery remains open. [C guide](../SURFACES.md#keep-keyboard-focus-in-an-inspector)

## Routes before the change

| Route | State and result | Input, timing and lifetime |
| --- | --- | --- |
| Immediate Base and Styled modal Sheet | Caller owns the surface state. Outside press, Escape and the close control can request dismissal. A completed close sets the result once. | One Core modal scope governs keyboard focus and pointer admission. The Sheet reducer runs synchronously during submission. Exit motion consumes frame input. Submit callbacks and userdata are borrowed, and the Close observer runs at completion. |
| Immediate Base and Styled nonmodal Sheet | The same caller-owned state and completed result. Outside presses pass through and leave the Sheet open. | Tab follows the containing scope. The panel covers background pointer activation within its bounds. Exit discards only events and captures belonging to the Sheet. Focus outside stays where it is. |
| Retained C Sheet | Bridge-owned state and copied configuration. Child actions and completed close produce typed copied records. | The same immediate reducer and the same scope policies run during a bridge step. Retained dismissal proposals use the existing bounded queue and do not replay child events. |
| Styled Root and foreign builders | Root borrows its registered state, content callbacks and userdata. Foreign builders use their existing retained bridge capabilities. | Existing entry points preserve their event ordering and lifetimes. Mixed input is unavailable through these routes today. |

The pinned baseline declares a focus trap independently of overlay interactivity. [Frozen Sheet source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/base/src/sheet.rs#L124-L150)

## Contract

Add a third opt-in Sheet input policy. Tab and Shift+Tab wrap inside the active trap. Keyboard activation, ordered editing and IME follow the focused descendant. Escape follows the nearest eligible owner in that branch. A Sheet with an empty body keeps host Tab from leaving and can still handle Escape. Application authors should expose an eligible close control or another keyboard path out when disabling Escape.

Outside the panel, buttons, hover, scroll and gestures continue to use normal target routing. A pointer press may activate an outside action without transferring keyboard focus. A focus-dependent outside editor can be used after the Sheet closes. Pressing empty space keeps the current Sheet focus. The visible panel blocks background activation and viewport input under its bounds. A background press leaves the Sheet open and has no dismissal payload. Opening a full modal takes both kinds of ownership. A trap-only scope inside the active full modal can narrow keyboard ownership without widening pointer admission. A trap outside that modal cannot take its keyboard focus.

Targeted accessibility Focus observes the keyboard trap. Targeted Activate and supported value actions can still reach eligible outside nodes without transferring focus, subject to the containing full modal. Keep outside semantics available and omit the mixed Sheet's `aria-modal` flag. Browser Tab handling must use the keyboard trap separately from the semantic modal flag. [WAI-ARIA aria-modal](https://www.w3.org/TR/wai-aria-1.2/#aria-modal)

Input uses the last completed semantic snapshot. On submission Core reconciles focus with current scopes before publishing the next snapshot, and current targeted accessibility validation also checks action eligibility. Explicit focus requests while a trap is established may target eligible descendants. An ordinary between-frame dismissal may restore an eligible opener when that trap is withdrawn. Pointer activation preserves the original pointer evidence and remains distinct from focus movement, dismissal acceptance, consumption, and platform-default handling.

The Sheet keeps the same close and motion state. During exit, reject the Sheet's undelivered input while preserving unrelated background input. After withdrawal, restore the eligible opener if the Sheet owned focus. Each synchronous legacy callback, typed request, completed result and retained queue notification keeps its existing meaning. Consumed inputs and invalidated captures do not reappear after reopening. Existing omission, disabled, inert, resource-capacity and context-lifetime rules apply.

## Routing decision and compatibility

Keep a keyboard trap and a full-modal pointer barrier in the existing bounded Core scope stack. Store both in completed snapshots. Use the existing reducer, event results, and focus/capture bookkeeping. Scope withdrawal derives both owners again from the remaining active scopes. No extra per-event storage or component-managed dispatch is required.

A Sheet-local list of focusable children would miss ordered editors, targeted accessibility and host Tab. Treating transparent modal paint as pass-through couples appearance to routing and dismiss semantics. A second event dispatcher would duplicate gesture ownership, capture and retirement. The Core split preserves existing callers because full modals supply both owners and existing nonmodal scopes supply neither.

Use additive entry points and configuration. Base and Styled C can select the policy without enlarging the legacy options or surface state. Add a retained C configuration flag, incompatible with the existing fully nonmodal flag in the same record. Keep the chosen policy stable over the open lifetime. Styled Root borrows a versioned composition descriptor for the new mode. A private marker in the existing Sheet entry distinguishes the descriptor versions without changing the Root layout. Dedicated Python, JavaScript, TypeScript, Go and Rust authoring follows the C contract. Existing bindings keep their current options.

## Review and verification slices

1. Implement and test Core ownership with modal, legacy nonmodal, trap-only, nested and withdrawn scopes. Verify Tab including host Tab, Escape routing, background pointer capture and activation, keyboard evidence, and targeted accessibility focus versus action.
2. Connect immediate Base, Styled and retained C Sheet. Verify panel occlusion for pointer and viewport input, ordered editing, initial and restored focus, animated teardown, capacity and existing close results. Add runnable C examples and update consumer metadata.
3. Add the policy to Styled Root and the WASM gallery. Verify semantic exposure, outside activation, host Tab, touch and close in headless Chromium. Record physical assistive-technology and binding coverage separately.
