# Retained scalar callback checkpoint

Audited at `d21593d1`. The existing [opt-in scalar wire](../BRIDGE_VALUE_NOTIFICATIONS.md#complete-scalar-producer-allowlist)
already captures the applied value in the same record as ordinary Change.
This slice adds typed owner handlers over that record.

## Producers and ownership

| Owner | Retained reduction and timing | Payload and limits |
| --- | --- | --- |
| Slider | The ordinary bridge Slider reduces input using one local float. When the reducer reports a change, the bridge writes the result then enqueues one aggregate CHANGE. | The stored double represents the actual float result. SliderModel has its own request, receipt and gesture protocol. |
| NumberInput | One submission reduces edits and steps on the bridge-owned numeric value and draft. The existing `result.changed` queues one aggregate CHANGE with the already updated value. Under Settings, the field callback queues the same record on edit and changed page reset. | The stored double preserves precision. Incomplete numeric drafts have no distinct scalar notification. |
| Rating | The default and configured presentation paths update a float. The bridge stores the new value and enqueues on the existing change branch. | Float precision, including half steps when configured. The readonly and disabled reducer rules still apply. |
| Pagination | The reducer operates on a page number. The bridge stores the new page and enqueues on the existing change branch. | The existing double representation of the chosen page. The payload adds no independent integer domain. |
| Progress and other numeric-looking controls | Progress only paints. Other models use their existing protocols or legacy records. | No new notification producers in this slice. |

The bridge captures the finite numeric value alongside its matching legacy value,
owner slot and generation, kind and any available frame. A Settings reset invoked
between frames has no frame flag. The four producers have no scalar
text or selected handle, and carry no input source, pointing device, event index
or modifiers. Change reflects the reducer's aggregate result. Applications
cannot infer individual gesture phases or a commit from this notification.
Programmatic value and range changes keep their existing silent setter behavior.
Disabled and unsubmitted controls follow existing routing and composition.
Queue exhaustion can follow a mutation and retains its established prefix.

## Dispatch contract

- Offer `on_scalar_change` or the binding's equivalent for the four owners. Reuse
  the existing owning scalar notification type where it already fits the
  binding's callback conventions. It contains the numeric value and captured
  metadata. Rust can borrow its owned snapshot for the duration of the call.
- Check the V1 symbols, exact layout, version and SCALAR bit before changing
  mounted handler ownership or beginning a mount that registers a handler.
  With no handler, ordinary Change continues using the existing path. Clearing
  the last handler drops its callback dispatch opt-in on the next dispatch.
- Route on the shared FIFO, including interleaving with ButtonGroup and other
  already active typed categories. Opt in only to active categories. Typed
  dispatch uses the ordinary 4097-byte text bound for this category. A capacity
  error leaves the record available for manual retry. Another active feature can
  keep its existing larger text allowance.
- When a typed owner is registered, validate that the record is a CHANGE, its
  owner and node kind match the registered handle, its metadata is coherent and
  it carries the finite value in both scalar and legacy fields. Reject malformed
  records after the successful consuming poll. Record order and multiplicity
  remain those of the existing queue.
- Dispatch calls one typed handler in place of ordinary Change for that record.
  For an active dispatch category, later records use the handler then
  installed or fall back to ordinary Change. Enabling a previously inactive
  category during a callback takes effect on the next dispatch. Manual polling
  consumes the record from the same queue without calling handlers. The record and its value survive later
  writes, removal and shutdown as owning copies or explicitly cloned snapshots.
- Keep existing callback mutation, exception, removal and shutdown rules.
  Callbacks run synchronously after step. They observe an applied value and
  cannot reject it, consume input, affect propagation or prevent platform
  defaults. The separately documented immediate C and SliderModel contracts
  retain their current authority.

A callback could receive a projection of legacy `Event.value`, but that would
bypass the advertised typed category and its producer validation. A queued
second copy would change ownership, ordering and capacity. Forwarding immediate
requests would change authority and native dispatch timing.

## Coverage and slices

| Surface | Existing support | Slice |
| --- | --- | --- |
| Immediate and retained C | Existing component contracts and opt-in retained scalar polling. | Preserve C ABI and reducers. |
| Python | Owning manual scalar poll and ordinary callbacks. | Implemented `on_scalar_change` and a [runnable order preview](../../bindings/python/examples/scalar_callbacks.py). |
| JavaScript and TypeScript | Owning manual scalar poll and ordinary callbacks. | Implemented `on_scalar_change`, [Node tests](../../bindings/node/test/scalar-callbacks.test.cjs), [TypeScript shape checks](../../bindings/node/test/scalar-callbacks.types.ts) and [runnable order previews](../BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-numeric-changes). |
| Go | Owning manual scalar poll and ordinary callbacks. | Implemented `OnScalarChange` and `SetScalarChangeHandler` with bundled and shared bridge checks. [Tests](../../bindings/go/cui/scalar_callbacks_test.go) · [Order preview](../BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-numeric-changes) |
| Rust | Owning manual scalar poll and ordinary callbacks. | Implemented `on_scalar_change` and `clear_scalar_change_handler` with bundled and shared bridge checks. [Tests](../../bindings/rust/tests/scalar_callbacks.rs) · [Order preview](../BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-numeric-changes) |

Existing C tests cover all four producers, double precision, queue exhaustion,
legacy interleaving, disabled and omitted owners, and manual retry. Existing
binding tests exercise the scalar wire and capability negotiation. Each callback
slice will cover real input, aggregation and FIFO order, a silent overwrite,
ordinary fallback, manual consumption, lifetime and unavailable capability.
Use synthetic cases for malformed dependencies or oversized payloads and
report them separately from real UI events. See
[C queue tests](../../tests/unit/test_bridge_value_notifications.c) and
[Python polling tests](../../bindings/python/test_value_notifications_v1.py).
