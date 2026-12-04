# Settings

Settings composes searchable pages, groups and editable fields with a resizable sidebar and a scrolling active page. It uses the existing Sidebar, Resizable, Switch, Checkbox, Input, NumberInput and Menu engines (with a legacy Select fallback). Custom callbacks can replace a field or an entire item, and receive the original page/group/item indices, size, layout and disabled state.

```c
bool notifications = true;
cui_setting_item items[] = {{
    .title = {"Notifications", 13}, .kind = CUI_SETTING_SWITCH,
    .boolean = &notifications, .has_default = true,
    .default_boolean = false
}};
cui_setting_group groups[] = {{
    .title = {"General", 7}, .items = items, .count = 1
}};
cui_setting_page pages[] = {{
    .title = {"Preferences", 11}, .icon = {"settings", 8},
    .groups = groups, .count = 1
}};
cui_settings_page_state workspace[1];
cui_settings_state state;
cui_settings_state_init(&state, workspace, 1, search_edit);
cui_settings_options options = cui_settings_default();
options.width = 800;
options.height = 500;
/* Inside a frame: */
cui_settings_result result = cui_settings(ui, id, &theme,
    pages, 1, &state, options);
```

The caller owns descriptors, field values, editor handles and all state. Keep these alive through rendering; callbacks execute synchronously while building the frame. Use separate state for each Settings instance. The search editor is optional and must be single-line. Without it, `options.query` supplies a controlled filter. Search text is reduced before navigation and content, so text queued in the current frame filters both immediately. Editors and popup state must be initialized using their own module APIs. Text fields borrow an Input state; numeric fields borrow a Number state and editor; source dropdown fields borrow an initialized `cui_settings_dropdown_state`, persistent Menu state and scratch arrays, described below. Existing `popup` descriptors keep the Select fallback. Optional Switch state enables its existing retained motion.

Filtering matches item titles, descriptions and keywords. Custom whole-item renderers match only keywords unless their `matches` hook supplies another policy. Page and group titles, group footers and title suffixes do not independently match. The default matcher checks Unicode 17 lowercase substrings and keeps legacy literal byte matches. It preserves query whitespace and does not normalize accents or Unicode composition. For example, a keyword of `Bürobenachrichtigungen` matches `BÜRO`. Use `item.matches` to replace the default policy. It receives the original query, including whitespace. Filtered arrays retain original indices and IDs. A matching selected page/group remains selected; otherwise selection falls back to the first matching page and its page header. No-results filtering keeps selection but renders no stale page. Clearing search preserves the current selection.

The sidebar starts at 250 pixels and resizes within 160–360 by default. Page trees start collapsed unless `default_open` is set. Groups become sidebar entries only when their titles exist and the page has more than one matching group. Page activation selects its header; group activation selects the group and reveals it after measurement. Layout switches to stacked items when the content panel is at most 480 pixels wide. A vertical item override also stacks that item. Text fields use 256 pixels horizontally; NumberInput uses the source 128 pixels. Both grow when stacked. Zero width starts at 800. A negative width fills the parent. A resolvable column lays out both panes at its current inner width, including on the first frame of a live resize. Zero height uses a CUI fallback of 500 rather than an unconstrained host viewport.

Medium is the default. Zero-initialized options select a page; set `default_group_selected` to select `default_group` initially. Switch, Checkbox, Input, NumberInput and dropdown triggers honor XS/S/M/L. Input and NumberInput frame heights are 20/24/32/44; the source Button trigger heights are 20/24/32/32. Text glyphs are centered inside their fixed line boxes. Settings forwards its size to custom callbacks. Source item typography uses 14-pixel labels, muted descriptions and centered 20-pixel Label line boxes (plain item descriptions use the inherited golden-ratio line height), scaled by `theme.font_size / 16`. Group surfaces support Normal, Fill and Outline, including a per-group override. Fill uses independently configurable `theme.group_box`; item titles use `theme.group_box_foreground`. Card padding is 16, item gap 16, title gap Normal16/card12 and footer gap 8 at that density. Footer callbacks receive a theme copy with small muted text defaults and render outside the surface. Disabled items paint at half opacity. Built-in controls receive disabled state; custom callbacks must honor `options.disabled` themselves.

