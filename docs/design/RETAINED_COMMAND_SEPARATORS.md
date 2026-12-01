# Retained Command separator checkpoint

| C path | Existing layout and ownership | Input and lifetime |
| --- | --- | --- |
| Immediate | The caller supplies `CUI_COMMAND_SEPARATOR` entries beside flat actions and groups. The reducer coalesces adjacent separators and omits those before the first or after the last visible result. Each descriptor occupies bounded workspace. | Separators paint a line. Only action rows receive option semantics, selection and activation. Existing typed and legacy handlers run synchronously. |
| Retained | The app owns direct and grouped Item handles. The bridge owns a 64-row workspace and translates each child into a reducer entry. There is no retained way to submit a separator. | Existing copies of query, action identity and evidence use the shared queue. The app polls after step. The app can remove a child by its generational handle. |

The pinned reference supports separators alongside entries at the Command
level. Its layout waits until another visible result follows a separator.
[Reference builder](https://raw.githubusercontent.com/longbridge/gpui-kit/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/command.rs#L98)
· [Reference reducer](https://raw.githubusercontent.com/longbridge/gpui-kit/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/command/state.rs#L329)

## Contract

Add `cui_bridge_command_separator_create_v1` for direct Command entries.
Create a removable generational handle before a direct entry in the same
palette, or pass an empty handle to append. A separator uses one node and one
of the 64 row slots even when filtering omits its line. It has no child nodes,
action ID, option semantics, focus target or notifications. Creation and
removal run between steps, invalidate the next layout and preserve ordinary
query and action delivery. Stale handles and invalid parents fail without
changing the roster. A separator never shifts an action's model position in
the implicit flat section or creates that section when only groups exist.

Reuse a private marker on the existing Item record, the existing ordered-child
insertion and removal, and the base renderer's separator descriptor. Preserve
row IDs and index calculations for flat palettes, including palettes that
already use Item-based identity. Grouped action IDs keep their existing identity.
Reordering other entries and introducing nested separators would extend the
Command model beyond this slice. Using a disabled decorative action would add
an option to the accessibility set and to matching. A dedicated public node
kind would widen the cross-language enum for a purely structural entry.

Compare retained layout with immediate rules, including a separator-only
palette, filtered gaps, flat and grouped actions, and the shared capacity
limit. Verify keyboard, pointer and accessibility action delivery and the
absence of separator interaction. Add a runnable retained workspace use.
Existing Python, JavaScript, TypeScript, Go and Rust authoring stays compatible.
The new factory is exposed in retained C.
