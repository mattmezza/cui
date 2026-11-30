# Escape routing for nested overlays

The Core dispatcher addresses Escape to one scope in the last completed
snapshot. Focus scopes also support composition, hover and Tab traversal.
A Sidebar or Toolbar can therefore swallow Escape by declaring a focus
scope without handling the key. A nonmodal Popover can also leave focus
on a trigger belonging to the parent Dialog or Sheet. Escape then
addresses the parent while the child remains open.

Add per-scope Escape options to Core through an additive begin function.
The original begin function keeps its owner behavior. A structural scope
can pass Escape to the nearest owning ancestor. If no eligible ancestor
owns it, the normal focused target remains available. Tab, hover, pointer,
modal and accessibility ancestry continue to use the actual scope tree.

A scope can claim Escape when an explicit trigger has focus. Use the
latest eligible declaration within the active modal and the focused
control's owning branch. A qualifying nested Popover takes precedence
over its Dialog or Sheet when the opener retains focus. Use the same
route for automatic and app-controlled dismissal. A disabled Escape
policy, declined callback or consumed event keeps the original event
target. No fallback event is dispatched to the parent. Two Escape
events routed to a child in the same completed snapshot cannot close
its parent in that submission. IME key admission and platform-default
prevention stay unchanged.

Migrate verified layout-only scopes that do not implement Escape.
Keep command, menu, editor and drag reducers on their existing contracts.
A new scope is eligible from its first completed snapshot. A passive scope
inside a modal cannot expose any owner above that modal. Scope metadata uses
the same fixed capacity. No listener or caller userdata is retained.

Verify the Core policy, immediate Base and Styled surfaces, retained
controlled dismissal, legacy focus and scope behavior, and the real WASM
gallery. Record platform accessibility acceptance separately.
