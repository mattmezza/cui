# Retained Dialog action event checkpoint

Dialog and AlertDialog share the composed surface and its named Footer. This
checkpoint covers retained action identity and evidence. The existing
[component event contract](COMPONENT_EVENTS_CONTRACT.md) and
[Dialog composition contract](../DIALOG_COMPOSITION.md) remain authoritative
for immediate submission, callback lifetime and dismissal decisions.

## Current coverage

| Route | State and event | Timing and ownership |
| --- | --- | --- |
| Immediate Base action | The surface owns its lifecycle. The application owns the decision policy and receives the interaction result. | The reducer calls `decide` synchronously after activation. An accepted close restores focus and calls `on_close` through the surface. Callback data is borrowed. |
| Immediate Styled action | The same surface and decision contract, with ordinary Button activation and paint. | Button callbacks run per accepted activation, then the action reducer runs once for the submitted Button. Synchronous decision and close callbacks keep their original order. |
| Retained named Footer action | A marked Button has a Confirm, Cancel or Close role. The bridge owns the applied lifecycle. The child produces legacy Clicks and the owner produces a CLOSE result. | Clicks enter the queue in Button callback order. The reducer closes the owner during submission. The bridge queues CLOSE after submission. If the queue fills, the frame reports its existing capacity error. No application handler runs inside the C frame. |
| Retained ordinary Footer Button | The action is application-owned. It may validate and call `set_open(false)` after reading a Click, through the existing lifecycle. | Ordinary Click has the Button handle and frame. No role or decision is implied. |
| Built-in controls and other dismissal paths | Default AlertDialog Footer buttons, the close icon, Escape, outside dismissal and owner-driven close can produce CLOSE. | The bridge stores the completed result. There is no retained child handle for a built-in control. The result does not identify its cause. |

The bridge captures the result and full origin handle. Removing an origin
before delivery discards that event when it reaches the head. Every language
builder currently exposes named Footer roles and ordinary queued events.
Existing result and notification structs have no typed role or activation
evidence for the named action.

## Proposed contract

1. Add an opt-in queued activation view for a named retained Footer Button
   with a Confirm, Cancel or Close role. Capture the owner handle and role
   by value during the same Button callback that enqueues the Click. Carry
   source and frame-local event index when the accepted activation snapshot
   supplies them. The notification retains the child as its origin. Delivery
   uses the existing V1 value poller and the same queue, with one new
   capability bit.
2. Leave the unrequested projection of that activation as the ordinary V1
   activation with payload NONE. The legacy event still carries the same
   Click, text, frame and value fields. Existing CLOSE views and callbacks
   keep their order and result. Polling does not increase event count, replay
   a mutation or invoke application callbacks. The snapshot requires no new
   per-event allocation. The new union member fits the existing V1 payload
   extent and alignment, including platforms with four-byte double alignment.
3. The role describes an accepted input activation. It makes no promise about
   decision acceptance, later close delivery or the identity of a completed
   close. Use the separate lifecycle event to observe the result. Callers
   choose either typed or legacy polling for a given action side effect.
   Immediate C can still veto in `decide`. Retained callers who need approval
   use an ordinary Footer Button and the existing explicit close operation
   after validation.
4. Disabled, inert, omitted and closed controls keep their existing Button and
   scope gates. Queuing neither changes input consumption nor adds platform
   default prevention or propagation. Capturing the payload adds no new
   capacity demand. The existing queue-full policy can leave a closed owner
   with only a Click or neither notification when submission reports capacity.
   Earlier events remain intact. Changing a role later does not rewrite a
   queued record. Removing a Button filters its pending Click as before,
   including the typed projection. Copies remain valid after removal or
   shutdown and do not keep a handle live.

The C bridge payload, native regression cases and C usage guide implement
the first slice. Subsequent independent slices can expose the new poll view in Python,
JavaScript/TypeScript, Go and Rust using the existing optional category probe.
All five builders continue to support marking Footer Buttons and receiving
legacy Click and CLOSE. The proposed typed payload remains a documented
omission in a binding until implemented and verified there. Existing enum
projections and callback signatures remain source compatible.

Built-in controls have no Click in the legacy queue. Evidence for their
completed closes needs separate capture at the surface reducer and a separate
review of the lifecycle projection. Inferring a cause from close reason, pointer
coordinates, role at poll time or an adjacent Click would fabricate evidence.
A second queue or an extra event for a named Footer action would change queue
capacity, ordering or observable multiplicity. Decorating the existing
activation avoids those effects and preserves the current decision architecture.
