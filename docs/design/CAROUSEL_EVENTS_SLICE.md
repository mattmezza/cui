# Carousel selection events

| Existing path | Ownership, payload and timing |
| --- | --- |
| Model select and step | Caller owns the active index and snap target. A valid different index invokes retained `on_change(index, user)` after the write, before the call returns. Its boolean reports a change. |
| Drag, wheel and precise scrolling | Input can move the offset without changing the selected index. Release, wheel step or scroll settlement can invoke the same callback. Scroll results report handling and clock results report pending motion. |
| Styled carousel | Pointer/scroll reduction and clock happen before slide composition. Scrollbar processing gives one resolved offset. Owner controls and pagination compose next. Remaining keyboard input reduces afterward. |
| Styled arrows and markers | Each accepted activation can invoke the callback before pointer focus returns to the root. Control results summarize selection changes. |
| Setup, geometry, silent setter and cancellation | Size/axis/count changes, silent selection synchronization and cancellation retain their existing behavior. They do not synthesize selection callbacks. |
| Retained builders and language bindings | Keep the existing selection and navigation APIs. This slice adds direct C observations. |

## Proposed contract

Add opt-in Base selection/step, Styled layout and Styled control entry points.
They pass a borrowed observer through the same synchronous selection reducer.
The existing model, options, retained registration and callback points stay
intact. There is no additional retained handler or public layout change.

- Emit one applied `CHANGE` for each different selected index. Record the
  previous and applied indices and their IDs when geometry is ready. The
  index can change before the spring settles. An unchanged activation, offset
  update or gesture completion is not a selection change.
- Use the Carousel's stable ID as event target. Preserve a distinct trigger
  when a control, key target or pointer release target is known. Copy
  Core's admitted activation and original target for built-in controls. A drag release is evidence of the gesture only. Use
  actual keyboard/pointer evidence, frame and event index for discrete
  input. A scroll interrupted by a later input may settle first. That first
  transition is a settlement, with frame evidence only. The scrollbar's
  coalesced update likewise carries frame evidence only. Neither is attributed
  to a last input. Model select/step is explicitly programmatic.
- Deliver the unchanged legacy callback first. Freeze the typed selection
  values and evidence before that callback. Deliver the new record immediately
  afterward, before later work in the caller. Multiple events follow existing
  processing phases, so event indices can decrease across pointer, control
  and keyboard phases. Independent legacy operations invoked from a callback
  are still independent and do not acquire the observation handler.
- Records are callback-borrowed and pointer-free. A structure assignment
  owns the copy. Handler/userdata are borrowed for the operation. Omission
  retains no handler. Legacy userdata and model workspaces keep their original
  lifetimes, including frame tracking and motion. Observers can update
  unrelated host state. Ending the frame, reentering observed submission,
  destroying the context or freeing active model/declaration storage remains
  unsupported. Existing legitimate legacy model writes retain their effect.
- No veto, input consumption changes, event routing changes or platform
  default prevention are added. Disabled/inert UI and cancellation do not
  report an applied selection. Frame results summarize the original operation
  and never replay observations. Choose one side effect path. Layout and
  controls borrow their handlers separately. Application controls can pass a
  handler with a model selection/step or call an observing control directly.

## Alternatives and verification

Wrapping the retained callback temporarily would expose a different registration
to legacy code and risk losing callback-driven mutations. End-of-frame polling
would hide intermediate selections, reorder callbacks and lose input evidence.
A sidecar retained on state would change public layout and omission semantics.
Pass an optional short-lived record through the reducer instead. The low-level
model gesture/clock helpers keep their legacy callback. Styled owns the copied
input provenance for these gestures.

Verify ordering and multiplicity with native and WASI fixtures, including a
legacy mutation after selection, deterministic precise-scroll phases and
cold model IDs. Exercise disabled and inert behavior, consumed input, cancel,
unavailable navigation, triggering controls and accessibility activation.
Show the selected input source in the WASM gallery and test actual controls
and keyboard. Keep all legacy regressions and document the binding boundary.
