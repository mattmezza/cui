# Retained Command highlight and focus checkpoint

| C path | Highlight ownership and reporting | Focus |
| --- | --- | --- |
| Immediate | The caller owns `cui_command_state`. Base and Styled share path-based selection, clear and scroll-to-selection. Existing observer and legacy callback timing follows the chosen entry point. | `cui_command_focus` targets the editor or the editor-free palette. |
| Retained | The bridge owns the projected highlight and exposes its Item through `cui_bridge_get_selected`. User interactions queue existing typed observations. Host code can own a query and replace submitted results, with no companion highlight setter. | Current input, enclosing modal admission and a presentation switch can move focus. The app has no explicit palette-focus operation. |

The pinned reference can set a highlight by its source path, clear it, and
focus the active palette control. Retained C can express source identity with
the Item handle it already returns.
[Reference state API](https://raw.githubusercontent.com/longbridge/gpui-kit/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L229)

## Retained C contract

Add `cui_bridge_command_set_highlight_v1` for one action Item, or an empty
handle to clear. The last valid request on each palette wins. Validate
ownership before scheduling and keep bounded Item identity until it is
applied. Preserve the request during disabled, omitted or inert submission
so an app can prepare a closed palette. On the next active submission apply
it after query reconciliation and before result painting and routed list
input. Reuse the current eligible-result and scroll rules. An Item removed
before application, now disabled, or absent from the filtered result set
clears the highlight. Clearing persists through quiet rebuilds. A later
query or ordinary interaction can choose a result as usual. A stationary
pointer leaves the requested highlight intact. If a
row activation is already routed, keep the current virtual slice through that
activation and defer any remaining reveal. Real pointer, keyboard and
accessibility input retains its normal handling. An owner highlight alone
creates no selection notification, activation or artificial input evidence.
Earlier queued observations keep their copied values.

Add `cui_bridge_command_request_focus_v1` for the editor or the quick-action
palette. Keep one app-wide request, using the last valid call before a step.
Attempt it once after the next frame's composition and input. Validate the
current focus target against completed geometry and the active keyboard
scope before publishing focus. Disabled, omitted, fully clipped or covered
by a keyboard trap means no transfer. A denied request expires. Input
already routed in that frame stays on its original path. Use the existing
Core focus state and text-input finalization. A requested focus change may
paint its caret on the scheduled follow-up. Neither setter dispatches a
callback or pretends to be an accessibility action.

## Alternatives and compatibility

Extending the generic selection setter would mix applied-value semantics
with this virtualized highlight and its reveal and clear policy. Sending
synthetic key or accessibility events would create misleading input evidence
and depend on previous-frame geometry. A separate generic input dispatcher
would also change timing and scope. Use additive symbols, a bridge-private
highlight option in the existing renderer and a single private exact-focus
request in Core's normal layout finalization. No change to immediate
callers, public layout structs, payloads, or event queues. Scope the public
surface to retained C. Python, JavaScript, TypeScript, Go and Rust keep their
existing interaction APIs.

Extend the retained workspace to focus its newly opened palette and
highlight an app-supplied result. Test stable Item identity, query ordering,
filtered and disabled results, offscreen reveal, one-shot focus and input
routing against closed, clipped and modal cases. Keep legacy tests alongside
these fixtures. Do not change event ordering or introduce fallback focus on
a different control.
