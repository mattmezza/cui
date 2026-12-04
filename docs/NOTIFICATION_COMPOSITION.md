# Compose a retained Notification

Use `cui_bridge_notification_slot_create_v1` to add inline controls to a
retained Notification. A card can have a Body column following its title and
message and an Actions column below the complete body. Either column can be
omitted. The columns stack their children by default, so a narrow card can
display several actions without crowding its separate Close target.

The [Reports workspace](../bindings/bridge/examples/notification_composition.c)
shows a report visibility RadioGroup, a Review split button and an Archive
Button. A details panel contains an information Alert, a three-star Rating,
an inline title editor, an export format Select, a searchable reviewer Combobox
and a localized DatePicker. The checklist also has an auto-growing review
comment. The Actions column includes a Menu for additional report actions.
The headless example chooses the audience, reviews and rates the draft, assigns
a reviewer, applies a title, selects text from the Markdown checklist,
chooses a review date, selects an action and verifies that the card closes. On an SDL-enabled build, run
`build/bridge_notification_composition_example --native FONT_PATH` for the
interactive window.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_notification_composition_example
python scripts/test_local.py --build-dir build -- -R '^bridge_notification_composition_example$'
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
On Draw V2, retained C can set per-phase solid and gradient backgrounds on
the named action Button and any Buttons in the Actions column.
[Retained Button backgrounds](BRIDGE_DRAW_V2.md#style-button-states-and-joined-segments)
A Row is useful when its controls fit together. A row that exceeds the
available width is clipped. The stacked layout is the default for actions
that need to fit narrow cards.

On viewport resize the card's horizontal allocation updates on the current
step, including when stack motion is enabled. Its slots receive that width
during composition. The card keeps its existing lifecycle, focus and values.

A ButtonGroup with a positive shell `segment_width` wraps its joined segments to
fit the allocated card content, including padding on nested containers. Its
existing Click and typed selection Change drive the UI. See the
[retained schedule example](BUTTON_GROUP.md#style-the-retained-group-shell).

Supported descendants include Row, Column, Label, Badge (including configured
Badge), Avatar, Kbd, Tag, Icon, Image, Button, ButtonGroup, Checkbox, Switch,
Toggle, ordinary Slider, Progress, Input, Textarea, NumberInput, Spinner and
Skeleton. Retained C and all five language builders also accept Alert,
GroupBox, Collapsible and Rating with a compatible provider.
Use `cui_bridge_notification_slot_supports_kind_v1(kind)` to check eligibility
for either slot. When loading shared providers, resolve this optional symbol
before using the additions. A provider with only the slot factory has the
original supported set above. Normal parent, factory and capacity checks
still apply. Retained C can also mount SliderModel in either named slot.
The current C provider also admits Menu, DropdownButton, Select, Combobox,
DatePicker, DateTimePicker, ColorPicker, Radio, RadioGroup, TextView, InputGroup
and Clipboard. Use the [Clipboard control](CLIPBOARD.md#copy-a-workspace-link-in-retained-c)
to copy a share link or reference with feedback while the card stays open.
Items under Menu, DropdownButton, Select, Combobox and InputGroup are leaves.
RadioGroup Items can
hold passive decorative content.
Independently managed surfaces such as other Notifications and Dialogs need
their own placement and focus scopes.

Use GroupBox to label a group of related controls and Collapsible to
show details on demand. Children of a closed Collapsible keep their state
and reappear when it opens. Alert displays feedback without a handler.
Use the [retained severity setter](ALERT_BUBBLE_GUIDE.md#choose-severity-in-retained-c)
to style it for the outcome. Rating delivers the ordinary Change or its typed scalar projection
on the existing queue. Accepted interactions with these controls leave
the card open.

Each accepted Button Click or control Change uses the ordinary event record
with the child as its target. Read the existing queue after the step.
Application code can close the card when the result of its work calls for it.
An independent owner Close arrives after the existing exit phase. A disabled
slot makes its children inert. A pointer click over an inert slot can still
activate the card body. A child can also be disabled through its usual control
API. In a timed card, focusing a slot control pauses the timer.

## Edit a comment inside the card

Place an Input or Textarea in either slot or a Column inside it. The field
fills the available width with its default or grow setting. A positive
configured width acts as an upper limit, so the field can still shrink on a
narrow card. Textarea measures wrapping and auto-grow at its current width.

```c
const cui_bridge_textarea_layout_v1 layout = {
    .struct_size = sizeof layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
    .min_rows = 1,
    .max_rows = 3
};
cui_bridge_status status = cui_bridge_textarea_configure_layout_v1(app, comment, &layout);
```

Use the ordinary typed text Change poll to get the edited comment.
The draft survives dismissal and temporarily omitting the field when its
width is 2 logical pixels or less. Reopening retains the draft and starts
with a fresh input session.
[Reports workspace](../bindings/bridge/examples/notification_composition.c) · [Textarea options](TEXTAREA.md)

## Show a Markdown checklist in retained C

Use TextView for bounded, selectable notes in either named slot. Check
`cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_TEXT_VIEW)` when
loading a shared provider. The Reports workspace puts the document in a
Collapsible so the review actions stay visible while the checklist is closed.

```c
cui_bridge_node checklist;
cui_bridge_status status =
    cui_bridge_node_create(app, body, CUI_BRIDGE_TEXT_VIEW, "checklist", &checklist);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_text(app, checklist,
                                 "**Before publishing**\n\n- Confirm the export format.");
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_set_visual_size(app, checklist, -1, 84);
```

TextView wraps at the current available width, including the padding of a
containing column. A positive width caps it. Its independent viewport scrolls,
and input in the document leaves the card open. Focus the document with a
pointer and use Ctrl+A or Command+A to select the text. The ordinary Change
event carries a copied selection, or call `cui_bridge_text_view_copy_selection`
after stepping. Programmatic selection stays silent. Dismissal preserves the
document, selection and scroll offset and ends an in-progress selection drag.
A touch pan starting on the text scrolls while preserving the selection and
emits no selection Change. A completed tap can clear a selected range.

This composition is verified in retained C. See the [TextView guide](TEXT_VIEW.md)
for its editing and link contracts and the
[Reports workspace](../bindings/bridge/examples/notification_composition.c) for
the complete example.

## Choose report visibility in retained C

Create a standalone Radio or a RadioGroup under Body or Actions. RadioGroup
takes an Item per option. Set the group's accessible name with
`cui_bridge_set_text`. The card can also show a visible Label above it.

```c
if (cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_RADIO_GROUP)) {
    cui_bridge_node visibility, private_report, workspace;
    check(cui_bridge_node_create(app, body, CUI_BRIDGE_RADIO_GROUP,
                                 "visibility", &visibility));
    check(cui_bridge_set_text(app, visibility, "Report visibility"));
    check(cui_bridge_node_create(app, visibility, CUI_BRIDGE_ITEM,
                                 "private", &private_report));
    check(cui_bridge_set_text(app, private_report, "Private"));
    check(cui_bridge_node_create(app, visibility, CUI_BRIDGE_ITEM,
                                 "workspace", &workspace));
    check(cui_bridge_set_text(app, workspace, "Workspace"));
    check(cui_bridge_set_selected(app, visibility, private_report));
}
```

Read the standalone control's ordinary Change event and use
`cui_bridge_get_checked` for its applied value. For RadioGroup, include
`CUI_BRIDGE_VALUE_SELECTION_V1` in the value or wide collection poll after
stepping. The event targets the group and carries the selected Item handle.
Read that Item's label if the app needs display text. Selection leaves the
card open. Disabling the slot or starting card dismissal stops child actions.
Reopening the card keeps applied selections.

Use `cui_bridge_radio_item_set_content_v1` for passive option decorations
like a Badge. The option remains the input and focus target. Check the shared
provider's slot capability before mounting either kind.
[RadioGroup guide](RADIO_GROUP.md#add-descriptions-and-custom-content) ·
[Runnable C example](../bindings/bridge/examples/notification_composition.c)

## Edit a title in retained C

Use InputGroup when a short edit and its action should share a frame. For a
shared provider, resolve the optional capability query and check
`CUI_BRIDGE_INPUT_GROUP` before mounting it.

```c
#include <cui/cui_bridge.h>
#include <cui/cui_form.h>

/* In the existing Reports workspace, with its app, Body and check helper. */
if (cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_INPUT_GROUP)) {
    cui_bridge_node title, save;
    check(cui_bridge_node_create(app, body, CUI_BRIDGE_INPUT_GROUP, "Report title", &title));
    check(cui_bridge_set_text(app, title, "Quarterly draft"));
    check(cui_bridge_set_detail_text(app, title, "Report title"));
    check(cui_bridge_node_create(app, title, CUI_BRIDGE_ITEM, "save-title", &save));
    check(cui_bridge_set_text(app, save, "Save"));
    check(cui_bridge_set_step_status(app, save, CUI_INPUT_GROUP_INLINE_END));
    check(cui_bridge_input_set_submit_notifications_v1(app, title, 1));
}
```

The group fills the slot by default. In a Row, use a positive width with
`cui_bridge_set_visual_size(app, title, width, 0)` to leave room for siblings.
Inferred addon widths shrink on a narrow card. A slot with no room for the
field temporarily omits the group and keeps its text.

Read the queue after stepping. A Save click targets the Item, so the app can
read the group's current text. With `CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1` enabled
in the poll, Enter targets the group and delivers the copied text from that
Enter. Change remains an ordinary edit notice. Choose the same save function
for Save and Enter. The card remains open until the app, its close control or
its timer closes it. An ending card ignores child input. Reopening restores
the committed edit buffer, including text the app has yet to save.

Both slot roles use the same rules. This composition is verified in retained
C. [InputGroup](FORMS.md#inputgroup) ·
[Runnable Reports workspace](../bindings/bridge/examples/notification_composition.c)

## Set an export quantity in retained C

Create a NumberInput under Body or Actions, directly or inside a group.
The card fits both step buttons and the value field to the current content
width. A positive width is a cap. Zero or `-1` fills the available slot.
Padding on nested groups reduces the allocation.

```c
cui_bridge_node copies;
check(cui_bridge_node_create(app, group, CUI_BRIDGE_NUMBER_INPUT, "copies", &copies));
check(cui_bridge_set_text(app, copies, "Export copies"));
check(cui_bridge_set_range(app, copies, 1, 10, 1));
check(cui_bridge_set_value(app, copies, 2));
check(cui_bridge_set_design_size(app, copies, CUI_BRIDGE_SIZE_SM));
check(cui_bridge_set_visual_size(app, copies, 168, 0));
```

Here `group` is a GroupBox inside the card and `check` handles non-OK status
codes in the Reports example. A callback after each step can poll
`cui_bridge_poll_value_notification_v1` with `CUI_BRIDGE_VALUE_SCALAR_V1`.
Filter by the child handle and read `event.payload.scalar_value` from its
Change record. Step activation leaves the card open.

Resizing keeps the draft and focus while the field is visible. An allocation
too narrow for the field, or dismissal of the card, retires focus and pending
preedit. The draft and last applied value survive. Disabling the slot or
closing the card prevents input routed from its previous layout from changing
the value.

The runnable [Reports workspace](../bindings/bridge/examples/notification_composition.c)
increments the value and displays it in the heading. Its headless path gets the
Increment button's current bounds using `cui_bridge_numeric_part_bounds` with
part `2`. Part `1` is Decrement. The query requires a completed layout.

## Edit an interval in retained C

For a trim preview or another range, mount SliderModel in Body or Actions.
On shared providers, use
`cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_SLIDER_MODEL)`
before mounting. Enable the app's SliderModel queue once. Pass the named
slot or a descendant reached through Rows and Columns to
`cui_bridge_slider_model_create_v1`.
Give the control an accessible name with `cui_bridge_set_text`.

Horizontal parent-fill uses the slot's available width, including when
mounted inside a nested Column. A fixed horizontal length caps that width.
Use a stacked column for a full-width slider. The slot stays clear of the
Close lane. A vertical control needs a fixed length because the card grows
to fit its contents. If the content width is smaller than the control's
cross-axis needs, the slider is omitted until it can fit.

Poll the same SliderModel request queue after stepping and explicitly
accept the complete value you want to apply. Updating the interval leaves
the card open. An exiting or disabled card rejects acceptance. An active
drag that loses its card can report `CANCEL` with reason `OMITTED` when it
is submitted again. Reopening keeps the confirmed interval and leaves
earlier receipts expired.

Run the [trim preview example](../bindings/bridge/examples/slider_model.c)
on the headless test display:

```sh
cmake --build build --target bridge_slider_model_example
python scripts/test_local.py --build-dir build -- -R '^bridge_slider_model_example_notification$'
```

The composition is verified in retained C. Language builder coverage for
SliderModel inside notification slots remains open.
[Controlled SliderModel guide](BRIDGE_SLIDER_MODEL.md)

## Choose a format or reviewer

Create a `CUI_BRIDGE_SELECT` or `CUI_BRIDGE_COMBOBOX` under Body or Actions,
directly or inside a container such as GroupBox or Collapsible. Create one
`CUI_BRIDGE_ITEM` per option with the choice as its parent. Use the normal
`cui_bridge_set_selected` to set an initial option. A Select fills its
column's available width. A Combobox fills the same space by default and
can request a narrower width with `cui_bridge_set_visual_size`.

The list matches the trigger width and uses the host viewport for placement,
so it can extend below or above the card. It is nonmodal. Escape closes the
list and returns focus to the trigger. An outside press can close the list
while still reaching its own target, including the card's Close control.
An outside press retires the previous list before it processes option input
in that submission. Disabling or hiding the trigger also retires the list. Closing the card also
retires the list while preserving the selection and draft query for reopening.

Read `CUI_BRIDGE_VALUE_SELECTION_V1` and `CUI_BRIDGE_VALUE_COMBOBOX_V1` in
the ordinary value poll or the matching wide collection poll. The Select
record carries the selected Item handle. Combobox distinguishes a query edit
from a selection and copies the current query with both. Choosing an Item
keeps the typed query and leaves the card open. See the Reports workspace
for an example that updates the heading from the selected reviewer.
[Choice notification contract](BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons)
[Runnable C example](../bindings/bridge/examples/notification_composition.c)

In Python, check `app.supports_notification_slot_kind(widget.kind)` for the
choices and Items. Mount them using the existing `notification_slot`,
`select` and `combobox` builders. The same `on_selection_change` and
`on_combobox_change` handlers run when the app dispatches after its step.

## Add a menu for secondary actions in retained C

Create a Menu under Body or Actions with ordinary Item children. The trigger
fills the available slot width and the nonmodal menu matches it. Menu styling
and the existing scrollbar options apply. Use the same capability query to
check for Menu support with an older shared provider.

```c
cui_bridge_node menu, history;
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_MENU, "report-more", &menu));
check(cui_bridge_set_text(app, menu, "More report actions"));
check(cui_bridge_node_create(app, menu, CUI_BRIDGE_ITEM, "export-history", &history));
check(cui_bridge_set_text(app, history, "Show export history"));
```

Read `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` in the value poll or wide collection
poll after a step. The command's owner is the Menu and the payload identifies
the Item. Repeating an action produces another command. Escape returns focus
to the Menu trigger. An outside pointer press can reach its own target and
retires the previous menu before a stale Item can run. Closing the card,
hiding the trigger or disabling its slot also retires the menu. The card
stays open after a command unless the application chooses to close it.
[Typed menu commands](BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations)
[Runnable C example](../bindings/bridge/examples/notification_composition.c)

## Pair a primary action with a dropdown in retained C

Create a `CUI_BRIDGE_DROPDOWN_BUTTON` in Body or Actions and add leaf Items
as you would for a Menu. Set the primary label with `cui_bridge_set_text`
and the dropdown's accessible name with `cui_bridge_set_detail_text`.
Both halves share the available width. The nonmodal popup matches the full
control and stays clear of the card's Close lane. Named design sizes and the
standard menu scrollbar options apply.

```c
cui_bridge_node review, draft;
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_DROPDOWN_BUTTON, "review", &review));
check(cui_bridge_set_text(app, review, "Review"));
check(cui_bridge_set_detail_text(app, review, "Review options"));
check(cui_bridge_node_create(app, review, CUI_BRIDGE_ITEM, "latest-draft", &draft));
check(cui_bridge_set_text(app, draft, "Open latest draft"));
```

The primary half posts the usual Click on the DropdownButton. An Item posts
a typed command on the same control using `CUI_BRIDGE_VALUE_MENU_COMMAND_V1`.
The legacy projection of a menu command is Change. Close still posts a
separate record on the card after exit. Pressing the primary half while the
popup is open also dismisses it. Outside presses dismiss the menu before
processing stale Item input. Probe the slot capability before composing this
control with a shared provider. The [Reports workspace](../bindings/bridge/examples/notification_composition.c)
exercises both halves.

## Choose a review date in retained C

Use the ordinary DatePicker factory under the Body or Actions column. When
loading a shared provider, check that it admits the kind before mounting.

```c
if (cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DATE_PICKER)) {
    cui_bridge_node date;
    check(cui_bridge_node_create(app, body, CUI_BRIDGE_DATE_PICKER, "review-date", &date));
    check(cui_bridge_set_text(app, date, "Review date"));
    const cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display,
        .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
        .locale = CUI_BRIDGE_DATE_LOCALE_EN_GB_V1,
    };
    check(cui_bridge_set_date_presentation_v1(app, date, &display));
    check(cui_bridge_set_date(app, date, (cui_bridge_date){2026, 12, 1}));
    check(cui_bridge_date_picker_set_popup_events_v1(app, date, 1));
}
```

Include `CUI_BRIDGE_VALUE_DATE_V1` in the poll mask for copied date changes.
Use `CUI_BRIDGE_VALUE_DATE_RANGE_V1` for range mode and
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1` to receive the optional popup
lifecycle. Presets, clear and localized numeric entry use the ordinary
DatePicker configuration. A value change leaves the Notification open.
[DatePicker events and configuration](BRIDGE_VALUE_NOTIFICATIONS.md)

The trigger and optional numeric entry fit the slot. The nonmodal Calendar uses
the host viewport, leaving the published Close target and DatePicker trigger
reachable. The Calendar scrolls when there is enough room for a scrollable
panel. Clicking outside dismisses it and keeps the receiving control's input
and focus. Escape from the Calendar and completing a date return focus to the
DatePicker. An ending, clipped or omitted card quietly retires its child popup.
The last applied value survives reopening the card. An optional Clear button
stays available while the Calendar is open and closes it with the Clear reason.
[Runnable Reports workspace](../bindings/bridge/examples/notification_composition.c)

## Schedule a review in retained C

Use the same Body or Actions column for a DateTimePicker. The ordinary
DateTime options and locale apply to the trigger and calendar.

```c
if (cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DATE_TIME_PICKER)) {
    cui_bridge_node when;
    check(cui_bridge_node_create(app, body, CUI_BRIDGE_DATE_TIME_PICKER, "review-time", &when));
    check(cui_bridge_set_text(app, when, "Review time"));
    const cui_bridge_date_time_picker_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
        .precision = CUI_BRIDGE_DATE_TIME_MINUTE_V1,
        .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
        .default_time = {9, 0, 0},
    };
    const cui_bridge_date_time_v1 selected = {.date = {2026, 12, 3}, .time = {14, 30, 0}};
    check(cui_bridge_date_time_picker_configure_v1(app, when, &config, NULL));
    check(cui_bridge_date_time_picker_set_value_v1(app, when, &selected));
    check(cui_bridge_date_picker_set_popup_events_v1(app, when, 1));
}
```

Poll `CUI_BRIDGE_VALUE_DATE_TIME_V1` for the copied civil date and time after
stepping. Include `CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1` for lifecycle records.
When Clear changes the value and closes the Calendar in the same step, the
change arrives first. Valid segment edits apply immediately. Ending the popup
discards any pending digit sequence while keeping the last applied value.
Closing or hiding the card programmatically retires the popup without a
synthetic child lifecycle event. The card reports its own completed close.

Run the C appointment example without a font for a headless edit. Pass an
SDL-compatible font path after `--notification` to open the native example.

```sh
cmake -S . -B build -G Ninja
cmake --build build --target bridge_date_time_appointment_example
./build/bridge_date_time_appointment_example --notification
```

This composition is verified in retained C. Language builder coverage remains
open. [Full appointment example](../bindings/bridge/examples/date_time_appointment.c)

## Choose an accent in retained C

Mount a ColorPicker in Body or Actions. In a short card, enable the palette
popup to put the palette and hex entry behind a compact trigger.

```c
if (cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_COLOR_PICKER)) {
    cui_bridge_node accent;
    check(cui_bridge_node_create(app, actions, CUI_BRIDGE_COLOR_PICKER, "accent", &accent));
    check(cui_bridge_set_text(app, accent, "Workspace accent"));
    check(cui_bridge_set_color_rgba(app, accent, UINT32_C(0x228866ff)));
    const cui_bridge_color_picker_popup_config_v1 palette = {
        .struct_size = sizeof palette,
        .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
        .palette_count = 2,
        .palette_rgba = {UINT32_C(0x228866ff), UINT32_C(0x9e63f680)},
    };
    check(cui_bridge_color_picker_set_popup_v1(app, accent, &palette));
}
```

The nonmodal palette fits the available window space around its trigger and
the card's Close button. An outside press dismisses it and leaves the input
and focus with the receiving control. Activating the trigger again toggles
the palette. Escape inside the palette, a swatch, and valid hex followed by
Enter close it and return focus to the trigger.

Use the ordinary RGBA and popup event masks. A changed confirmation reports
Change, Lifecycle, then Commit. HSLA changes apply live when enabled. An
ending or omitted card quietly retires the popup. Reopening starts from the
last applied color. The inline variant keeps its ordinary color events and
clips to the slot if it needs more than the available width.
[ColorPicker event guide](COLOR_PICKER_POPUP.md#add-a-palette-popup-in-retained-c)

Build the [Appearance preferences example](../bindings/bridge/examples/color_picker_preferences.c)
and run it with `--notification` to see the Actions slot. Pass a font path as
the second argument for an SDL window, or omit it for a headless edit.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_color_picker_preferences_example
./build/bridge_color_picker_preferences_example --notification
```

## Observe activation and completed close in retained C

Select `CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2` and
`CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2` in
`cui_bridge_poll_collection_notification_v2`. For dynamic providers, resolve
the poll and `cui_bridge_collection_notification_payloads_v2` and check both
bits before using them. Use this poll for the rest of the app's events too.
The bits give the existing card-body Click and completed Close typed payloads.
Child Buttons and value controls still publish events under their own handles.

```c
const uint64_t mask = CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2 |
                      CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2;
check(cui_bridge_notification_set_close_activation_v1(app, card, 1));
/* After step. Use a larger text buffer when other controls publish text. */
cui_bridge_collection_notification_v1 record;
char text[1];
uint32_t text_size, selection_count;
cui_bridge_status status;
while ((status = cui_bridge_poll_collection_notification_v2(
            app, sizeof record, mask, &record, text, sizeof text, &text_size,
            NULL, 0, &selection_count, NULL)) == CUI_BRIDGE_OK) {
    const cui_bridge_notification_v1 *event = &record.notification;
    if (event->node.slot != card.slot || event->node.generation != card.generation)
        continue;
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE)
        printf("Report notice %s after exit.\n",
               event->payload.notification_close.cause == CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1
                   ? "expired" : "closed");
}
if (status != CUI_BRIDGE_EMPTY)
    check(status);
```

The optional setter adds an ACTIVATE for the built-in Close control. The
payload distinguishes `CUI_BRIDGE_NOTIFICATION_ACTIVATE_CARD_V1` from
`CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1`. A batch on one control reports
the accepted count in a single record. A single activation may also carry
source and index, qualified by `CUI_BRIDGE_ACTIVATION_HAS_*`. If both controls
activate in one submission, Card precedes the Close control. The Close
control's activation precedes the card's completed Close, which arrives after
exit. An explicit owner close or middle-click shortcut also completes with
`CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1`. Auto-hide expiry completes with
`CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1`. The completed record's frame marks
completion, and carries only the cause.

Legacy polls retain the original card Click and completed Close. They skip the
opt-in Close-control activation. If the queue fills, the step reports
`CUI_BRIDGE_CAPACITY` and the card still exits. Removing a card withdraws its
unread events. Polling copies events without dispatching or changing the card.
Python, JavaScript, TypeScript, Go and Rust continue to expose the ordinary
queued events. [Runnable C example](../bindings/bridge/examples/notification_composition.c)

## Set the card's typography in retained C

The title, message and supported slot controls inherit from the card's
logical Row and Column ancestors. Set an override on the Notification to
choose typography for this card. Body and Actions columns can override
individual fields for their children. Responsive cards wrap the built-in
copy at the current width. Let the card use its automatic height when the
copy spans multiple lines.

```c
const cui_bridge_text_defaults_v2 card_type = {
    .struct_size = sizeof card_type,
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 18,
    .line_height = 22
};
cui_bridge_status status = cui_bridge_set_text_defaults_v2(app, card, &card_type);
```

Set this between steps, including while the card is open. Pass `NULL` to
remove the card's local override. A responsive title defaults to semibold
when no scope sets weight. The card still follows its normal stack and
motion settings, and formatting changes emit no activation or Close event.
The language builder setters are documented for Rows and Columns. Direct
Notification overrides are available through the C bridge.
[Reports workspace](../bindings/bridge/examples/notification_composition.c)

## Style the card surface in retained C

Set `cui_bridge_notification_set_card_style_v1` on a Notification under
Row/Column ancestors or the app's Root View. Each selected field overrides
the current theme for that card. In the following example the border and corners still
follow the theme.

```c
cui_bridge_notification_card_style_v1 style = {
    .struct_size = sizeof style,
    .schema_version = 1,
    .fields = CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1,
    .fill_rgba = 0xf3f6ffff,
};
cui_bridge_status status =
    cui_bridge_notification_set_card_style_v1(app, card, sizeof style, &style);
```

Colors use numeric `0xRRGGBBAA`. Choose colors with enough contrast against the
card's themed text. Use `CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1` to set
`border_rgba`, `CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1` to set
`border_width`, and `CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1` to set all four
corner radii. Border width is 0–4096 whole logical pixels. Corner radii accept
0–16384 logical pixels, including fractions. An explicit transparent color,
zero width or zero radius is a valid override.

The setter replaces the previous field mask and copies the values, including
while the card is closed. Pass an empty mask or `0, NULL` to restore the
current theme. Default shadows follow the resolved card corners. Explicit
shadow layers use the caster radii supplied with those layers. The override
covers the in-app card surface. Style its children with their component APIs.
Use the setter and `cui_bridge_notification_card_style_v1_size()` as capability
symbols when loading older shared providers. The [runnable C example](../bindings/bridge/examples/notification_composition.c)
sets all four fields and handles its action Button.

## Style the card shadow in retained C

Use `CUI_BRIDGE_SHADOW_MAIN` or `CUI_BRIDGE_SHADOW_CARD` to style the
card rendered by the shared stack. Both roles address the same override.
Mount the Notification under Row/Column ancestors or the app's Root View.
Query `MAIN` before setting the style, including when loading an older
shared bridge. A supported query reports canonical `CARD` and
`CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION` even while the card is closed.

```c
cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
cui_bridge_shadow_target_info_v1 info;
cui_bridge_status status = cui_bridge_shadow_target_query_v1(
    app, card, sizeof target, &target, sizeof info, &info);
if (status == CUI_BRIDGE_OK && (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED)) {
    cui_bridge_box_shadows_v1 style = {.struct_size = sizeof style,
                                       .schema_version = 1, .count = 1,
                                       .top_left = 10, .top_right = 10,
                                       .bottom_left = 10, .bottom_right = 10};
    status = cui_bridge_box_shadow_from_css_v1(
        0, 6, 16, -2, 0x18306050, 0, sizeof style.layers[0], &style.layers[0]);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_target_box_shadows_v1(
            app, card, sizeof target, &target, sizeof style, &style);
}
```

The bridge copies up to eight DROP and INSET layers with explicit caster
radii. The layers replace the default and fade with the card. A style with
`count = 0` suppresses the default. Reset restores it. A closed or hidden
card keeps its authored style for the next paint. Notification has no
`ROOT` shadow target. The shadow API affects the in-app card. For its fill and
border, see [card surface styling](#style-the-card-surface-in-retained-c).
[Part shadow contract](BRIDGE_PART_SHADOWS.md#notification-card)
[Runnable C example](../bindings/bridge/examples/notification_composition.c)

## Style the Close button in retained C

The Close button has its own override. It retains its existing size, accessible
name and dismissal timing. The responsive layout gives it a separate lane.
The original layout still shows it on hover or when the stack is expanded.

```c
cui_bridge_notification_close_style_v1 style = {
    .struct_size = sizeof style,
    .schema_version = 1,
    .fields = CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 |
              CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1 |
              CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1,
    .hover_rgba = 0xdde7faff,
    .icon_rgba = 0x344c79ff,
    .cursor = CUI_BRIDGE_CURSOR_POINTER_V1,
};
cui_bridge_status status =
    cui_bridge_notification_set_close_style_v1(app, card, sizeof style, &style);
```

Each fill phase can inherit its theme color independently. Set the
`FILL`, `HOVER` or `PRESSED` Close style flag and its RGBA value to paint it.
Press takes precedence over hover. Set `FOCUS_COLOR` and `FOCUS_MODE` to
style the focus indicator through the same modes as a regular Button. The
`CORNERS` flag takes four logical radii. With the `ICON` flag, put an
embedded SVG catalog name such as `close` or `minus` in `icon_key`.
Use `cui_icon_query` to check availability. The key is copied and may hold
up to 63 bytes plus its terminating null. Icon tint, fills and focus ink
fade with the card. Choose colors that keep the focus outline and icon
visible on the card.

The setter copies a replacement record, including while the card is closed.
Pass an empty mask or `0, NULL` to restore defaults independently of the
card surface and shadow overrides. To support older shared C bridges, look
up both the setter and `cui_bridge_notification_close_style_v1_size` and
verify the record size. Use the [C Reports workspace](../bindings/bridge/examples/notification_composition.c)
to see the override alongside card and action styling.

## Style the Close button in the language builders

Python, JavaScript, TypeScript, Go and Rust expose `NotificationCloseStyle`.
Prepare the style before mounting or apply a replacement between steps.
The provider checks the embedded SVG catalog key when the style is applied.
`None` in Python and Rust, `null` in JavaScript and TypeScript, and `nil`
in Go restore the defaults on a compatible provider.
Omitted fields inherit their defaults, and a color of zero is transparent.
Check capability support when connecting to a shared bridge from an older
release.

```python
from cui_bridge import CornerRadii, NotificationCloseStyle

if app.supports_notification_close_style():
    card.set_close_style(NotificationCloseStyle(
        hover_rgba=0x8a9cb433, pressed_rgba=0x8a9cb455, cursor="pointer",
        focus_mode="outer-ring", corners=CornerRadii(5, 5, 5, 5),
    ))
```

```ts
if (app.supports_notification_close_style()) {
  card.set_close_style({
    hoverRgba: 0x8a9cb433, pressedRgba: 0x8a9cb455, cursor: 'pointer',
    focusMode: 'outer-ring', corners: new CornerRadii(5, 5, 5, 5),
  });
}
```

```go
supported, err := app.SupportsNotificationCloseStyle()
if err != nil {
    return err
}
if supported {
    hover, pressed := uint32(0x8a9cb433), uint32(0x8a9cb455)
    cursor, focus := cui.CursorPointer, cui.ButtonFocusOuterRing
    if err := card.SetNotificationCloseStyle(&cui.NotificationCloseStyle{
        HoverRGBA: &hover, PressedRGBA: &pressed, Cursor: &cursor, FocusMode: &focus,
    }); err != nil {
        return err
    }
}
```

```rust
if app.supports_notification_close_style() {
    app.set_notification_close_style(card, Some(&NotificationCloseStyle {
        hover_rgba: Some(0x8a9cb433),
        pressed_rgba: Some(0x8a9cb455),
        cursor: Some(Cursor::Pointer),
        focus_mode: Some(ButtonFocusMode::OuterRing),
        ..NotificationCloseStyle::default()
    }))?;
}
```

The [Python](../bindings/bridge/examples/notification_composition.py),
[JavaScript](../bindings/node/examples/notification-composition.cjs),
[TypeScript](../bindings/typescript/examples/notification_composition.ts),
[Go](../bindings/go/examples/notification_composition/main.go) and
[Rust](../bindings/rust/examples/notification_composition.rs)
Reports workspace examples show card styling, application state and callbacks
together.

## Python Reports workspace

Use `notification_slot(key, "body")` and `notification_slot(key, "actions")`
as direct children of `notification()`. Each slot has ordinary Column spacing,
text defaults and styling. Build the tree before calling `app.mount()`.
Children keep the ordinary `on_click` and `on_change` callbacks, which run
when `app.dispatch()` drains the event queue after `app.step()`. The managed SDL
loop dispatches for you.

```python
from cui_bridge import button, checkbox, label, notification, notification_slot

status = label("No report selected")
pin = checkbox("pin", "Pin this draft").on_change(
    lambda event: status.label("Draft pinned" if event.checked else "Draft unpinned")
)
review = button("review").label("Review").on_click(
    lambda _event: status.label("Reviewing the weekly report")
)
card = notification("draft", "Weekly report ready").children(
    notification_slot("details", "body").children(pin),
    notification_slot("actions", "actions").children(review),
).open()
```

Mount `status` and `card` in the same app tree. Closing and reopening the card
reuses the mounted children. Check `app.supports_notification_slots()` before
mounting a slot tree if you support older providers. If the slot factory is
unavailable, probe `app.supports_notification_action()` for a single Button or
use a plain card.

Call `app.supports_notification_slot_kind(widget.kind)` before adding an
optional descendant such as Rating. If the provider has the slot factory
without the kind query, Python keeps the original set of slot controls.
Unsupported descendants fail the mount check before creating any native
nodes. For an accepted Rating, use `on_scalar_change` to read the copied
applied score after the frame.

Run the complete [Python Reports workspace](../bindings/bridge/examples/notification_composition.py)
with the bridge configured above. It exercises Pin, Review and Archive
headlessly and opens review details to apply a rating on a current provider.
To launch a native window with an SDL-enabled bridge, append
`--font /path/to/font.ttf`.

```sh
cmake --build build --target cui_bridge
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY=build/libcui_bridge.so \
  python bindings/bridge/examples/notification_composition.py
```

## JavaScript and TypeScript Reports workspace

Create the columns with `notification_slot` and mount them as direct children
of the Notification. Use ordinary child callbacks. `app.step()` processes
input and dispatches the queue. Use `app.step_only()` when an application
will poll the queue itself. The managed runner dispatches for you.

```js
const {button, notification, notification_slot} = require('@cui/native');

const card = notification('draft', 'Weekly report ready');
const archive = button('archive').label('Archive').on_click(() => card.open(false));
card.children(notification_slot('actions', 'actions').children(archive)).open();
```

Check `app.supports_notification_slots()` before mounting when supporting
older builds. If only `app.supports_notification_action()` is true, use
`card.action(archive)` in place of adding the slot. Compose the tree before
mounting. After mounting, `slot.remove()` removes its subtree and leaves
the rest of the card in place. TypeScript's `NotificationSlot` type accepts
ordinary Column methods such as `gap` and `textDefaults` and can be used
with either `'body'` or `'actions'`.

Use `app.supports_notification_slot_kind(widget.kind)` before adding an
optional descendant. The builder preflights the complete tree before
allocating native nodes and keeps the original set when an older addon or
bridge lacks the query. A Rating can use `on_scalar_change` to deliver the
copied score through the ordinary queue after a step.

Run the [JavaScript example](../bindings/node/examples/notification-composition.cjs)
or the [TypeScript example](../bindings/typescript/examples/notification_composition.ts)
from the checkout. Both render the Reports workspace and exercise its
controls headlessly, including the details panel and rating when eligible.
Use Node 22.18 or later to run the TypeScript example directly.

```sh
cmake -S bindings/node -B build-node -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings
node bindings/node/examples/notification-composition.cjs
node bindings/typescript/examples/notification_composition.ts
```

For the native JavaScript workspace, build with `-DCUI_BUILD_NATIVE=ON`
and append `--font /path/to/font.ttf` to its command.

## Style the card surface in the language builders

Use the same method before mounting or on a mounted Notification between
frames. Theme colors remain available for any omitted field. Test
`app.supports_notification_card_style()` before authoring an override when
supporting older shared providers.

```python
from cui_bridge import CornerRadii, NotificationCardStyle

if app.supports_notification_card_style():
    card.set_card_style(NotificationCardStyle(
        border_rgba=0x8a9cb4ff, border_width=2, corners=CornerRadii(10, 10, 3, 3)
    ))
```

```js
const {CornerRadii} = require('@cui/native');

if (app.supports_notification_card_style()) {
  card.set_card_style({
    borderRgba: 0x8a9cb4ff, borderWidth: 2, corners: new CornerRadii(10, 10, 3, 3),
  });
}
```

TypeScript exports a `NotificationCardStyle` type with the same options.
Use `fill_rgba` in Python and `fillRgba` in JavaScript or TypeScript to set the
fill. Use `None` in Python or `null` in JavaScript and TypeScript to restore
the theme. The override is copied and replaced as a whole. It persists
across close and reopen. Use the independent shadow API to change shadow layers.

In Go and Rust, author style before the first frame or update it between
frames. The Go pointer fields distinguish explicit zero from a missing field.

```go
paint, err := app.SupportsNotificationCardStyle()
if err != nil {
    return err
}
if paint {
    color, width := uint32(0x8a9cb4ff), uint32(2)
    if err := card.SetNotificationCardStyle(&cui.NotificationCardStyle{
        BorderRGBA: &color, BorderWidth: &width,
        Corners: &cui.CornerRadii{TopLeft: 10, TopRight: 10},
    }); err != nil {
        return err
    }
}
```

```rust
if app.supports_notification_card_style() {
    app.set_notification_card_style(card, Some(&NotificationCardStyle {
        border_rgba: Some(0x8a9cb4ff),
        border_width: Some(2),
        corners: Some(CornerRadii {
            top_left: 10., top_right: 10.,
            ..CornerRadii::default()
        }),
        ..NotificationCardStyle::default()
    }))?;
}
```

Go's `card.NotificationCardStyle(style)` and Rust's
`builder.notification_card_style(&style)?` offer fluent authoring. Pass
`nil` to Go's setter or `None` to Rust's setter to restore the theme.
The Go and Rust Reports workspace examples below run with bundled and
matching shared bridge builds.

## Go Reports workspace

Build the card with `cui.NotificationSlot` and the typed roles
`cui.NotificationSlotBody` and `cui.NotificationSlotActions`. The slots
use ordinary Column methods. Child callbacks run when `app.Dispatch()`
drains the queue after `app.Step(dt)`. The managed runner dispatches for
you. Attach slots before `app.Mount`. After mounting, `slot.Remove()`
removes the slot subtree.

```go
card := cui.Notification("draft", "Weekly report ready", "Ready for review.")
archive := cui.Button("archive").Text("Archive").OnClick(func(cui.Event) {
    if err := card.Open(false).Err(); err != nil {
        panic(err)
    }
})
card.Children(
    cui.NotificationSlot("actions", cui.NotificationSlotActions).Children(archive),
).Open(true)
```

Check `app.SupportsNotificationSlots()` before mounting when using more than
one provider version. Older bridges may still provide `card.Action(archive)`
through `app.SupportsNotificationAction()`. Check
`app.SupportsNotificationSlotChild(candidate)` before placing an optional
control in either slot. Mount uses the same check before allocating any
native node. Providers with the slot factory and no query keep the original
set of supported controls. Use `OnScalarChange` on an accepted Rating to
receive its copied applied value when the queue is dispatched.

See the complete
[Go workspace](../bindings/go/examples/notification_composition/main.go)
for Pin, Review, Archive and the optional review details with a rating.

```sh
cd bindings/go
go run ./examples/notification_composition
```

The bundled Go build runs headlessly by default. On Linux, use the
`cui_native` build tag and pass `-font /path/to/font.ttf` to open the app.
To use an existing shared bridge, set `CUI_BRIDGE_LIBRARY` to its absolute
path and use `-tags cui_dynamic`. See the [Go build guide](GO_BUILDERS.md).

## Rust Reports workspace

Use `app.create_notification_slot` with `NotificationSlot::Body` or
`NotificationSlot::Actions`. `app.build_notification_slot` lends the app to a
fluent Column builder. Add controls using `app.child` or `app.build_child`.
Configure a slot's inert state with `app.component_disabled` or the builder's
`disabled` method. Rust can create and remove slots between frames, including
while the card is open. Removing a slot releases its child callbacks.

```rust
let actions = app
    .build_notification_slot(card, NotificationSlot::Actions, "actions")?
    .gap_px(6.)?
    .finish();
let archive = app
    .build_child(actions, Kind::Button, "archive")?
    .text("Archive")?
    .finish();
```

Child callbacks run during `app.dispatch()` after `app.step(dt)`. The managed
runner dispatches before calling `run_with`'s after-frame hook. The
[Rust Reports workspace](../bindings/rust/examples/notification_composition.rs)
uses that hook to apply Pin, Review, Archive and typed Rating updates on the
app thread. It adds the review details panel when
`app.supports_notification_slot_kind(kind)` accepts its four ordinary
`Kind` values. The query checks eligibility for either slot before
`app.child` or `app.build_child` creates a native node. Specialized factories
apply their own admission rules.

Use `app.supports_notification_slots()` to probe for named slots. A shared
provider with the original slot factory supports the original inline kinds.
Use `app.notification_action` for the single-Button path when
`app.supports_notification_action()` is true.

```sh
cd bindings/rust
cargo run --offline --locked --example notification_composition
```

The bundled build runs headlessly by default. On Linux, enable
`--features native` and pass a TTF or OTF path after `--` to open the workspace.
See the [Rust build guide](RUST_BUILDERS.md) for loading a shared bridge.

## Style the card shadow in the language builders

After mounting the card, query its `MAIN` role. This works before the
first frame and while the card is closed. A current provider returns the
canonical `CARD` role and marks it as conditionally submitted. An older
bridge with the semantic shadow API reports the role as unsupported.
Apply the preset or copied DROP and INSET layers when the query succeeds
with support.

| Language | Query | Set or reset |
| --- | --- | --- |
| Python | `card.shadow_target(ShadowPart.MAIN)` | `part_shadows`, `part_shadow_preset`, `reset_part_shadows` |
| JavaScript and TypeScript | `card.shadow_target(ShadowPart.MAIN)` | `part_shadows`, `part_shadow_preset`, `reset_part_shadows` |
| Go | `card.ShadowTarget(cui.ShadowMain)` | `PartShadows`, `PartShadowPreset`, `ResetPartShadows` |
| Rust | `app.shadow_target(card, ShadowPart::Main)` | `App::part_box_shadows`, `App::part_shadow_preset`, `App::reset_part_box_shadows` |

```python
from cui_bridge import CornerRadii, ShadowPart, ShadowPreset

if card.shadow_target(ShadowPart.MAIN).supported:
    card.part_shadow_preset(ShadowPart.CARD, ShadowPreset.MD, CornerRadii(10, 10, 10, 10))
```

Use either spelling to change the same override. Set an empty style to
suppress the default and reset to restore it. A query reports capability
even when the stack omits the card. Its conditional-submission accessor
describes that lifetime. TypeScript accepts only `MAIN` and `CARD` for
setting or resetting a Notification shadow. The Reports workspace examples
above apply a preset, then exercise Pin, Review and Archive with the
styled card.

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
TypeScript, Go and Rust support both named slots along with the original
action and timer.
[Binding examples](BINDING_BUILDERS.md#notification-cards)
