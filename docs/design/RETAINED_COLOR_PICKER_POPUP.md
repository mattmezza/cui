# Retained ColorPicker popup checkpoint

| Existing path | State and input | Timing and lifetime |
| --- | --- | --- |
| Retained inline ColorPicker | The node owns packed RGBA and inline HSV reducer state. Owner setters change color silently. | Input updates the value during submission. One applied Change snapshot enters the existing FIFO, including the legacy packed value and hex text. An optional typed view exposes RGBA. |
| Immediate popup | The caller owns the address-stable entry and popup state. A swatch or complete hex submission commits. Optional HSLA controls apply a live batch. Escape and an outside press dismiss. | The shared popup reports lifecycle, commit or channel evidence synchronously after composition. Lifecycle precedes commit. Copied results carry the same facts. Palette, handlers and userdata are borrowed for the call. Disable and omission withdraw silently. |
| Foreign builders | Python, JavaScript, TypeScript, Go and Rust author the retained inline picker. | Existing RGBA polling and builder callbacks continue. New configuration and typed notices are scoped to retained C. |

## Contract

Add an optional copied V1 popup configuration on a ColorPicker node. Null
restores inline presentation. A bounded RRGGBBAA palette is optional. An empty
custom palette uses theme swatches. Separate flags expose HSLA channels and opt
in to popup interaction capture. The node owns its editor, palette and popup
state. A successful option update preserves popup and editor identity. Removing
the node or its popup configuration releases that storage. The owner sets and
reads packed RGBA via the existing entry points. A setter replaces the draft
and updates the committed color silently. It preserves the prior model on
failure. Use nearest-byte formatting and snapshots for the retained RGBA facade so
byte-authored swatches and hex confirm with their original bytes. The immediate
API retains normalized float HSLA values and its existing truncation policy.

Reuse the immediate popup with the app viewport, shared design size and host
clipboard. The node label names the trigger. A viewport smaller than the
renderer minimum withdraws and temporarily disables the trigger. The existing
inline part-bounds API applies only to inline presentation.

Copy an applied RGBA Change into the existing queue whenever the packed value
changes, including a live channel batch. When interaction capture is enabled,
add at most one lifecycle edge and one terminal Commit from the same submission.
Order within that submission is RGBA Change, lifecycle, Commit. A same-color
selection still commits. The typed-only payload reports trigger, Escape,
outside press, swatch or hex reason. Source and event index are flagged only
when supplied by the reducer. Commit carries the previous and applied packed
colors and, for a swatch, its zero-based palette index. Disable, omission and
configuration updates are silent. Draft edits and previews produce no queue
record. Channel movement can retain float precision internally even when the
packed value is unchanged.

Use one optional V1 payload bit and a distinct Commit kind. These records are
fixed-size copies and share the normal FIFO with existing notifications. Older
pollers consume and skip the optional records, while they still receive RGBA
Change through their original projections. Reading a record cannot redispatch
or repeat a mutation. Delivery has the same prefix and capacity rules as the
existing queue. Applied values and input consumption are independent of
notification admission. Removing the origin makes undrained records stale.
Input acceptance, scope routing and focus restoration stay in the existing
popup, and the host owns platform default prevention. There are no new
retained callbacks or shutdown/reentrancy rules.

## Alternatives and verification

Replacing the inline picker would change existing layouts and hit targets.
Inferring Commit from Change would lose same-color confirmations and confuse
live changes with terminal actions. A separate queue would lose relative order
and add memory. Reusing the immediate presenter and retained FIFO preserves
these behaviors within bounded ownership.

Verify the original inline API, copied configuration, pointer and accessibility
opening, keyboard hex confirmation, same-color and swatch commits, channel
edits, dismissal, silent owner sync and withdrawal, stale origin pruning,
capacity and legacy projection. Update source metadata, bundled SDKs and
consumer guidance. The WASM gallery already uses the shared immediate presenter.
