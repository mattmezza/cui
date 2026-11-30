# Tree context requests

## Existing behavior

Tree owns input reduction over caller-owned selection, expansion and scroll
state. Its typed event route reports applied changes and row invocation. A
secondary press already has a routed Tree row or expansion-control ID, but
Tree exposes no request for it. Standalone ContextMenu checks previous box
bounds and owns its popup state. DataTable reports typed context requests.

## Contract

- Opt in through additive Tree interaction entry points. Keep the original
  entry points, options, observer structs and results compatible.
- Recognize a routed secondary press, the Menu key, and Shift+F10. Preserve
  logical key identity in SDL3 and the browser. Skip keyboard repeat and
  shortcuts during composition or preferred character input.
- Dispatch synchronous REQUEST records at their position in Tree's existing
  reducer. Use the hit row for a pointer and the ordered Tree cursor for a
  keyboard request that follows local navigation. Scope, enabled state and
  prior input consumption gate admission. Secondary input leaves Tree focus,
  selection, expansion and cursor alone.
- Consume an admitted trigger independently of the application's handling of
  the request. Return the count and last pointer-free record. The record carries
  the stable key, current node index, optional anchor, and input evidence.
  The owner decides whether to open a menu after submission. Reading the
  result has no side effects. Core routing and host defaults stay independent.
- Keep the existing borrow and teardown rules. Only the record is copyable.

A second frame scan would lose ordering with navigation and observers. Built-in
menu descriptors would combine row and popup ownership. Composing the existing
context menu after Tree submission keeps the model independent of actions.

## Coverage

Immediate C gets both an independent reducer and styled composition. The WASM
file explorer pairs the same menu with an explicit actions button for touch and
assistive technology. Retained C and language builders retain their existing
event coverage. Long-press and a distinct accessibility action on Tree rows are
outside this slice. Headless tests cover mixed input order, keyboard modifiers,
independent consumption, disabled and clipped rows, and legacy entry points.
