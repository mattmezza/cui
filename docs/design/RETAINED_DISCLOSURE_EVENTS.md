# Retained disclosure event checkpoint

Audited at `8b5a5c22`. Immediate C discloses each applied transition through
`cui_disclosure_handler`. The retained C bridge already queues aggregate
Change records. The proposal adds a typed view of those same records and
keeps both entry points and their original aggregation.

## Existing behavior

| Surface | State and results | Timing and lifetime |
| --- | --- | --- |
| Immediate C Accordion | The application owns the expanded bool array. The observer receives the affected item and index, previous and applied values, and available activation evidence. Single-open closes true siblings in model order before opening the chosen item. | Each observer runs synchronously after its write, before final semantics and panel submission. The observer and userdata are borrowed. The pointer-free event can be copied. |
| Immediate C Collapsible | The application owns one expanded bool. Each accepted toggle can notify. The legacy result reports whether any toggle occurred. | Same synchronous borrowed observer contract as Accordion. |
| Retained C Accordion | The bridge copies direct Item bools into scratch for composition, then compares them with the retained Item states. Each net-changed Item receives a Change with the final bool in `legacy.checked`. A batch returning an Item to its initial value is silent. The Accordion itself queues no Change. | Queue after panel composition, in Item traversal order. A copied Item handle and generation identify the origin. Removing an Item or its owner discards that Item's pending records. |
| Retained C Collapsible | The bridge owns the bool and queues one Change for a submission with any toggle, even if the final bool equals its initial value. | Queue after panel composition. The Collapsible is the origin. Removing it discards pending records. |
| Python, JS/TS, Go and Rust | Existing Change handlers and manual polls consume the bridge's aggregate records. No typed disclosure snapshot is exposed. | Callbacks run during dispatch after step. A manual poll consumes the record without invoking handlers. |

Checked setters are silent. Disabled, inert and omitted controls keep current
routing. Accordion single-open can close a disabled-open sibling as a result
of activating another Item. Expanding a panel and animating its presentation
are separate operations. Child events and disclosure enqueue timing stay in
their existing order.

## Proposed C event

- Advertise `CUI_BRIDGE_VALUE_DISCLOSURE_V1` in the V1 capability query.
  Use a fixed-width payload no larger or more aligned than the existing
  20-byte Attachment payload. Preserve the V1 layout, ABI version, queue
  capacity, ordinary polls and all older negotiated projections.
- Return a `CHANGE` with the existing origin and legacy fields. Add the
  historical Accordion handle for an Item or the enclosing Collapsible's
  handle for a standalone control. Copy the expanded values from the start
  and end of its submission. They can match for Collapsible. The terminal
  value must match `legacy.checked`.
- Capture the last observed write for that item during the existing reducer.
  Copy only its qualified source and frame-local event index. For example,
  an Item closed by single-open policy can carry evidence of the input that
  opened its sibling. The source or index may be absent. The wire does
  not include the immediate-mode activation target, model position, total
  writes or animation state.
- Enqueue at the existing call site after panel composition. Preserve the
  original enqueue count and Item order, including when two records share an
  input index or their indices decrease. No additional queue, borrowing or
  retained storage is needed. A small per-item scratch record can bound the
  capture by the bridge's existing 64-item limit.
- Preserve all legacy fields, including `legacy.type`, `legacy.value`,
  text and selected handle. An unrequested category projects as
  `CHANGE/LEGACY`. The queue can fill after the model applied a change.
  Retain the normal prefix, error and stale-origin rules.

The record reports applied state. It confers no right to reject a write or
change consumption, propagation, or platform defaults. Immediate C continues
to observe individual writes using its existing operation-borrowed handler.

## Binding and delivery slices

| Surface | Planned support |
| --- | --- |
| Immediate C | Existing per-write observer. Preserve timing and invocation count. |
| Retained C | Implemented. The opt-in typed aggregate uses the existing manual queue view. [C preferences workspace](../../bindings/bridge/examples/disclosure_preferences.c) |
| Python | Implemented. The interaction poll owns the copied values. The optional Accordion or Collapsible handler takes precedence for its record during dispatch. [Python preferences workspace](../../bindings/python/examples/workspace_preferences.py) |
| JS/TS | Implemented. The addon checks the wire capability and preserves the frame as a bigint. The interaction poll and owner callback produce a frozen snapshot. [JavaScript example](../../bindings/node/examples/workspace-preferences.cjs) · [TypeScript example](../../bindings/typescript/examples/workspace_preferences.ts) |
| Go | Implemented. `OnDisclosureChange` and the interaction poll return an owned snapshot. Bundled, shared and older providers are covered. [Go example](../../bindings/go/examples/disclosure_preferences/main.go) |
| Rust | Implemented. The owner handler borrows the snapshot for the call. Clone it to retain its data. A manual typed poll owns the snapshot. Bundled, shared and older providers are covered. [Rust example](../../bindings/rust/examples/disclosure_preferences.rs) |

The owner handler receives the affected Item or Collapsible. It
replaces ordinary Change for that record while registered, including Item
Change for an Accordion. Clearing it restores ordinary routing. Manual polling
consumes each record once without callbacks. Negotiate the category before
registration or mounting on a dynamic provider. Use the normal dispatch mask
and owner lookup rules. The historical handle survives a copied event's
lifetime. A resolved reference follows the component's lifetime. Handler
retention, callback mutation, removal, and shutdown follow the existing
binding-specific dispatch contracts.

Reusing the generic Boolean category would put Accordion Item changes on
an allowlist designed for standalone Checkbox, Switch and Toggle owners and
would omit the compound identity. Adding a second or per-write retained
queue would change capacity, ordering and timing. Projecting the aggregate
offers a migration path without a new input dispatcher or ownership model.

## Baseline and planned proof

The immediate disclosure, styled bridge, bridge preferences example,
Attachment actions, Tree notifications and value notification baselines
passed on a private X11 display. The C tests cover actual pointer, keyboard
and injected accessibility input, legacy projection, single-open ordering,
multi-toggle aggregation, disabled and silent setter behavior, unrelated
child events, capacity, and removal. A compile-time assertion preserves the
existing payload size and alignment limit. The language slices will
exercise callback/result coexistence, ordinary fallback, and ownership using
small runnable preferences panels. Python, Node and Go have matching and older
provider tests for shared ordering, legacy fallback, no replay, callback-driven
changes, and snapshot and handler lifetimes. The Node tests separately exercise
the C addon decoder with synthetic records and compile the TypeScript example.
Rust checks the real pointer and keyboard paths, ButtonGroup FIFO ordering,
ordinary fallback, manual polling, capture cleanup and cloned snapshot
lifetime with shared and bundled builds. A released older shared provider
exercises the ordinary Change fallback.
The Go tests also exercise the bundled provider.
Physical accessibility verification is
separate from injected input.