Reset appears only when the active page permits reset and a matching item is dirty. The icon uses the named Undo2 SVG and the theme asset provider. The reset icon has a delayed hover/focus tooltip using `reset_label`, with state retained in each page workspace; Escape suppresses it until hover/focus leaves. Reset applies to every matching reset-capable item, including disabled items and unchanged matching defaults. `has_default` enables typed defaults; custom dirty/reset hooks take precedence. `on_change` runs after a built-in mutation or successful reset. Number fields keep out-of-range draft text while the setting value is clamped to the configured bounds; blur commits the clamped draft. `cui_settings_reset_page` exposes the same filtered reset policy without rendering. Text reset replaces the whole range atomically, so undo restores the original text and selection.

The state workspace capacity bounds page count to at most 4096. The current sidebar composition supports at most 256 groups per page; groups support at most 65,536 items, each with at most 4096 keywords. Invalid descriptors or nonfinite dimensions return `invalid`. Actual layout is also bounded by the core context capacity. Text edit errors are reported through `edit_error`. `cui_settings_part_id` provides deterministic IDs for headless routing; current navigation parts are page5/group6, field24, reset34 and search4. Resize and scroll controls use their owning modules' part-ID helpers.

## Fit Settings to a parent layout

Use `options.width = -1` to fill a column inside a dashboard or preferences
window. A resolvable width can come from a fixed column, a percentage of a
known width or a fitting grow cap. The current allocation determines whether
navigation is beside or above the fields. The narrow layout keeps the desktop
splitter's state for when the panel widens again.

```c
cui_settings_options options = cui_settings_default();
options.width = -1;
options.height = 480;
cui_begin_box(ui, panel_id, (cui_box){.width = panel_width, .padding = 12});
cui_settings(ui, settings_id, &theme, pages, page_count, &state, options);
cui_end_box(ui);
```

A retained C Settings node opts into fill width with
`cui_bridge_set_visual_size(app, settings, -1, 480)`. Directly inside the root
Column, it uses the current window width minus the root's horizontal padding.
In a definite retained Row with measurable siblings, it uses its share of the
remaining width. Both calculate the navigation and field layout on the current
frame. When these allocations reach zero, the pane stays hidden until it has
room again. Keep the node and field handles to preserve values and reset
defaults during resize. An unresolved allocation uses measured geometry on a
follow-up frame.

A positive Settings width reserves space in a definite Row, including inside
a fitting Column. For example, use `cui_bridge_set_visual_size(app, settings,
360, 480)` beside a TextView with width `-1`. The TextView wraps at the
remaining width, and Settings lays out its navigation and fields at 360
logical pixels.
[Shared row guide](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane)

To fit both axes below a toolbar and above a status bar, put those rows and
the pane in a definite Column. The Settings pane uses the height left after
padding, gaps and fixed siblings. In a definite Row it uses the Row's inner
height. The navigation and scrolling area follow the new allocation in the
same frame.

```c
check(cui_bridge_set_gap(app, workspace, 8));
check(cui_bridge_set_visual_size(app, toolbar, -1, 32));
check(cui_bridge_set_visual_size(app, preferences, -1, -1));
check(cui_bridge_set_visual_size(app, status_bar, -1, 26));
```

A zero allocation withdraws the controls and closes their popups. Field
values, the selected page, the pending group reveal and scroll position
survive. When space returns, scroll is clamped against the new viewport.
A positive height fixes the pane's height. Zero or an unresolved fill uses
the window height minus the two standard 16-unit insets. Run the retained
preferences example to try the growing pane with a fixed status row.
[Example source](../bindings/bridge/examples/settings_choices.c)

### Keep preferences aligned with a growing notes field

Give Settings width and height `-1` and place it before an auto-growing
Textarea in an ordinary definite retained Column. A fixed actions row can
follow the editor. Wide layouts keep the splitter full height. Narrow layouts
reserve up to 40 percent of the pane for navigation, capped at 220 logical
pixels at the default font size. Both layouts resize the active page and its
scrollbar on the edit frame.

```c
check(cui_bridge_set_visual_size(app, preferences, -1, -1));
const cui_bridge_textarea_layout_v1 notes_layout = {
    .struct_size = sizeof notes_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 1,
    .max_rows = 6,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
check(cui_bridge_textarea_configure_layout_v1(app, notes, &notes_layout));
check(cui_bridge_set_visual_size(app, actions, -1, 32));
```

