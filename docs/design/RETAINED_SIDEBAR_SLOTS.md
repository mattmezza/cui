# Retained Sidebar pinned content

## Coverage at the checkpoint

| Path | State and results | Callbacks, payloads and lifetime |
| --- | --- | --- |
| Immediate C Sidebar | The owner supplies collapse state, cache and visible entry descriptors. Header and Footer compose outside the scrolling body. | Synchronous content callbacks receive a borrowed theme and effective collapsed state. Child controls own their interaction results. |
| Immediate C Sidebar menu | Entry activation, caret toggling and controlled expansion are separate. | Typed activation and expansion requests carry available input evidence. Legacy row callbacks keep their timing. |
| Retained C Sidebar | The app owns a stable Sidebar node and up to 64 ordered Item children. `checked` controls Icon collapse. The selected Item is independent of keyboard focus. | A legacy Item activation updates selection during step, queues the Sidebar Change and then the Item Click. The queue owns its records and applications drain it after step. |
| Retained C pinned content | Authored pinned descendants are available through immediate C. The retained Sidebar accepts Item children. | The ordinary retained Button already queues a Click on activation and identifies itself by its node handle. |
| Python, JavaScript, TypeScript, Go and Rust | Flat retained Sidebar and its existing setters and events remain supported. | Pinned region creation will initially be a C API. Language helpers remain pending. |

Coverage references [immediate C Sidebar](../../include/cui/cui_sidebar.h),
[typed menu events](../../include/cui/cui_sidebar_events.h),
[retained rendering](../../src/bridge/cui_bridge.c) and
[retained keyboard checks](../../tests/unit/test_bridge_selection_notifications.c).
The [frozen Sidebar reference](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/website/component/sidebar.md)
shows separate header, navigation and footer content.

## Proposed contract

Add `cui_bridge_sidebar_slot_create_v1` for the Header and Footer of an
existing Sidebar. A slot is a retained Column with ordinary child nodes. Give
each slot an application key and return its normal handle. Support one slot per
role. A missing or empty slot uses no pinned space. Keep both slots outside
the 64-item body limit. Removing a slot invalidates its descendants and pending
targets through the ordinary node lifecycle.

Reuse the immediate Sidebar's Header and Footer callbacks. The scrolling
body takes the remaining height and follows the existing selection and
focus-reveal rules. In the first slice the authored regions render in the
expanded rail. Icon collapse omits them and retains their nodes so expansion
can restore them. The application can keep its expand button outside the rail.
Separate compact presentations can follow after the expanded API is exercised.

Use Row, Column, Label, Icon, Avatar and Button descendants in this slice.
Propagate disabled ancestry and keep the pinned controls in normal visual Tab
order. A slot is structural. A Button in a slot owns its pointer, keyboard or
accessibility activation and uses the ordinary Click record. The activation
leaves Sidebar selection and scroll offset alone. An application handles the
Click after step and can then show the account menu or update the active page.
Omitting a slot on collapse skips its submission and withdraws its targets.

## Alternatives and implementation

Wrapping the Sidebar with sibling rows addresses simple fixed-height layouts.
A named region uses the same parent and clip as the rail and lets its measured
height participate in body layout. A generic child Item would scroll and also
inherit selection behavior. A separate custom event would duplicate the
ordinary Button event and add another drain path.

1. Add the factory, placement and child support without changing legacy Item
   creation or activation. Keep the region contract in the C bridge header.
2. Verify pinned bounds while the body scrolls, mouse and keyboard activation,
   targeted accessibility activation, selection independence, collapse, disabled
   ancestry, duplicate roles, capacity and removal.
3. Document a runnable native workspace with a pinned header and account
   Button. Record C availability and binding omissions in the existing source
   metadata and regenerate distributions.

The Sidebar family remains partially verified. Hierarchical retained items,
compact authored regions and physical assistive-technology acceptance are open.

## Compact rail checkpoint

| Path | Current ownership and behavior | Proposed addition |
| --- | --- | --- |
| Immediate C | Sidebar sections receive the effective Icon collapse state synchronously. Menu Items can draw caller-authored artwork. The app holds the Item state and callback userdata. | Reuse section and icon-content submission as it exists. |
| Retained C | The app owns keyed Items and expanded sections. A visible Item queues Sidebar Change then Item Click during step. Pinned Buttons queue only their own Clicks. Applications drain owned records after step. | Allow one decorative Icon child on each Sidebar Item and two independent compact section roles. Keep the event records, ordering and lifetimes. |
| Python, JavaScript, TypeScript, Go and Rust | Existing flat navigation and events remain supported. | Document compact C slots and Item artwork as C availability. Dedicated language builders remain open. |

Keep the Item's text as its accessible name in both layouts. Its Icon
draws inside the row and has no independent semantic target or event. Reuse
the existing retained Icon catalog and owned SVG configuration. An
unconfigured Icon draws nothing. The app holds the same Item, Icon and
selection while switching the presentation. There is no new handler,
userdata ownership, input dispatch, value proposal or propagation behavior.

Extend the existing factory with Compact Header and Compact Footer roles,
each available once outside the 64-Item body. Only the active pair is
submitted. Omitted nodes stay live. Normal frame omission withdraws their
input and accessibility targets. There is no implicit focus transfer between
a pair of unrelated, app-authored controls. Ordinary removal releases the
section subtree or the Icon and its resource reference.

