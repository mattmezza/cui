# Retained Menu command notifications

Checkpoint against `7e489793`. This proposal covers the retained Menu and
DropdownButton command producers in `bridge_render_group`. Immediate
[Simple Menu](../SIMPLE_MENU_EVENTS.md) and [DropdownButton](../DROPDOWN_EVENTS.md)
already expose synchronous activation observers. The broader
[component event coverage](COMPONENT_EVENTS_REMAINING.md) tracks other families.
The [retained C view](../BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations)
and owning manual views in Python, JavaScript, TypeScript, Go and Rust are implemented.
Python, JavaScript and TypeScript offer [post-step typed callbacks](RETAINED_MENU_CALLBACKS.md).

| Interaction | State owner and timing | Current result and dispatch |
| --- | --- | --- |
| Menu leaf | The existing flat-menu reducer writes the active command during submission. The bridge maps the final Core ID to the retained Item and stores its slot after the widget returns. | One queued CHANGE per activating step, including a repeated command. The snapshot contains the Menu handle, frame, numeric Item slot and the full selected handle. Retained change handlers run only when their existing dispatcher drains the queue. |
| DropdownButton leaf | The menu-tree reducer applies the command and its current close policy during submission. The bridge stores the mapped Item slot after the widget returns. | One queued CHANGE for the aggregate menu result, with the same fields as Menu. It follows the primary Click when both legacy results are present. |
| DropdownButton primary action | The existing Button reducer accepts the action during submission. | One ordinary CLICK for the aggregate primary result. Its V1 projection is ACTIVATE with payload NONE. It has no command Item. |
| Open, navigate, dismiss, or set selection programmatically | Opening and navigation update widget-owned popup and focus state. The retained setter changes the last stored Item silently. Disabled input follows the existing reducer. | No command record. |

The queue owns a fixed snapshot. A removed or reused Item does not rewrite a
queued identity. The existing poll drops records whose owning control no
longer resolves. The bridge and retained builders still operate on their owner
thread. They do not invoke user code during polling. Immediate C observer
payloads remain borrowed for the callback, with pointer-free copies available.

## Contract and alternatives

Add the opt-in `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` bit for tag 12. Its
pointer-free `cui_bridge_menu_command_notice_v1` fits in the existing V1 union.
It carries the historical Item handle, matching `legacy.selected`, and
optional source and frame-local event index. Retain the existing frame and
owning control handle in the envelope. The typed view reports ACTIVATE.
For this category only, `legacy.type` remains CHANGE even when `kind` is
ACTIVATE. The ordinary V1 and extended legacy polls and all masks without the
bit keep the old CHANGE projection and its original fields. The DropdownButton
primary action keeps its separate ordinary ACTIVATE record.

Capture the final matching command and evidence through a private stack-local
observer at the existing component reducer seam. These C observer variants
share the same reducers as their old entry points. The bridge keeps the same
aggregate bounds and enqueue sites. If a current command cannot be matched
to a retained Item, preserve its legacy record. If the matched observer
supplies source or representable frame-local index, copy it using the shared
activation flags. Missing evidence stays absent. No callback supplied by the
application runs during the bridge step. Activation reports an applied
command. State acceptance, event routing, capture, consumption and native
default handling remain the responsibility of the existing reducers and host.

Using SELECTION would misclassify repeated commands and change masks in
existing consumers. Updating the queued legacy event type would move commands
from on-change handlers to click handlers. Emitting every immediate C callback
into the bridge would change aggregate multiplicity and overflow behavior.
A second FIFO would force applications to reconcile two orders. The opt-in
projection keeps all of those contracts and adds no per-event allocation.

## Implementation slices

1. Add the retained C producer and opt-in projection. Verify actual pointer
   and keyboard input, repeated commands, aggregate ordering, legacy poll
   compatibility, Item generation reuse, disabled and silent paths, buffer
   retry and queue overflow. The immediate C suites cover accessibility
   acceptance. The retained public fixture drives the pointer and keyboard
   input that the bridge exposes.
2. The owning manual views preserve queued CHANGE callbacks and the primary
   Click. Decoders require the opt-in bit and validate the ACTIVATE/CHANGE
   envelope for this exact tag. Tests exercise pointer and keyboard evidence,
   historical handles and providers with and without the bit. The language
   pollers select the Menu category on the shared FIFO. A single typed stream
   combining unrelated optional categories remains follow-up work. Immediate
   C still supplies synchronous per-command callbacks.

Commit and verify each slice separately. Update the consumer guide, source
metadata, binding coverage and applicable generated artifacts with each
implementation.