This works with both ordinary and virtual groups. Virtual navigation also
fits its scrollbar to the resolved height. The active page keeps its scroll
position within the new range. If the entire pane loses its allocation, open
choices close and the pane keeps its field values for the next visible frame.

## Mount Settings in a dialog

Create a named Body slot on a composed retained Dialog and use that slot as the
parent of the Settings node. Size the pane to fit the dialog's scrollable Body.
This example assumes an existing closed `CUI_BRIDGE_DIALOG` node and the same
`check` helper used in the retained examples below.

```c
const cui_bridge_dialog_config_v1 config = {.width = 620, .height = 420};
cui_bridge_node body, settings;
check(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config));
check(cui_bridge_dialog_slot_create_v1(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1,
                                       "preferences", &body));
check(cui_bridge_node_create(app, body, CUI_BRIDGE_SETTINGS, "Settings", &settings));
check(cui_bridge_set_visual_size(app, settings, 560, 340));
```

Build pages and fields under `settings` as usual. A Select in a live description
owns its value and sends its own notices. Closing the dialog dismisses the
popup, keeps the value and restores focus to the opener when it is still
eligible.

## Set typography for the preferences pane

Set text defaults on an enclosing box in immediate C or on a parent Row or
Column in retained C. The built-in page and group titles, field titles and
plain descriptions use the scoped face, spacing and line height. Their text
wraps to the available width. Page and group titles use the scoped font size.
Field titles and descriptions use seven eighths of that size. An explicit
Settings design size still chooses the base size. Role colors come from the
theme, and navigation, field controls and supplied content use their own
presentation.

After wrapping the page heading and description, Settings fits the page
viewport and scrollbar to the space left in the same frame. This also follows
changes to the height of a custom title suffix. The suffix callback runs once per
submission. Pointer input uses the previous frame's hit targets.

The preferences example sets this typography on the Column containing Settings. In immediate C,
set the equivalent `cui_text_defaults_v2` with `cui_set_text_defaults_v2` on the
open container before submitting Settings. [Example source](../bindings/bridge/examples/settings_choices.c)

```c
const cui_bridge_text_defaults_v2 typography = {
    .struct_size = sizeof typography,
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 18,
    .line_height = 24,
};
check(cui_bridge_set_text_defaults_v2(p.app, root, &typography));
```

