# Retained control cursors

| Surface | Current owner and lifetime | Cursor evidence and dispatch |
| --- | --- | --- |
| Core cursor | A semantic owns a cursor value for the submitted frame. The completed snapshot owns the effective clipped hit regions. | The host reads the captured or topmost hovered enabled semantic after layout. This read supplies presentation only. |
| Immediate Button and selection controls | Options and inputs keep their existing lifetimes. Button can choose a custom cursor through its options. Immediate C can name a submitted control with the Core cursor setter. | Cursor changes do not invoke callbacks, affect tab order, or consume input. |
| Retained Button, Checkbox, Switch, Toggle and Radio | The bridge owns retained control config, and child IDs identify the same controls in compound layouts. | The bridge has one event queue. Cursor presentation is independent of that queue. |
| Compound native parts | Disclosure triggers and Notification Close have dedicated cursor fields. Edit controls, scrollbars and divider parts have built-in policies. | Each cursor applies to the submitted semantic of its own part. Native adapter fallbacks remain adapter policy. |

Add an owner-thread retained C setter for Button, Checkbox, Switch, Toggle,
standalone Radio and the Items of a RadioGroup. Reuse the existing portable
cursor constants. An explicit default arrow and inheritance of ordinary
component paint are distinct. Clearing an override restores the existing
default. Unsupported kinds and invalid cursor values are rejected
without changing state. Keep the override on the node and release it with
the node. There is no extra per-frame traversal or allocation.

Reuse ordinary Button options on standalone Buttons and children within
joined ButtonGroups, named Dialog and Notification action slots and virtual
DataTable cells. Publish the overrides of other supported controls on
their existing semantic IDs, after their own semantic details. This leaves
enabled, disabled, omitted, inert, clipped and modal eligibility with Core
and preserves original pointer and touch routing. There is no cursor change
event, host operation, or capture extension.

A setter that accepts every kind would imply a single semantic on compound
controls. Those controls can have independently authored parts, such as
edit fields, resize handles and scrollbars. Keep existing part-specific
APIs in place and leave compound route expansion for a subsequent review.

The gallery uses immediate C to demonstrate the same shapes and existing
input evidence. This slice adds a retained C setter and matching native and
browser checks. The foreign builder facades do not expose the new setter yet.
