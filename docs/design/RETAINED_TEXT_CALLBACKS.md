# Retained plain-text callback checkpoint

Audited at `e4455ea2`. The
[retained TEXT wire](../BRIDGE_VALUE_NOTIFICATIONS.md#complete-plain-text-producer-allowlist)
already carries the copied payload of the ordinary Change record on the shared
FIFO. The proposal adds optional owner handlers over that record.

## Producers and ownership

| Owner | Existing retained behavior | Snapshot and limits |
| --- | --- | --- |
| Input | The bridge owns the buffer. The reducer reports whether the batch edited it, and the bridge enqueues the final text from its existing Change branch. A Form's Input uses the same owner. | One aggregate Change per submission. An opted-in Input separately enqueues each eligible Enter with its text at that point. |
| Textarea | The bridge owns the multiline buffer and line storage. It enqueues from the Textarea result's existing Change branch. | The final plain text with newlines, independent of the visual wrap. |
| Editor | The bridge owns the editor's text and line storage. It enqueues from the Editor's existing Change branch. | Same plain text contract as Textarea. Highlighted source spans and the language setting are outside the payload. |
| InputGroup | The InputGroup's retained node owns the internal field. The bridge enqueues when the field's aggregate result changed. | The group handle owns the text snapshot. Opted-in Submit records precede aggregate Change. An addon activation still has its own Button Click after Change when they share a submission. |
| Settings Input | Settings binds the existing Input buffer to a Settings field and uses its established change hook. A successful field reset can enqueue even when the restored text matches the previous value. | Same TEXT view on the field owner. A reset between frames has no frame flag and no source. Reset does not acquire a new notification reason. |
| Other text-bearing controls | ComboBox and Command already have query-specific notifications. NumberInput has SCALAR, with no distinct notification for an incomplete draft. OTP, Speech and TextView keep LEGACY. | No new text producers. The bridge has no password or masked configuration. Direct C's masked Input and its redaction remain under the immediate API. |

The copied snapshot is complete UTF-8, at most 4096 bytes excluding NUL and
including any newline. Empty text is valid. The envelope preserves the owner
slot and generation, node kind and optional frame. The legacy snapshot holds
the same text. The enqueue path has no edit range, input index, pointer or
keyboard evidence, prior text, selection, commit or proposal. One aggregate
record can represent multiple edits. Ordinary text setters stay silent. A
successful Settings reset invokes its existing field hook. Out-of-memory or a
full queue can leave the model changed while dropping a later record. The
queued prefix keeps its existing order.

## Dispatch contract

- Offer `on_text_change` or the binding's equivalent for the four retained
  owners. Reuse each binding's owning `TextChangeNotificationV1` value where
  possible. Text survives model writes, owner removal and shutdown. Managed
  bindings can still reference the disposed owner as metadata. Rust may borrow
  the owned value during a call and let the handler clone it.
- Confirm the required V1 symbols, version, exact layout and TEXT capability
  before a handler is installed or an opted-in tree is mounted. An unsupported
  provider can still use ordinary Change. No C ABI, producer, queue or
  immediate reducer changes are required.
- Capture the active category at dispatch entry. In that drain, use the
  handler currently installed for the owner or fall back to ordinary Change.
  Clearing the last handler drops the opt-in on the next drain. A newly active
  category also takes effect on the next drain. Keep FIFO order with Submit,
  Click, ButtonGroup and other typed records. Do not consume twice or
  synthesize event records when reading state or frame results.
- Validate CHANGE, matching live owner and node kind, coherent frame and
  legacy metadata, the absent selected handle, and complete UTF-8 at the
  producer's bound. An invalid consumed record fails through the binding's
  provider-error path. Typed dispatch needs at most the ordinary 4097-byte
  buffer for this category. Other active features retain their existing larger
  allowances. A capacity failure leaves the live record queued for a manual
  retry under the existing poll contract.
- A typed handler replaces ordinary Change only for that record. Manual polls
  consume the same queue without invoking any handler. Dispatch is synchronous
  after step, on the app thread, with existing removal, exceptions and
  shutdown rules. The handler observes applied state. Input acceptance,
  consumption, propagation and platform defaults are outside its authority.
  The immediate C text facade keeps its per-event timing and request rules.

Merely adapting ordinary legacy callbacks would lose capability negotiation
and the typed producer check. Adding a separate callback queue would copy the
text again and change FIFO, capacity and consumption behavior. Forwarding a
callback inside the C reducer would change timing and expose a different
state-ownership contract.

## Binding coverage and implementation slices

| Surface | Existing support | Planned independently reviewable slice |
| --- | --- | --- |
| Immediate and retained C | Existing immediate callbacks and the retained V1 TEXT poll. | Preserve the C ABI and existing producer behavior. |
| Python | Owning manual TEXT poll and ordinary Change. | Implemented `on_text_change` and `supports_text_change_callbacks` with [headless tests](../../bindings/python/test_text_callbacks.py) and a [runnable release draft](../BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-text-changes). |
| JavaScript and TypeScript | Owning manual TEXT poll and ordinary Change. | Implemented `on_text_change` and `supports_text_change_callbacks` with [headless runtime checks](../../bindings/node/test/text-callbacks.test.cjs), [type checks](../../bindings/node/test/text-callbacks.types.ts) and [runnable release drafts](../BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-text-changes). |
| Go | Owning manual TEXT poll and ordinary Change. | Implemented `OnTextChange`, mounted registration and provider probing with [bundled and shared checks](../../bindings/go/cui/text_callbacks_test.go) and a [runnable release draft](../BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-text-changes). |
| Rust | Owning manual TEXT poll and ordinary Change. | Implemented `on_text_change`, `clear_text_change_handler` and provider probing with [bundled and shared checks](../../bindings/rust/tests/text_callbacks.rs) and a [runnable release draft](../BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-text-changes). |

Baseline headless checks passed for the C text, Submit and bridge-component
groups and Python value, Boolean and SCALAR groups. A separate headless probe
confirmed that two Settings resets can produce identical copied text, each
without a frame. See the
[producer and capacity tests](../../tests/unit/test_bridge_text_notifications.c),
[Submit ordering tests](../../tests/unit/test_bridge_input_submit.c) and
[Settings legacy tests](../../bindings/bridge/tests/test_bridge_components.c).
Each binding slice should verify real edits and UTF-8, conditionally active
dispatch and ordinary Change fallback, FIFO with other event types, retention
after silent writes and teardown, duplicate-free manual consumption, and
unavailable-provider behavior. Check same-frame Submit/Change ordering using
real input and exercise malformed-wire/capacity cases separately.
