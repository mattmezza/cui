# Retained Notification slot checkpoint

The beta roadmap calls for richer retained Notification content. Applications
should be able to mount custom inline content below a title and message, and
offer several independent actions in a card. The existing shared stack owns
the viewport, close target and timer. [Beta roadmap](../../BETA_VERSION_ROADMAP.md)

## Existing contract

| Path | Ownership and lifetime | Result and dispatch |
| --- | --- | --- |
| Immediate Notification | The caller owns entry storage. Descriptors copy scalar fields and borrow strings, callbacks and user pointers for the lifetime of the active entry or OS registration. The host can reject system delivery at push time. | Body action, custom action and completed Close use existing callbacks. Custom content and action functions render synchronously. |
| Retained Notification | The app copies text and holds its node and optional action Button in the bounded retained tree. Existing cards borrow their title and detail from the immutable strings on the live owner. The stack advances after main-tree submission. | Body activation dismisses the card and queues an owner Click. Dismissal by Close, auto-hide or application request produces one existing owner Close after exit. |
| Retained action Button | The app owns its copied key, style, state and handle until removal. It renders in a clipped lane beneath the body at the current card width. Removing the action or owner invalidates the child handle. | Each accepted action activation queues the existing Button Click on the child. It leaves the card open. Polling and language callback dispatch drain the same queue. |
| Hidden or ending cards | The stack still measures the card with the existing inert or layout-only policy. A present action can hold focus and pause the auto-hide timer. | A hidden or ending card cannot produce a new child activation. The ordinary poll skips stale records after removal or slot reuse. |

