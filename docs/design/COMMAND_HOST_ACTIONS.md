# Command host actions checkpoint

## Existing coverage

| Path | Ownership, result and dispatch |
| --- | --- |
| Base C confirm | Caller owns the installed rows and model. Confirm runs the selected item's borrowed action, then the captured legacy confirmation callback. It returns whether an eligible item was confirmed. |
| Styled and observed C | Pointer/accessibility coalesce per row as today. Keyboard may confirm several times per frame. The typed observer copies the actual confirmed path and available cause, runs after the old callbacks and has a count for its own calls. Loading does not block existing rows. |
| Retained C and five language builders | A retained Item handle identifies the confirmed row on the copied event queue. The application may act after step. The queue has no shared host keymap integration. |

The pinned Command source dispatches an item Action and uses that Action to
look up its first binding in palette focus context, with app-level fallback.
Its confirmation callback is deferred. CUI's existing synchronous timing stays
part of its public compatibility contract.
[Reference implementation](https://raw.githubusercontent.com/longbridge/gpui-kit/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L565)

## Proposed contract

Add opt-in Base confirm and Styled submission in the existing event header.
Keep all existing function signatures and public structure layouts. A borrowed
host identifies an eligible item via its descriptor and original path, then
receives a copyable activation with typed metadata, action ID and actual
confirmed path. Zero identity means unbound. An explicit legacy item action
and its shortcut keep priority. The new dispatcher runs at the same synchronous
action boundary, before legacy confirmation and the typed observer. Nothing is
automatically replayed. Activation counts still count only observer calls.

The application owns the action registry, scope resolution, lifetimes and key
dispatch. Styled default rows resolve the first host binding using the shared
Kbd lookup, first with the palette's actual focus target, then globally.
Custom content still owns its presentation. Missing or invalid bindings fall
back to existing checked decoration. Identify and lookup are read-only, can
run more than once and are borrowed during the operation. Actual dispatch
uses the selected snapshot at confirmation, following the existing redirect
rule. Disabled, omitted and passive controls do not dispatch hosted actions.
A busy palette retains its existing activation policy. Dispatch changes
neither input consumption nor value acceptance; it performs no registration
and allocates no memory. A dispatcher may copy the activation into a bounded
owner queue. The app may apply it after frame/render completion, with an
owner-managed generation when targeting a replaceable window or workspace.

Extending the legacy item/options structs would make compiled callers unsafe.
A global registry or general deferred callbacks would require new dispatch
and lifetime contracts. A literal shortcut string keeps presentation and host
execution disconnected. The opt-in host adapter can reuse the same lookup and
dispatcher as a host keymap without any of these changes.

## Implementation and acceptance

Implement the additive Base/Styled adapter with legacy timing intact. Check
programmatic, keyboard, pointer and accessibility evidence, ordering, busy,
disabled and inert behavior, focus-to-global fallback, replacement of the
displayed binding, custom rows, and retained compatibility. Use the WASM
palette to exercise a host-owned scoped binding and to apply copied work
beyond the current CUI submission. Retained Item activations and all five
language builders retain their shipped routes, with no new host registration
API in this slice. Keep host window lifetime and source layout parity open.
