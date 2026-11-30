# Settings group virtualization design checkpoint

The frozen Settings page uses a variable-height list of matching groups. It
can position a selected group before that group has been rendered, and keeps
the page header outside the scroll viewport.
[Upstream Settings page implementation](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/setting/page.rs#L122-L238)

## Implementation status

The immediate C workspace and submission API are available in
`include/cui/cui_settings_events.h`. The headless suite covers the bounded
window, group jumps, measured reflow, wheel scrolling, reset and popup omission.
[Immediate C usage](../SETTINGS.md#virtualize-a-long-settings-page)

Retained C owns the workspace through `cui_bridge_settings_set_virtualization_v1`
and can jump to a group by handle. The gallery's 48-workspace mode shares
its model with the native C example.
[Retained C usage](../SETTINGS.md#virtualize-a-retained-c-settings-page)

## Behavior before virtualization

| Concern | Immediate C | Retained C |
| --- | --- | --- |
| Group identity | Page and group indices form stable component IDs within an authored page snapshot. Moving indices changes component identity. | Retained page and group nodes build the same ordered snapshot before rendering. |
| View and navigation | Caller-owned page state retains pixel scroll, exact laid-out bounds and pending group navigation. A group jump uses bounds from a submitted frame. | Settings owns its page state and uses the same component renderer. |
| Content and results | A group is visible when any item matches the query through its title, description, keywords or custom matcher. All matching groups submit layout and their child controls. Filtering and reset operate on the model. | Retained descriptions compose passive children. The Step queue snapshots applied field and navigation events. |
| Lifetime | Content callbacks are synchronous. Caller-provided arrays, state, handlers and layout tracking storage follow the existing submission lifetimes. | Bridge payloads are copied into the existing queue. Children remain in the retained tree while the Settings node lives. |

Source authorities are `src/base/cui_settings.c`,
`src/components/cui_settings.c`, `include/cui/cui_settings.h`,
`src/bridge/cui_bridge.c` and `docs/SETTINGS_EVENTS.md`.

## Proposed behavior

Add an optional per-Settings bounded viewport model with per-page
variable-height group geometry. Preserve the current entry points and public
state/options layouts. Immediate C explicitly supplies the new model at
submission. Retained C owns it within its existing page and group limits.
Allocate capacity before the first frame. A replacement page snapshot or a
change to the order of groups invalidates that page’s measurements. Allow the
application to invalidate them explicitly after other external content changes. Use existing Settings item/group IDs and event entry points.

Use the existing virtual prefix/anchor helpers to lay out matching groups
within the scroll viewport and a small overscan interval. Scrollable keeps
routing wheel, touch and scrollbar input. Render each mounted group at its
natural height. Collect group bounds after layout, reconcile height changes
before the following submission and preserve the first visible group and its
logical offset when a group above it changes size. Width or design-scale
changes invalidate affected measurements. An initial estimate provides a
view before real measurements settle.

Resolve requests to jump to a group by its index in the filtered model. A
pending jump takes precedence over an old viewport anchor and can target an
unmeasured group. Search retains existing selection and page fallback rules. Consume an invalid
request after the current snapshot has definitively excluded its target.
Reset availability, reset application and public visible counts continue to
include model entries beyond the mounted viewport.

Omitted controls emit no field events. Existing built-in children keep the
same IDs and callback timing. The virtual frame does not replay applied field
callbacks during measurement. Collect measurements from the ordinary layout
submission and keep their destination storage alive through frame end. A focused group or a group with an open field
menu needs an explicit lifecycle policy at the mounting boundary. Exercise
shared focus cleanup and stale popup input before enabling the retained path.
Apply a bounded overscan window. An allocation or capacity failure should
leave the established Settings path available and make the outcome observable
to callers who opted in.

## Alternatives considered

- Fixed group heights would require applications to precompute responsive text
  and custom content measurement.
- Item-level virtualization would need separate geometry for group chrome,
  titles, footers and composed rows. The frozen page uses groups as the
  virtual items.
- Eagerly measuring every group through its render callback would invoke
  custom code for offscreen groups. It would retain the current composition
  cost and risk duplicate side effects.
- Reusing the styled VirtualList row renderer directly would impose its
  sized row container on Settings group layout. The shared prefix and anchor
  model supports intrinsic Settings group heights.

## Verification and slices

1. Add model-level tests for a filtered group snapshot, a jump to an
   unmeasured group, height refinement above the viewport, capacity and
   width invalidation. Capture the old all-mounted path in the fixture.
2. Add the optional immediate C entry point and a runnable large Settings
   example. Test that only a bounded number of groups invoke render, that a
   distant selected group mounts, and that reset, disabled state and
   callbacks retain their existing behavior. Test mixed heights and Resize
   with actual group bounds.
3. Add the retained bridge path and enable a large-page gallery mode.
   Verify field omission, popup closure, navigation, touch and unchanged-frame
   quiescence. Document retained C and language coverage in the component ledger.

Current binding support remains the existing Settings path. Each slice must
record its actual tested support before the feature ledger changes.
