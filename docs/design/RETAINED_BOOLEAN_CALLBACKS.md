# Retained boolean callback checkpoint

Audited at `164178ae`. The existing [V1 bridge contract](../BRIDGE_NOTIFICATIONS.md)
already exposes applied Checkbox, Switch and Toggle changes on the ordinary FIFO.
This slice proposes typed delivery to an optional owner handler in each language
builder. The [immediate C boolean requests](../BOOLEAN_EVENTS.md) and
[Checkbox control events](../CONTROL_EVENTS.md) retain their separate synchronous
contracts.

## Existing producer coverage

| Producer | State owner and native result | Retained record and timing |
| --- | --- | --- |
| Checkbox | The bridge owns the checked bool. The legacy mutating Styled reducer returns one change result per submission, including when it uses indicator part styling. | On change the bridge stores the new bool then enqueues CHANGE/BOOLEAN. |
| Switch | The bridge owns the checked bool and separate motion state. The legacy mutating Styled reducer can report one aggregate toggle per submission. | The bridge writes the applied bool and enqueues CHANGE/BOOLEAN after the reducer. |
| Toggle | The bridge owns the checked bool. The legacy mutating Styled reducer reports one aggregate change. | The bridge writes the applied bool and enqueues CHANGE/BOOLEAN after the reducer. |
| Standalone Radio | Retained Radio uses separate select-only behavior and its styled presentation. | Its existing Change projects as LEGACY. RadioGroup emits selected Item identity through the selection contract. |
| Item and other checked nodes | Checked can mean group selection, branch expansion, or owner-defined state. | Preserve each producer's existing projection. There is no generic BOOLEAN subscription for arbitrary checked nodes. |

The three BOOLEAN producers capture the origin generation, the frame and the
applied 0 or 1 in legacy and typed fields, with empty text. Separate input
evidence is unavailable. A Settings Checkbox or Switch uses the same producer
through `bridge_settings_field_change`. An explicit Settings page reset can
enqueue the applied default between frames. V1 carries frame zero and clears
HAS_FRAME in that case. Typed dispatch must accept the coherent absent frame
and preserve it, as manual polling and legacy dispatch already do. A headless
Settings reset regression in every binding protects this path. The bridge can report at most one aggregate change per
owner submission. A later setter can change live state without changing a copied
record. Programmatic `set_checked` is silent. Disabled, inert, omitted and
removed components continue to use their existing routing and generation rules.
No new loading state or event is implied.

## Callback and compatibility contract

- Expose one optional Boolean Change handler for eligible owners. The value is a
  native language bool with the existing V1 metadata and legacy snapshot. The
  handler is synchronous during ordinary post-step dispatch.
- Typed delivery takes precedence over ordinary Change for a record, with at
  most one callback. A cleared handler restores ordinary Change on later
  records. Unrelated records and existing callback timing, ordering and counts
  remain consistent with each binding's current dispatch.
- Use the initial V1 layout/version as the capability. BOOLEAN is an initial
  payload, so neither bridge symbol negotiation nor any native optional value
  mask gains a new bit. For boolean-only dispatch, use the existing initial V1
  poll or an already active ButtonGroup poll on the same FIFO. With other typed
  categories active, use their existing combined poll. Initial-V1-only providers
  can participate. Pre-V1 providers keep ordinary dispatch and reject typed
  opt-in before changing builder ownership or replacing a handler.
- Use the same bounded text capacity as ordinary dispatch unless another active
  feature already enables larger text. A capacity failure leaves the live
  record available to the existing manual poll/retry path. Validate known
  producer kind, CHANGE tag, identity, and exact applied bool before invoking a
  typed handler. Never synthesize a Boolean Change from an unrelated legacy
  value.
- Builders retain their closures while installed. Clearing, owner removal and
  application disposal release them. The callback observes a copied record
  already removed from the queue. Keep each binding's current mutation,
  exception and shutdown rules. Rust may borrow its owning snapshot for the
  call. A client can copy it to retain it. Manual polling consumes the same
  record without dispatch.
- The return value cannot reject a change, consume input, control propagation or
  prevent a platform default. These are applied notifications after reduction.
  Immediate C remains the route for synchronous controlled change requests.

## Alternatives and slices

Parsing the legacy checked field is possible for these three owners but would
bypass V1 identity and kind checks. Making every implicit legacy dispatch run
through V1 would change older-provider availability and unrelated capacity
handling. A second FIFO would change ordering and removal behavior. Forwarding
the immediate requests would change state authority and callback timing.

| Surface | Existing support | Proposed implementation |
| --- | --- | --- |
| Immediate C | Controlled typed requests plus existing aggregate mutable facades | Existing contracts remain authoritative. |
| Retained C | Initial V1 manual typed polling | Reuse unchanged. |
| Python | Initial V1 manual poll and ordinary Change | Implemented `on_boolean_change` and a [runnable preferences form](../../bindings/python/examples/boolean_callbacks.py). |
| JavaScript and TypeScript | Initial V1 manual poll and ordinary Change | Implemented `on_boolean_change`, independent addon capability, and checked [JavaScript](../../bindings/node/examples/boolean-callbacks.cjs) and [TypeScript](../../bindings/typescript/examples/boolean_callbacks.ts) forms. |
| Go | Initial V1 manual poll and ordinary Change | Implemented `OnBooleanChange` and checked the [preferences form](../../bindings/go/examples/boolean_callbacks/main.go) with shared and bundled providers. |
| Rust | Initial V1 manual poll and ordinary Change | Implemented `on_boolean_change` with borrowed snapshots and checked the [preferences form](../../bindings/rust/examples/boolean_callbacks.rs) with shared and bundled providers. |

Test real pointer and keyboard changes, coalescing where supported by the legacy
producer, interleaving with an ordinary activation and another typed category,
historical values after silent setters, handler removal and fallback, disabled
controls, manual polling without replay, and an unavailable or initial-only
provider. Existing native C request tests continue to verify acceptance,
consumption and input evidence at their actual dispatch boundary.