Build `bridge_settings_choices_example` with CMake and run it with
`--native /path/to/font.ttf` to open the example, or run it without arguments
to exercise it headlessly. [Native build steps](#add-a-dropdown-to-retained-settings)

## Virtualize a long Settings page

Allocate one workspace alongside the usual page state. Set its page and group
capacities to cover your Settings model. The estimate is the outer height of a
typical group in logical pixels, including its title, fields, footer and spacing.
The viewport replaces the estimate with actual layout measurements as groups
appear.

```c
cui_settings_virtual *viewport = cui_settings_virtual_create(
    (cui_settings_virtual_config){.page_capacity = page_count,
                                  .groups_per_page = largest_page_group_count,
                                  .estimated_group_height = 96, .overscan = 2});

/* In the frame loop, between cui_begin_frame and cui_end_frame. */
cui_settings_virtual_result visible = cui_settings_virtualized(
    ui, settings_id, &theme, pages, page_count, &state, options, viewport,
    (cui_settings_content){0}, (cui_settings_handler){0});

/* At shutdown, after the last frame. */
cui_settings_virtual_destroy(viewport);
```

Read the standard Settings results from `visible.events`. `mounted_groups` counts submitted groups, including overscan.
`events.result.visible_groups` includes all matching groups across pages.
Sidebar navigation, search and Reset All still operate on the complete model.
When the group list overflows, scroll the sidebar independently of the page.
The search field stays at the top.
Group jumps can reach groups with no measurements. A change to a mounted
group's height preserves the first visible group and its offset where the
scroll limits allow.

An allocation failure returns NULL. Passing NULL or exceeding the workspace's
capacity uses complete group submission. Check `virtualized` for the route
used this frame. `cui_settings_virtual_memory_bytes` reports the allocated
workspace size. Keep it alive through `cui_end_frame` and use it for one
Settings instance. Call `cui_settings_virtual_invalidate_page` between frames
after in-place group reordering or external changes to unmounted content.
Current content width, scoped typography, the context's font metrics revision,
group-array replacement and search changes trigger remeasurement automatically.
When typography changes, Settings keeps the first visible group where scroll
limits allow. If its previous offset exceeds the new estimate, the group starts
at the top of the viewport. Mounted groups take their current layout height
while the scroll range converges as their measurements arrive. A page already
at the end stays there as new measurements refine its total height.

When groups leave the mounted window, Settings dismisses their built-in
dropdowns without emitting field changes. The context retires omitted
focus and overlay scopes. Custom fields keep their caller-owned state and
handle cleanup for custom overlays.

Build and run the [48-group C example](../examples/settings_recipes/virtual_groups.c)
with an existing CMake build.

```sh
cmake --build build --target settings_virtual_groups_example
./build/settings_virtual_groups_example
```

The Settings gallery's **48 workspaces** example uses the same group model.
Scroll either panel, search for **workspace 24** or choose **Reveal last workspace**.

### Reveal a mounted preference with assistive technology

A C host can queue `CUI_ACCESSIBILITY_SCROLL_INTO_VIEW` on an enabled
semantic descendant of the scrolling page. This includes visible controls
and mounted overscan controls when the page is virtualized. An expanded
navigation row in the virtual workspace sidebar can also be revealed. The
action scrolls the pane while the selected page, selected group and keyboard
focus stay in place. For a group outside the mounted range, use the
navigation row or the explicit group reveal API.
[Action timing and placement](ACCESSIBILITY_ACTIONS.md#scroll-into-view)

## Virtualize a retained C Settings page

Build the Settings tree with page Items, group Items and fields as usual. On
the app's owner thread, enable virtualization after creating the Settings
node. The app owns and frees the workspace with that node.

```c
/* Before the first step. Keep two extra groups on each side. */
cui_bridge_status status =
    cui_bridge_settings_set_virtualization_v1(app, settings, 1, 2);

/* Once the tree has rendered successfully. */
status = cui_bridge_settings_jump_to_group_v1(app, settings, privacy_group);

/* After the next step. */
uint32_t virtualized, mounted_groups;
status = cui_bridge_settings_get_viewport_v1(app, settings, &virtualized,
                                             &mounted_groups);
```

The jump takes a live group handle from this Settings tree. The group must
match the current query. A page change produces the usual Change record.
A jump on the current page preserves that event contract and is silent.
Settings retains up to 8 pages, 32 groups in total and 128 fields. A page
may use the full group capacity. Field bounds are available for submitted
groups, including overscan. The model still owns offscreen values and their
reset defaults. Call the setter with `enabled = 0` to return to complete
submission. A configuration change closes any open field menus.

These retained C functions are documented in
[cui_bridge.h](../include/cui/cui_bridge.h). The language builders still use
complete group submission.

## Compose an item description

Use `cui_settings_with_content` from `cui_settings_events.h` to add Markdown
or other CUI content under a standard item title. The field stays in the
usual layout with the same state, reset behavior and typed events.

The [alert preferences recipe](../examples/settings_recipes/alert_description.h)
parses a short document once into caller-owned TextView storage. Set
`.vertical = true` and a readable plain `.description` on the first item of
the first group. Mount the recipe inside the Settings frame:

```c
/* Initialize doc in stable storage before the first frame. */
settings_alert_description doc;
bool ready = settings_alert_description_init(&doc);

/* In the frame, pass the workspace only if initialization succeeded. */
cui_settings_event_result status = settings_alerts(ui, id, &theme,
    pages, page_count, &state, options, ready ? &doc : NULL, handler);
```

The description callback receives the source page, group and item indices,
the plain description, a stable child ID and a copy of the theme with muted
text defaults. Its width is the current stacked title column width or the
maximum width for a horizontal item. Use a vertical item if the description
needs a definite width to measure and wrap, as the recipe does. The row
controls scrolling and dimming. Pass the supplied disabled flag to any
interactive children.

Return false before submitting content to use the plain description. The
callback runs during submission, once for each matching standard item in
the current page's content. Full custom items keep their own layout. Search
matches the plain description and keywords. Use those fields to make
information from a rich description searchable. The callback and its
userdata are borrowed during submission. Keep widgets' state and text alive
as required by the widget and renderer.

## Add a rich description in retained C

Use `cui_bridge_settings_description_create_v1` on a direct Settings field.
The slot takes a fitting TextView or a passive node. The [editor preferences
example](../bindings/bridge/examples/settings_choices.c) uses a Markdown
description above the Indentation dropdown.

```c
cui_bridge_node description;
check(cui_bridge_set_detail_text(app, field, "Choose spaces or tabs for new files."));
check(cui_bridge_settings_description_create_v1(
    app, field, CUI_BRIDGE_TEXT_VIEW, "Indentation guide", &description));
check(cui_bridge_set_text(app, description,
    "Choose **spaces** or `tabs` for new files."));
```

CUI copies the text. The TextView uses Markdown by default and wraps to the
current row width. It presents static accessible text, with Markdown link
labels displayed as plain text. It has no nested scrollbar, selection or
resource callbacks. For composed content, create a Row or Column in the slot
and add ordinary Label, Badge, Avatar, Kbd, Tag, Icon, Image or nested layout
nodes. TextView is supported as the slot root.

A rich row stacks its title, description and field. The field's plain detail
still supplies search text and the fallback for an empty TextView or a removed
description. Edit the content or use `cui_bridge_node_remove` on the slot
between steps, including after Settings has captured its initial defaults.
The standard field's value, reset behavior and events work as before.
Removing the Settings owner also removes its description nodes. The Python,
JavaScript, TypeScript, Go and Rust builders currently expose the plain
description path.

## Add a help action to a retained field

Create a live description when a field needs its own help or preview controls.
Use a Button directly or compose a Row or Column with visual nodes, Buttons,
Checkboxes, Switches, Toggles, Inputs, NumberInputs, Textareas, Selects, Comboboxes, Menus,
DropdownButtons and pickers. Both factories use the same description slot.

```c
/* wrap_field is a Checkbox already added to a Settings group. */
cui_bridge_node description, help;
check(cui_bridge_set_detail_text(app, wrap_field, "Word wrapping affects the editor view."));
check(cui_bridge_settings_live_description_create_v1(
    app, wrap_field, CUI_BRIDGE_COLUMN, "Word wrap description", &description));
check(cui_bridge_node_create(app, description, CUI_BRIDGE_BUTTON, "Show wrap preview", &help));
check(cui_bridge_set_text(app, help, "Show preview"));
check(cui_bridge_set_button_variant(app, help, CUI_BRIDGE_BUTTON_SECONDARY));
```

Set plain detail before the first step for search and fallback. You can create,
edit or remove the live slot between steps, even after defaults are captured.
Poll `cui_bridge_poll_notification_v1` after stepping and match the Button's
handle with `CUI_BRIDGE_NOTIFY_ACTIVATE`. A Checkbox, Switch or Toggle emits its
own `CUI_BRIDGE_PAYLOAD_BOOLEAN` when changed. The standard field retains its own
value and reset behavior.

Disabling the field disables its description controls. Filtering or leaving a
virtual group hides its children and keeps their values for a later visit.
Fully clipped controls leave the focus and accessibility snapshot even when
their group is mounted for overscan. The slot uses the existing bridge node
capacity and runs only on the owner thread. C provides the live factory. Use the
passive factory for fitted Markdown.

The runnable preferences example updates the preview text from a split
button's primary action. Build `bridge_settings_choices_example` and run it
headlessly or use the native launch command below. [Example source](../bindings/bridge/examples/settings_choices.c)

## Compose an editable preview in a retained description

Use an ordinary Input for the sample and a Select for related preview options.
The Input owns its draft and optional Submit notifications. The Select owns its
Item options, selected handle, and popup. They have separate values and queue
records from the standard Settings field.

```c
cui_bridge_node sample, width, narrow;
check(cui_bridge_node_create(app, description, CUI_BRIDGE_INPUT, "Sample line", &sample));
check(cui_bridge_input_set_placeholder_v1(app, sample, "Type a sample and press Enter"));
check(cui_bridge_input_set_submit_notifications_v1(app, sample, 1));

check(cui_bridge_node_create(app, description, CUI_BRIDGE_SELECT, "Preview width", &width));
check(cui_bridge_set_text(app, width, "Preview width"));
check(cui_bridge_node_create(app, width, CUI_BRIDGE_ITEM, "Narrow preview", &narrow));
check(cui_bridge_set_text(app, narrow, "Narrow preview"));
check(cui_bridge_set_selected(app, width, narrow));
```

Read Input `SUBMIT` and Select `CHANGE` with
`cui_bridge_poll_value_notification_v1` after stepping. Match the child handles.
The example uses Submit to update the preview text and the selection to resize
the sample Input. Search, page navigation and reset keep both child values.
Disabling the field disables both controls. If Settings scrolls the editor
away, its old text-input session is retired. The popup closes when its Settings
pane moves or its anchor leaves the semantic snapshot. Reopen it from the
trigger once the pane stops moving.

[Runnable preferences example](../bindings/bridge/examples/settings_choices.c)

### Search for a sample

Use a Combobox to choose among named samples. Give it leaf Item options, a
placeholder and, optionally, an explicit query field size.

```c
cui_bridge_node chooser, json;
check(cui_bridge_node_create(app, description, CUI_BRIDGE_COMBOBOX, "Find a sample", &chooser));
check(cui_bridge_set_detail_text(app, chooser, "Find a sample"));
check(cui_bridge_set_visual_size(app, chooser, 220, 0));
check(cui_bridge_node_create(app, chooser, CUI_BRIDGE_ITEM, "JSON", &json));
check(cui_bridge_set_text(app, json, "JSON"));
```

Poll with `CUI_BRIDGE_VALUE_COMBOBOX_V1`. Use
`CUI_BRIDGE_COMBOBOX_QUERY_V1` to observe edits and
`CUI_BRIDGE_COMBOBOX_SELECTION_V1` to apply the chosen sample. Both records
copy the query, and each carries the selected Item at enqueue. The example
loads the selection into the editable preview. Search and reset keep the
Combobox's own query and selection. Scrolling the Settings pane suspends the
query editor for that frame. If the pane reflows with the suggestions open,
they close and the query editor's old session ends. Focus the field again once
the pane settles to continue editing.

Use the same separate trigger and popup shadow targets as an ordinary
Combobox. [Typed events](BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons) · [Choice shadows](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels) · [Runnable example](../bindings/bridge/examples/settings_choices.c)

## Checked Menu dropdown composition

Use caller-owned, per-field workspace for the source outline Button and checked Menu:

```c
cui_menu_entry menu_entries[3];
bool menu_checks[3];
cui_settings_dropdown_state menu_state;
cui_settings_dropdown_init(&menu_state, popup_id, menu_entries, menu_checks, 3);
/* On a dropdown item with three choices: */
item.dropdown_state = &menu_state;
```

All arrays and state remain alive across frames. Capacity must cover `choice_count`; missing arrays, an uninitialized popup or insufficient capacity returns `invalid` before rendering. Choice IDs remain globally unique Menu row IDs. The adapter reconstructs scratch descriptors and checks from the controlled `choice` each frame, reduces events once, then paints the selected label and ChevronDown SVG. The horizontal trigger fits its contents; a vertical trigger grows. The popup opens below the trigger aligned to its right edge, flips/clamps at the Settings viewport, uses source Medium 26-pixel Menu rows, skips disabled options during navigation and closes after activation. Selecting the current value closes without emitting a changed callback. External changes immediately update label and checks. Set `dropdown_scrollable` for the existing bounded wheel/touch-drag Menu window.

`cui_menu_popup_paint` supports this composition for other custom triggers. Call the drawing-free `cui_base_menu_tree` once, paint the trigger independently, then call the popup painter with its anchor. The painter does not process events, submit a trigger or mutate action/check values; it registers visible popup row semantics and retains layout/window metrics. Settings uses the shared paint-only Button renderer to avoid duplicate registration. For old descriptors with only `item.popup`, the initialized Choice popup still renders the legacy Select. This fallback retains its prior list appearance and is not the source checked Menu.

## Edit a template in a live description

Mount an ordinary NumberInput and Textarea in the description of a standard
Settings field. For example, an announcement template can have an editable
draft and a numeric width for its preview. A field reset preserves both child
values. The Templates page of the runnable preferences app uses the numeric
value to resize the draft editor and shows a copy of the edited announcement.

```c
/* template_field is a Checkbox already added to a Settings group. */
cui_bridge_node content, width, draft;
check(cui_bridge_set_detail_text(app, template_field, "Announcement draft and preview width."));
check(cui_bridge_settings_live_description_create_v1(
    app, template_field, CUI_BRIDGE_COLUMN, "Announcement template", &content));
check(cui_bridge_set_gap(app, content, 8));
check(cui_bridge_node_create(app, content, CUI_BRIDGE_NUMBER_INPUT, "Draft width", &width));
check(cui_bridge_set_text(app, width, "Draft width in pixels"));
check(cui_bridge_set_range(app, width, 160, 480, 20));
check(cui_bridge_set_value(app, width, 260));
check(cui_bridge_node_create(app, content, CUI_BRIDGE_TEXTAREA, "Announcement draft", &draft));
check(cui_bridge_set_text(app, draft, "Project update\nThe workspace is ready to review."));
const cui_bridge_textarea_layout_v1 layout = {
    .struct_size = sizeof layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 2,
    .max_rows = 5,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
check(cui_bridge_textarea_configure_layout_v1(app, draft, &layout));
```

Poll `cui_bridge_poll_value_notification_v1` with `CUI_BRIDGE_VALUE_SCALAR_V1`
and `CUI_BRIDGE_VALUE_TEXT_V1`. Match the child's handle on each `CHANGE`.
Read the numeric value from `payload.scalar_value` and the Textarea value
from the copied UTF-8 buffer passed to the poll call. A parseable numeric
draft can exceed the configured range while editing. Enter or normal focus
loss applies its range. An application that uses live values for layout can
clamp those values before applying them.

The controls can also be live description roots. A positive width is capped
to the available description width. Set width to `-1` to fill a Column.
Side-by-side controls use their authored widths within the Row, so use a
Column for automatic fit on narrow screens. Scrolling the Settings pane
suspends editor input for that submission. Filtering or hiding a field
retires focus when the editor disappears and preserves its text and value.
An invisible NumberInput does not commit its pending draft as an editing blur.
The retained composition API is available in C. [Runnable preferences app](../bindings/bridge/examples/settings_choices.c)

## Add commands to a live description

Use an ordinary Menu to offer commands or a DropdownButton to keep a primary
action beside them. Both can be the root of a live description or a child of
its Row or Column. Create leaf Items for the commands. Use
`cui_bridge_set_visual_size` to set the width of the trigger and menu.

```c
cui_bridge_node preview, clear;
check(cui_bridge_node_create(app, description, CUI_BRIDGE_DROPDOWN_BUTTON,
                            "Preview actions", &preview));
check(cui_bridge_set_text(app, preview, "Show preview"));
check(cui_bridge_set_detail_text(app, preview, "Preview commands"));
check(cui_bridge_set_visual_size(app, preview, 196, 0));
check(cui_bridge_node_create(app, preview, CUI_BRIDGE_ITEM, "Clear sample", &clear));
check(cui_bridge_set_text(app, clear, "Clear sample"));
```

Poll with `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` after stepping. A menu activation
identifies the control in `notice.node` and the Item in
`notice.payload.menu_command.command`. The primary action arrives as the
ordinary Click with no menu payload. The preferences example uses it to show
the preview and uses the menu command to clear the sample.

Choosing a command closes the menu and returns focus to the trigger. If the
Settings pane moves, the field is disabled, or its group leaves the visible
snapshot, the menu closes and drops queued input for its old targets. Its
commands are available again once the field is visible and enabled. Reset
applies to the standard Settings field.
[Typed menu commands](BRIDGE_VALUE_NOTIFICATIONS.md#menu-and-dropdownbutton-command-activations) ·
[Preferences source](../bindings/bridge/examples/settings_choices.c)

## Choose publishing defaults in a live description

Mount a DatePicker, DateTimePicker or ColorPicker directly in a live
description or inside its Row or Column. This example assumes `defaults`
is a Switch in a Settings group. Plain detail makes the field searchable.

```c
cui_bridge_node description, date, color;
check(cui_bridge_set_detail_text(app, defaults, "Choose a publish date and calendar color."));
check(cui_bridge_settings_live_description_create_v1(
    app, defaults, CUI_BRIDGE_COLUMN, "Publishing defaults", &description));
check(cui_bridge_set_gap(app, description, 8));
check(cui_bridge_node_create(app, description, CUI_BRIDGE_DATE_PICKER,
                            "Publish date", &date));
check(cui_bridge_set_date(app, date, (cui_bridge_date){2026, 12, 1}));
check(cui_bridge_node_create(app, description, CUI_BRIDGE_COLOR_PICKER,
                            "Calendar color", &color));
check(cui_bridge_set_color_rgba(app, color, 0x3274a6ff));
```

Calendars and palettes open in nonmodal panels outside the Settings clip.
DatePicker keeps optional numeric entry, range selection, presets and Clear.
Use DateTimePicker for a civil date and time together. ColorPicker starts
with the theme's XS palette. Configure it for custom swatches or HSLA and
pass `NULL` to restore the theme palette.

Poll with `CUI_BRIDGE_VALUE_DATE_V1`, `CUI_BRIDGE_VALUE_DATE_TIME_V1` or
`CUI_BRIDGE_VALUE_COLOR_RGBA_V1` after stepping to read committed changes.
Use the corresponding popup opt-in to observe user opens and closes. Pane
movement, filtering, disabling the field or closing the containing surface
retires the panel silently. A queued edit aimed at the retired panel cannot
change the committed value. The Settings Reset continues to apply to the
standard field. Select Publishing in the runnable preferences example to
see the date and palette together.
[Retained date entry](DATE_LOCALE_YEAR.md#pair-a-retained-datepicker-with-a-text-field) ·
[Preferences source](../bindings/bridge/examples/settings_choices.c)

## Add a dropdown to retained Settings

Create a `CUI_BRIDGE_SELECT` under a Settings group. Add up to 64 leaf
`CUI_BRIDGE_ITEM` options. Use `cui_bridge_set_text` on the field and its
options to set their titles. Their keys provide fallback titles. Set a field
or option's disabled state with `cui_bridge_set_disabled`. The checked menu
supports pointer and keyboard selection and skips disabled options.

```c
cui_bridge_node field, light, dark;
cui_bridge_node_create(app, group, CUI_BRIDGE_SELECT, "scheme", &field);
cui_bridge_set_text(app, field, "Color scheme");
cui_bridge_node_create(app, field, CUI_BRIDGE_ITEM, "Light", &light);
cui_bridge_node_create(app, field, CUI_BRIDGE_ITEM, "Dark", &dark);
cui_bridge_set_selected(app, field, light);
```

The first successful Settings frame captures the selected handle as the reset
default and freezes the field topology and titles. Call
`cui_bridge_set_selected` between frames to update the preference silently,
or pass an empty handle to clear it. `cui_bridge_get_selected` reads the
current option. `cui_bridge_settings_field_bounds` reads the trigger bounds
after a layout that shows the field. An open menu closes when the field is
filtered out or left off the active page. Use the field handle with
`cui_bridge_set_target_box_shadows_v1` to style its ROOT trigger and POPUP
menu independently. Both styles survive filtering and page switches.
[Choice shadow guide](BRIDGE_PART_SHADOWS.md#choice-controls-and-their-popup-panels)

Enable `CUI_BRIDGE_VALUE_SELECTION_V1` to observe copied option handles in
the retained event queue. User selection and reset record the applied value.
The in-panel Reset affects matching fields. An explicit
`cui_bridge_settings_reset_page` restores the whole page. Both report each
eligible field, even if its current value already matches the captured default.
The language builders expose ordinary Select. Mounting it within Settings is
available through retained C.

Build the runnable preferences app with
`cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON` and
`cmake --build build --target bridge_settings_choices_example`. Run
`./build/bridge_settings_choices_example` to exercise selection, reset, and the
editor and announcement previews headlessly. To open a window manually with an SDL-enabled build, pass
`--native /path/to/font.ttf`. [Example source](../bindings/bridge/examples/settings_choices.c)

## Remaining source gaps

Oversized non-scrollable menus still use the bounded existing Menu window rather than the upstream unconstrained-height layout. Set `theme.scrollbar` to show a shared scrollbar in an overflowing checked Menu. Tooltip overlay styling and slide/shared-tooltip grace motion remain those of the current Tooltip module. Numeric/string external settings are caller-controlled values/editors rather than retained getter/setter closures. String reset is one atomic range edit; undo restores both the original text and its pre-reset selection.

Immediate and retained C can opt into virtualized matching groups with the
bounded workspace above. Ordinary submissions compose every matching group in
the selected page. Application and core capacities still bound large pages. Sibling-dependent
grow widths and ordinary group jumps depend on measured geometry and can require
another frame. Filtering resets page scrolling. Callbacks and explicit strings
provide custom style, labels and icons. Live retained descriptions support action
and Boolean controls, Input, NumberInput, Textarea, Select, Combobox, Menu,
DropdownButton, DatePicker, DateTimePicker and palette ColorPicker. Rich Editor
children and language wrappers for live descriptions remain open. Named and
path icons use the theme provider.
