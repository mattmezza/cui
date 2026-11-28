# Retained Dialog callback checkpoint

Reviewed against `032833d0`. Immediate C and the retained bridge already
capture action and lifecycle evidence. This proposal adds opt-in callbacks to
the language builders that already read that evidence. It requires no change to
input dispatch, component state, the C ABI, or queue production.

| Surface | State and results | Dispatch and lifetime |
| --- | --- | --- |
| Immediate C Dialog and AlertDialog | The owner holds open state. A named Footer Button activates independently of the owner's close decision. Its role proposes a surface outcome. The owner may reject that outcome. A completed close reports its result and known cause. | Button and surface observers run in submission order. The synchronous decision can veto a close before the completed-close observer. The caller supplies descriptors, handlers and userdata for the call. |
| Retained C Dialog and AlertDialog | The bridge owns open state. A named Footer action queues a Button Click for each activation and a separate owner Close when dismissal completes. A built-in path carries the known cause. The named action's completed close carries the result only. | The observer copies the evidence into the ordinary bounded FIFO during the step. Application reads occur after the step. Polls share one queue, preserve FIFO order, and copy values through the caller's output buffer. Records for removed nodes are dropped. |
| Python, JavaScript/TypeScript, Go and Rust | Legacy Click and Close callbacks expose the ordinary copied events. All five languages have manual typed polls for named actions, built-in close causes and generic surface results. | Automatic dispatch runs synchronously after a successful step. Manual polling never calls a callback. Typed poll values are owned, with historical handles and optional live widget references where the binding supports them. |

## Callback contract

A Button with a configured Footer role may register a typed action handler.
Dialog and AlertDialog may register a typed completed-close handler. The action
handler receives the same owning snapshot as the typed poll, including captured
role, frame, Button and owner identities, and any available input evidence. The
close handler receives either a typed Dialog close with its known cause or a
generic surface close with its result. A generic close carries no inferred
cause or input evidence.

Registering a handler does not change input consumption, platform default
handling, propagation, open state, or the synchronous decision policy. Handler
return values have no effect on the event or the completed transition. A
handler can make a separate supported state change, such as reopening a dialog.
Legacy and typed handlers may coexist. For a matching record, dispatch calls
the typed handler when registered, falling back to the existing legacy handler
otherwise. A Button without a Footer action at activation still has its
ordinary Click. Changing its role after the step does not alter queued evidence.
Two Button activations and an owner close remain three distinct records in FIFO
order. Preserve each binding's return convention. Python `dispatch()` and Go `Dispatch()`
count drained records. JavaScript `step()` counts invoked callbacks. Rust
`dispatch()` counts invoked callbacks and keeps its existing ButtonGroup
counting behavior.

Registration, replacement and removal are owner-thread operations between
steps or in the binding's existing post-step callback phase. The handler is
retained by the builder while registered. Optional userdata follows the
binding's closure or handler convention. Registration with an incompatible
mounted provider fails before replacing the handler. Mount preflight checks
detached registrations before creating nodes. Capability is negotiated for each
drain. Handler changes take effect on subsequent records in negotiated
categories. A category first enabled during dispatch participates beginning
with the next drain. Already drained records cannot be replayed. There is no
new reentrancy contract. App teardown uses the binding's existing post-step
shutdown behavior, stops delivery and releases the new handlers. Owned values
and handles outlive dispatch and teardown. Optional widget references may be
disposed by then.

Ordinary `poll_events` keeps its existing return types, including in apps with
typed Dialog handlers. The manual typed polls and the shared typed interaction
stream preserve their existing contracts. Callbacks and polls consume the same
records. Keep each side effect on one drain path.

## Compatibility and delivery

Extending the old event object would change its data model for current
consumers. Calling both callbacks for one record would encourage duplicate
side effects. A second queue would change ordering and capacity. Keeping typed
access manual would preserve compatibility but leave the ordinary builder
dispatch without the evidence already provided by retained C. Opt-in handler
selection reuses the existing typed decoding, queue and negotiation.

1. Python implements typed callbacks and a runnable UI example. Headless
   suites qualify default and legacy-provider compatibility, ordering and
   multiplicity, manual drains, action and lifecycle evidence, callback
   mutation and shutdown, and coexistence with Input Submit and ButtonGroup.
   [Python callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-python)
2. JavaScript and TypeScript implement the callbacks on the same provider
   capabilities. The addon requests only categories admitted by builder
   dispatch. The Submit-only and manual polls and legacy Number frame fields
   remain available. Typed handlers receive the full BigInt frame. Headless
   checks cover current and older providers, ordinary callback counts,
   lifecycle and Input Submit and ButtonGroup coexistence.
   [JS/TS callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-javascript-and-typescript)
3. Go implements both categories through fluent builders and error-returning
   live setters. Dialog-only dispatch retains the legacy text capacity.
   Regression coverage includes bundled and shared bridges, older providers
   with each capability missing, and the runnable Reports workspace.
   [Go callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-go)
4. Rust implements both callbacks using its existing post-step `FnMut`
   convention. The handlers borrow owning snapshots. Applications can
   clone snapshots and apply UI updates after dispatch or in `run_with`.
   Rust builders register against already created nodes, so the capability
   check happens before storing the handler. Removing the origin or
   requesting App shutdown releases its handler. `Drop` owns destruction.
   [Rust callback guide](../DIALOG_COMPOSITION.md#use-typed-callbacks-in-rust)

Retained C and all five languages support manual typed polling. The five
language builders also support opt-in post-step callback dispatch.
Immediate C's synchronous decision handler is separate from this retained
contract.