The existing fixtures cover handle ownership, copied keys, capacity, direct
action placement, keyboard, pointer, touch, accessibility activation, and
timer pause. Ordinary C callbacks and the old facade remain the regression
reference. [Bridge fixture](../../tests/unit/test_bridge_notification_action.c)
[Immediate contract](../STATUS_COMPONENTS.md#notification)

## Proposed C contract

Add the optional `cui_bridge_notification_slot_create_v1` factory with two
roles, `CUI_BRIDGE_NOTIFICATION_BODY_V1` and
`CUI_BRIDGE_NOTIFICATION_ACTIONS_V1`. Each creates one ordinary Column with
a distinct key and handle under the Notification. The body column follows
the built-in text. The actions column follows the complete body. Columns
stack their children by default so multiple actions can fit at narrow widths.
An application can mount a Row inside them. A row whose content exceeds
the card width remains clipped. The Close lane remains separate from both
slots.

Each slot is independently optional. The existing direct action Button can
coexist with Body and shares the action position with Actions. Selecting
both action authoring routes returns a state error and leaves the original
child and output handle intact. Ordinary direct children continue to be
rejected. Both factories are owner-thread operations between steps. Mounting
or removing a slot while a card is open changes the next submission. Card
lifetime, timeout and Close queue behavior stay with the existing stack.
Closing a card keeps the authored subtree available on its next opening.
Removing its owner recursively removes both slots.

The first C slice admits ordinary inline text, media, grouping, status and
editing controls. It checks descendants too, so an app-wide Notification,
new modal, or another independently managed surface cannot escape the
clipped card through a child Row. Further families need evidence about
their portal, focus and removal behavior before admission. The implementation
will document the supported kinds. The existing app depth and node capacities
apply. The slot root can use ordinary spacing, text defaults and shadows.
Child controls use their existing styling and event APIs.

Events retain the child's type, frame, slot and generation through the
ordinary admission and polling path. No extra Notification action event
is queued. A child Button or value change has no implicit dismissal effect.
An accepted body activation and the completed owner Close still take their
existing queue positions. Adding slots introduces neither new acceptance
rules nor separate input propagation. The app can dismiss a card from its
ordinary callback or poll handler after stepping.

## Alternatives and staged delivery

- Multiple direct Buttons would solve the two-action case but leave no
  composition or way to add a body.
- General direct children would make it ambiguous where a child appears
  and how it interacts with the existing single-action Button.
- Two named columns reuse existing ownership, builders, style and event
  delivery. They require only a versioned factory and localized rendering
  hooks. The public immediate descriptor and event wire layouts stay valid.
- Keep card-level style targets for a subsequent slice. The bridge node
  identity is different from the painted stack card. Resolve the real
  card and Close targets per frame before offering a styling API for them.
  [Shadow target mapping](COMPOUND_SHADOW_PARTS.md#future-bridge-mapping-main-is-not-automatically-root)

| Slice | Evidence before calling it implemented |
| --- | --- |
| Optional C slots | Author and render two regions, verify geometry and disabled/inert descendants, exercise ordinary action/value records, coexistence with a legacy Button, action conflicts, removal/reuse, reopen and timer ownership. Keep the legacy fixture passing. |
| Python and JS/TS | Expose an optional capability and child authoring with the existing mount validation. Run a headless reports app and older-provider compatibility case. |
| Go and Rust | Expose matching capability and slot authoring. Run the example and queue/lifetime checks against bundled and shared providers, plus the older-provider fallback case. |
| Retained card styling | C and all five language builders support the authored card shadow. Other style properties and renderer-specific proof remain open. [Card shadow checkpoint](RETAINED_NOTIFICATION_CARD_SHADOWS.md) |

## Implemented C slice

The optional C factory and inline renderer implement the proposed slots.
The supported kinds and build example are in the [consumer guide](../NOTIFICATION_COMPOSITION.md).
Immediate custom descriptors, OS delivery and host callback ownership keep
their contracts.

## Implemented Python slice

`notification_slot` creates a Column with a named role. The builder checks
direct ownership and conflicts before attachment, and preflights descendants
and the optional factory before allocating the native tree. Node callbacks
continue to drain through the ordinary queue after `step`. Headless tests
exercise a two-action card, reusing it after Close, Body plus a legacy Button,
and the single-Button fallback against a provider without the optional symbol.
The [Python workspace](../bindings/bridge/examples/notification_composition.py)
also has an SDL launch option.

## Implemented JavaScript and TypeScript slice

The Node addon probes the factory in its linked provider. The JavaScript
builder preflights the full tree and reuses the existing post-frame dispatch.
Removing an Actions column drops stale queue records and leaves the Body in
place. TypeScript exposes the two roles and types direct children as
`NotificationSlot`. The [JavaScript example](../../bindings/node/examples/notification-composition.cjs)
and [TypeScript example](../../bindings/typescript/examples/notification_composition.ts)
exercise the same Pin, Review and Archive workspace. Tests run headlessly and
verify the legacy Button with a real older shared provider on Linux.

## Implemented Go slice

`NotificationSlot` accepts a typed role. The builder preflights the optional
factory and validates the complete card subtree before mounting. `Dispatch`
delivers existing callbacks after `Step`. Headless tests exercise slot
geometry, inert children, closing and reopening, subtree removal with queued
events, and a Body beside a single Button. The
[Reports workspace](../../bindings/go/examples/notification_composition/main.go)
runs with bundled and shared providers. A real older shared bridge verifies
the single-Button fallback.

## Implemented Rust slice

`NotificationSlot` defines the Body and Actions roles. The optional factory and
fluent builder borrow the app and return ordinary managed nodes. The same
C slot rules apply when authoring between frames. Headless checks exercise
wrong owners and conflicting roles, adding slots while open, the ordinary
event queue, close and reopening, stale child handles and callback release
after removal. The [Reports workspace](../../bindings/rust/examples/notification_composition.rs)
runs with bundled and shared providers. An older shared provider verifies the
single-Button fallback.

## Inline Alerts, groups, disclosure and ratings

The existing slot renderer clips child content to the card and uses the
current retained reducers. The following additions use this same path.

| Descendant | State and events | Fit inside a card |
| --- | --- | --- |
| Alert | Owns copied text and emits no interaction event. | Inline information banner with themed content. |
| GroupBox | Owns the child subtree. Children keep their own state and events. | Labeled inline group with ordinary padding. |
| Collapsible | Owns its open flag. A user toggle queues its ordinary Change after reduction. Programmatic opening is silent. | Details expand within the card. Closed descendants are omitted. |
| Rating | Owns the applied scalar. The ordinary Change and typed scalar projection share the existing queue entry. | Inline hit targets. The existing size, total and clipping rules still apply. |

No new controlled acceptance or synchronous callback route is needed. Adding
a descendant leaves the card timer, body and Close behavior with the stack.
Reject nested global surfaces at any level. Normal parent rules, capacities
and the separate controlled Slider ancestry rules remain authoritative.

Expose a context-free optional query for the provider's supported descendant
kinds. Return zero for unsupported or unknown kinds. A positive result means
the kind is eligible as a descendant, with its normal factory and parent
rules. Bindings use the original allowlist when the new query is absent, and
reject unsupported authored trees before creating native nodes where they
support detached authoring. The query reuses the same check as node admission
so the two stay synchronized. A new slot factory or an out-of-band event
would duplicate the existing ownership and queue contracts.

First verify the C path and public capability with the existing bridge fixture.
Add headless coverage for geometry, typed Rating changes, Collapsible toggles,
disabled and omitted descendants, subtree lifetime and unsupported portals.
Then use the same query in the five language builders and verify both current
and older providers.

### Implemented expanded C slice

The slot-kind query shares the C admission check. The headless workspace
opens an inline details panel and applies a rating with its typed event while
the card stays open. The narrow-card test also covers disabled and omitted
descendants and removing a group with a queued Rating Change.

### Implemented expanded Python slice

`App.supports_notification_slot_kind(widget.kind)` checks the optional
provider query and falls back to the original set if only the slot factory is
available. Mount preflight uses the same check. Tests verify rejection before
native allocation and ordered post-step Collapsible and Rating callbacks.
The Reports example exercises the new content when eligible and keeps the
original workspace available on an older provider.

### Implemented expanded JavaScript and TypeScript slice

The addon maps the optional C query to a boolean and returns null when
the linked provider lacks it. JavaScript uses the original set for that
case and for older addons. Mount validation and the public
`supports_notification_slot_kind(widget.kind)` method use the same check.
The tests cover preflight, ordered callbacks and older providers. The
JavaScript and TypeScript examples both exercise the typed Rating callback.

### Implemented expanded Go slice

`App.SupportsNotificationSlotChild(candidate)` checks the provider query
for the supplied node kind without mounting it. Preflight uses that same
predicate. Tests exercise the ordered disclosure and typed Rating callbacks
with bundled and shared C, and rejection before mounting on a shared provider
with only the original slot factory. The Reports workspace mounts its review
details only when the provider reports each kind as eligible.

### Implemented expanded Rust slice

`App::supports_notification_slot_kind(Kind)` resolves the optional query and
uses the original eligibility set on a shared provider with only the slot
factory. Rust creates nodes immediately, so the native factory enforces
admission on each call. The capability check lets callers select eligible
content before creating nodes. Tests cover ordered Collapsible and typed
Rating delivery, legacy rejection without reserving the child's key, and
slot or single-Button fallback on two older shared providers. The Reports
workspace adds the details panel when all its kinds are eligible and applies
the typed Rating result after the frame.