Reusing the Icon child preserves the typed SVG presentation API and allows
custom art and color. A string-only icon property would constrain the rail to
catalog names. Separate per-mode Columns give the app control of the narrow
rail geometry. Sharing the expanded Column would require implicit truncation
or an extra responsive condition on each authored descendant.

1. Extend the existing creation and rendering paths. Preserve the existing
   numeric roles and ABI. Use the same retained handles and event queue.
2. Verify layout, visible artwork, one activation for mouse, touch,
   and keyboard, accessibility focus and pinned Button activation, disabled
   and omitted controls, resource ownership, and round-trip collapse behavior.
3. Demonstrate both rail presentations in the C workspace. Update the guide,
   binding coverage and generated consumer resources.

## Retained hierarchy checkpoint

| Path | State and scope at checkpoint | Existing interaction |
| --- | --- | --- |
| Immediate C menu | The application owns the tree descriptors. Branches use component-owned state or a caller-owned expanded boolean. The outer Sidebar virtualizes caller-supplied entries. | Rows activate independently of carets. Controlled carets deliver a synchronous typed expansion request with available input evidence. |
| Retained C | An Item has one optional decorative Icon. The Sidebar owns the selected handle. Direct Items have a 64-Item limit and each owns an outer virtual entry. | Row activation produces Sidebar Change followed by Item Click during step. Both records are drained from the existing queue. |
| Bindings | Python, JS/TS, Go and Rust offer the existing flat builders. | Existing callbacks and polling remain supported. Nested authoring and Sidebar disclosure helpers remain C-only. |

Allow Items to own child Items and one Icon. Keep one outer virtual entry per
top-level branch. The immediate menu renders the branch and handles its
caret, indentation, focus and same-frame child submission. Use at most 64
Items per level of siblings and 32 Item levels. The existing application node
budget bounds the total. An expanded branch is the unit of virtualization.
Use branch height estimates when its open descendants change away from the
viewport. Reuse per-Sidebar descriptor storage sized to the largest visited
branch. Add no public record or allocator.

Use set_open and get_open for retained Item expansion. The app can set the
intent before it adds children. Icon collapse hides descendants but preserves
their open and selected state. The normal frame omission rules withdraw
hidden input and accessibility targets. The Sidebar and a disabled branch
disable descendant rows and carets. A user caret action synchronously applies
the existing controlled request to the retained storage. It queues the
existing disclosure CHANGE with the Item as origin and the Sidebar as owner.
Each accepted change has its own copied value and available source/index.
Reads and programmatic settings enqueue nothing.

Use set_selected and get_selected for any Item that belongs to the Sidebar,
including one inside a closed branch. Opening a branch leaves selection alone.
Activating a row leaves its open state alone and keeps Sidebar Change, then
Item Click. The copied selection includes the full descendant handle.
Removing a selected Item or one of its ancestors clears selection. Normal
subtree removal invalidates handles and skips queued records with dead
origins. A surviving Sidebar record remains a historical snapshot.

Replacing each branch with independently virtualized child rows would admit
larger open branches within the same frame budget, but would require defining
when a caret changes the virtual row list, adjusting focus reveal, and
duplicating or extracting row layout. An independent Tree control inside the
Sidebar would split navigation and expansion ownership. Reuse the current
immediate Sidebar interaction and rendering paths. Nesting adds no general
event dispatcher, propagation or callback lifetime rules.

1. Implement C Item creation, state and removal with ordinary handles.
2. Render expandable branches and typed caret observations. Verify repeated
   changes, quiet setters, selection snapshots, input, clipping and omission.
3. Add nesting to the existing workspace example and update the C guide,
   source metadata, binding limits and generated consumer skill.
## Direct accessibility activation of Sidebar rows

Sidebar rows are focusable TreeItems. The previous surface accepts pointer,
touch and keyboard activation on the row and a targeted accessibility
Activate on its separate submenu button. The row's legacy callback runs
synchronously before its typed observer. Retained C turns a row activation
into a Sidebar Change followed by an Item Click. The submenu button uses a
separate expansion path.

Opt individual enabled Sidebar rows into Core's existing activation
capability, as Tree already does. Route each accepted accessibility event
through the same row reducer. Its typed metadata uses the original action
index and genuine accessibility snapshot. Focus stays independent of
activation. Row expansion follows the caller's existing click-to-open or
click-to-toggle setting. Retained C continues to separate caret expansion
from row selection and to use the existing queue layout.

Core validates the previous and current semantic targets. Disabled, inert,
layout-only or omitted items cannot activate. Collapsed descendants are
omitted. A mounted item can activate by identity while clipped by its scroll
viewport. Use a separate focus action to reveal it.
Browser semantic clicks forward this action and semantic focus uses the
existing targeted focus path.

Changing the global TreeItem allowlist would also make unrelated TreeItems
actionable. Forwarding synthetic coordinates would lose the target identity
and fail when the row is clipped or moved. The per-row capability uses
existing public types, retained layouts and dependency direction.

Verify immediate C legacy and typed callbacks, ordering, multiplicity,
disabled and omitted items, retained selection and expansion separation, and
the actual Chromium semantic mirror. Existing language builders can render
their current flat Items through a matching provider. This slice adds no new
foreign API, retained payload shape or platform adapter.
