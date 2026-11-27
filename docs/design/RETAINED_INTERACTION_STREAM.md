# Retained interaction stream

This is a design checkpoint for a shared typed poll in the language builders.
[Existing component coverage](COMPONENT_EVENTS_REMAINING.md) and the individual
producer contracts still define when each record is emitted.

## Existing producers and polling

| View | Producers and ownership | Callback and result behavior | Current binding access |
| --- | --- | --- | --- |
| Initial V1 | Activation, Boolean and table changes, surface closes, and the legacy projection. The queue owns captured fields and copied text. | Existing handlers get their original records when dispatch drains the FIFO. Manual polls consume one record and do not invoke handlers. | Python, JavaScript, TypeScript, Go and Rust. |
| Value categories | Scalar, plain text and selected-handle changes. Optional Attachment, Dialog actions, Dialog close, ComboBox and Menu command payloads. State belongs to the existing widget reducer or retained bridge model. | The bridge enqueues after the producer runs. Per-step aggregates and distinct records keep their current ordering. A legacy projection stays present, including CHANGE in a typed Menu ACTIVATE. | Base value polls and separate family-specific polls in all five builders. The Dialog close poll can also include named Footer activations. |
| ButtonGroup | Child Click followed by committed selection Change. The bridge owns the copied array of selected full handles in child order. The activated Button and optional source and index are fixed fields. | Existing handlers and manual polls observe the same pair. Queue capacity or snapshot allocation failure rejects the pair and its selection update. | All five builders have a separate manual view. That path requests mask zero. The typed selection callback keeps its existing dispatch path. |
| Immediate C | Component-specific synchronous events and typed proposal handlers borrow payloads according to their headers. | Immediate C can accept or reject requests and observe more than one reducer transition in a frame. | These behaviors remain available directly in the component APIs. The retained poll observes applied bridge records. |

Both `cui_bridge_poll_value_notification_v1` and
`cui_bridge_poll_button_group_notification_v1` call the same queue implementation.
The latter already accepts the same value mask and provides extra storage for
ButtonGroup. It can return all supported typed categories in dequeue order.
Its required-size outputs cover text and the selection separately. On
CAPACITY it leaves the live record queued. A later valid poll returns that
same snapshot. Removing the originating control can discard the queued record
under the existing policy. Removing a referenced Item can make a node
reference absent. The full copied slot and generation stay available.

## Proposed contract

Add a manual owning entry point to each language builder that consumes the
same FIFO and exposes a discriminated result for all typed snapshots the
wrapper understands. The defaults negotiate the intersection of known
decoder categories and the provider's advertised categories. A separately
queried capability result lets an app verify the required families before
it steps or consumes records. A provider with value polling and without
the compatible ButtonGroup poll still offers its advertised value types.
A provider without compatible V1 value polling reports unavailable with
the queue intact.

With ButtonGroup support, pass the negotiated mask to its existing optional
poll. Decode the group side record when present. Otherwise decode the nested
V1 envelope using the same validation as the family-specific polls. With
only value polling, use that C entry point. Validate exact layouts and
negotiated tags, including the Menu command envelope, strict UTF-8, both
required sizes and all historical handle pairs. Preserve the existing
bounded text retry and 256-handle maximum. Unknown future provider bits
are omitted from the mask until the wrapper implements their decoders.
Use a new union or enum for the expanded view. Keep existing public result
types, call signatures, and dispatcher behavior.

The typed stream observes applied changes. It carries the recorded owner,
frame and evidence each producer supplies. Acceptance, input consumption,
propagation and prevention of host defaults remain governed by the existing
reducers and host. Polling executes no user callbacks. No new input dispatch,
parser, allocation in the C poller, or retained ownership rule is required.
Applications choose one delivery path for each side effect.

## Alternatives and implementation slices

A different FIFO would duplicate or reorder actions. Draining the old
pollers in succession would consume events under the wrong category mask.
Changing an existing union would break exhaustive callers. Copying only
the last live node state would lose queued identity and timing. Reuse the
existing C transport and add the binding surface without altering those
paths.

1. The [headless C fixture](../../tests/unit/test_bridge_selection_notifications.c)
   verifies the existing combined poll with a Menu command, Input edit, and
   ButtonGroup Click and Change, including an atomic capacity retry. It then
   checks that an old poll still gets the original Menu CHANGE projection.
   No new public C ABI is planned.
2. Python, JavaScript and TypeScript expose the owning stream and negotiated
   categories. The real mixed-input tests verify FIFO delivery, copied
   snapshots and callback coexistence. Compatibility fixtures cover partial
   support, unknown provider bits and unavailable value polling.
3. Go and Rust expose the same owning view and capability probe. Their
   bundled and shared provider tests exercise the mixed FIFO, legacy
   delivery, historical handles and provider negotiation. Both packages
   include runnable examples linked from the human guide.

Typed payloads for additional producers are separate work. Adding the
stream does not fill producer-specific gaps in the event coverage matrix.
