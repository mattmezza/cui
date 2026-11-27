# Compose a retained Notification in C

Use `cui_bridge_notification_slot_create_v1` to add inline controls to a
retained Notification. A card can have a Body column following its title and
message and an Actions column below the complete body. Either column can be
omitted. The columns stack their children by default, so a narrow card can
display several actions without crowding its separate Close target.

The [Reports workspace](../bindings/bridge/examples/notification_composition.c)
shows a status label, a Pin checkbox, and separate Review and Archive Buttons.
It renders headlessly, activates Review, and updates the workspace while the
card stays open.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_notification_composition_example
python scripts/test_local.py --build-dir build -R '^bridge_notification_composition_example$'
```

## Mount, style and handle events

Create the Notification with `cui_bridge_node_create`. Create one column with
`CUI_BRIDGE_NOTIFICATION_BODY_V1` and one with
`CUI_BRIDGE_NOTIFICATION_ACTIONS_V1`, each with a unique key. Add children to
the columns with the ordinary retained factories. Open the card with
`cui_bridge_set_open(app, notification, 1)`. The slots select the wrapped
card layout, including the independent Close lane.

The columns accept normal gap, text-default and box-shadow settings. Set
Button variants and other child styles through the corresponding control API.
A Row is useful when its controls fit together. A row that exceeds the
available width is clipped. The stacked layout is the default for actions
that need to fit narrow cards.

Supported descendants include Row, Column, Label, Badge (including configured
Badge), Avatar, Kbd, Tag, Icon, Image, Button, ButtonGroup, Checkbox, Switch,
Toggle, Slider (including the retained model), Progress, Input, Textarea,
NumberInput, Spinner and Skeleton. The normal parent and capacity checks still
apply. Independently managed surfaces such as other Notifications, Dialogs and
popup controls require their own placement and focus contracts.

Each accepted Button Click or control Change uses the ordinary event record
with the child as its target. Read the existing queue after the step.
Application code can close the card when the result of its work calls for it.
An independent owner Close arrives after the existing exit phase. A disabled
slot makes its children inert. A child can also be disabled through its usual
control API. In a timed card, focusing a slot control pauses the timer.

## Ownership and older providers

The bridge copies slot keys and owns both columns and their descendants.
Removing a column removes its subtree. Removing the card removes both
columns. Closing a card preserves authored content for reuse when reopened.
Slots can be mounted or removed between frames while a card is open.
Earlier handles left in the queue are skipped after their nodes are removed.

The original `cui_bridge_notification_action_create_v1` remains available.
Use it alongside Body, or use the Actions column for several controls. A
card has one action position, so attempting to create both returns
`CUI_BRIDGE_INVALID_STATE`. Duplicate roles and ordinary direct children
also return a state error. A failed factory leaves its output handle intact.

Shared-library consumers can probe for
`cui_bridge_notification_slot_create_v1`. An older provider can use the
existing single Button or a text-only notification. Python, JavaScript,
TypeScript, Go and Rust currently expose the single Button and optional
auto-hide. Named slot authoring in those builders is pending.
[Binding examples](BINDING_BUILDERS.md#notification-cards)
