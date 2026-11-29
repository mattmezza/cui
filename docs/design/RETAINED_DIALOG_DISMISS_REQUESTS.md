# Retained Dialog dismissal checkpoint

## Existing coverage

| Route | Owner and state | Dispatch, payload and lifetime |
| --- | --- | --- |
| Immediate Base and Styled surfaces | Caller owns `cui_surface_state`. The existing `decide(user, result)` accepts or rejects a proposed result. The accepted close writes a one-shot result and restores focus. | Decision is synchronous before mutation. The existing `on_close` runs synchronously on completion. Registered surface callback/userdata lifetime follows the existing surface contract. |
| Immediate composition | Caller owns the surface and layout. Routed Escape and outside press can propose cancellation before slot submission. A composed Button may invoke its own activation handlers and then propose a close from its aggregate activation result. | Composition descriptors and Button callbacks are borrowed for submission. An inactive or unadmitted composition cannot deliver a user close. The result can be read without dispatching. |
| Retained Dialog and AlertDialog | The retained node owns open state. Built-in Confirm, Cancel, icon, Escape and outside press close immediately when admitted. A named Footer Button emits its own Click before the close. The application may schedule an owner close with `cui_bridge_set_open`. | The bridge drains the completed result after submission into its bounded FIFO. Opt-in copied values identify built-in causes and the named Footer role. Close has source and a frame-local input index when available. Named Footer Close uses the legacy Surface payload. Removing a node withdraws its unread owner records. |
| Retained Popover | The optional guard keeps the node open and queues a dismissal proposal. The owner may then schedule a close. | Uses the same bridge FIFO with a typed-only request and no borrowed data. Its payload takes the last bit of the 32-bit negotiation mask. |
| Python, JavaScript, TypeScript, Go and Rust | Existing providers and builders support retained composition, named Footer activation and completed Close. | Callbacks consume copied bridge notifications after a step. The proposed guard, wide poll and explicit result setter are C APIs in this slice. |

## Proposed contract

- Add `CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1` to the existing composed
  Dialog and AlertDialog configuration. In guarded dialogs, any admitted
  built-in dismiss control and any named Confirm, Cancel or Close Button
  proposes its result. The dialog remains open. The app may ignore the
  request or apply an explicit result between steps with
  `cui_bridge_dialog_close_v1`. This setter also works on unguarded composed
  dialogs. It schedules one result while open, with the last request winning.
  Existing `set_open(dialog, 0)` still schedules `CLOSED`. Owner closes bypass
  the guard and report a completed Close at the next admitted submission.
- A private, submission-local observer handles the existing reduction sites.
  Routed Escape and outside press produce evidence before slots render.
  Accepted Button activations produce a request after the Button's own
  existing activation callbacks, with one request per activation. A pair
  from a named Button queues Click first. Requests preserve actual submission
  order. An individual request carries the proposed result, cause, owner
  handle, frame and the existing source/index presence flags. A distinct
  Footer cause identifies a named Close Button. The separate Click identifies
  the actual Button and role. Unknown evidence stays absent.
- Existing routing and consumption remain independent of acceptance. Escape
  repeats, disabled or inert scopes, omitted owners and disabled/hidden
  dismissal controls keep their existing admission rules. A backdrop press
  does not reach a covered control while the dialog stays modal. There is no
  general propagation or platform default prevention policy. Guard queue
  exhaustion reports the existing capacity error and leaves the dialog open.
- Use a distinct typed-only `REQUEST` tag with the fixed close notice fields.
  Add a 64-bit negotiation variant of the collection poll to the existing
  FIFO. Keep the existing V1 wire layouts, masks and poll entry points. Legacy
  and unnegotiated polls skip proposals. Full generation handles and copied
  inline data keep the same stale-owner filter and capacity retry behavior.
  A later owner Close is programmatic and carries no input evidence. Reading
  either record never mutates the dialog or invokes callbacks. Applications
  applying a delayed decision should correlate it with their current workflow.
- No public callback or retained userdata is added. The private observer and
  activation forwarder live on the submission stack. Applications may change
  state or remove the owner between steps under the existing bridge rules.
  Shutdown and removal create no synthetic dismissal event.

## Alternatives and implementation slices

A completed-close observer runs too late to protect unsaved edits. Retained
synchronous application callbacks would introduce new lifetime and dispatch
rules. Reusing the existing Close tag for proposals would make guarded events
ambiguous. A separate FIFO would split a Button Click and its request. The
existing private close evidence and one wide negotiation entry point preserve
the old entry points, struct layouts and queue ordering.

1. Commit this checkpoint before production changes.
2. Implement the C guard, explicit result setter and wide collection poll.
   Add a runnable guarded settings dialog and headless coverage for pointer,
   keyboard and injected accessibility activation, request multiplicity,
   disabled/hidden routes, retries, owner acceptance and removal, overflow,
   and the legacy decision and close traces.
3. Update the human guide, source metadata, distributable SDKs and agent
   skill. Leave foreign guard bindings and physical assistive-technology
   acceptance explicitly deferred.
