# ButtonGroup

ButtonGroup composes direct Button children into a joined horizontal or vertical collection. It is distinct from ToggleGroup. The Base API depends only on Core; `cui_button_group_ex` supplies styled Button paint, icons, slots, hover/focus states and inherited sizing.

Built-in segment labels use [the enclosing Button typography scope](BUTTON.md#share-typography-with-the-surrounding-ui).
A configured group or segment size supplies the label size. The face and line
height still come from the scope. Segment selection and event ordering keep
their existing contract.

The caller owns a Boolean selection array, stable nonzero child IDs, and a zero-initialized workspace. Keep these alive through submission. Allocate the bounded workspace once, rather than on a small thread stack; it supports at most 256 direct children and performs no heap allocation. On the tested 64-bit build the Base workspace is 18,016 bytes and the styled workspace is 212,584 bytes; sizes vary with ABI. Labels, icons, content callbacks and optional Button states retain their existing borrowed lifetimes. Do not reuse a workspace, submit another frame, or mutate descriptors/theme/Button states from its callbacks. Selection callbacks may update the selection array. Descriptor and theme snapshots prevent descriptor changes from affecting later events in that submission.

```c
#include <cui/cui_button_styles.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool selected[3];
    cui_button_group_style_workspace *workspace;
} app;

static void select_requested(void *user, const cui_button_group_request *request) {
    app *a = user;
    memset(a->selected, 0, sizeof a->selected);
    for (size_t i = 0; i < request->selected_count; ++i)
        a->selected[request->selected_indices[i]] = true;
}

static bool compose_group(cui_context *ui, const cui_theme *theme, app *a) {
    cui_button_group_styled_item items[] = {
        {.id = 101, .label = {"Day", 3}},
        {.id = 102, .label = {"Week", 4}},
        {.id = 103, .label = {"Month", 5}},
    };
    return cui_button_group_focus_ex(ui, 100, theme, items, a->selected, 3, a->workspace,
        (cui_button_group_style_options){
            .behavior = {.on_change = select_requested, .change_user = a},
            .override_variant = true, .variant = CUI_BUTTON_OUTLINE,
        }, CUI_BUTTON_FOCUS_VARIANT, NULL);
}
/* Initialize: a.workspace = calloc(1, sizeof *a.workspace);
 * Compose inside a successful begin_frame/end_frame; free at shutdown. */
```

A callback is a controlled request. Ignoring it rejects the request. Single selection requests the clicked index, including a repeated click on the selected item. Multiple selection enumerates current selected indices in ascending order, then removes the clicked selected index or appends a newly selected index. Values are reread between accepted events, so two clicks in one frame produce two ordered callbacks and the second sees the first accepted change. Final checked/value semantics and styled selection paint reflect the final model immediately. The Boolean result of standalone Button remains “any accepted activation”; its callback now runs once per accepted event, rather than collapsing queued clicks.

Selectable Button groups expose each Button as a toggle. Base C and the styled C group use `behavior.on_change` to identify the selectable group. Individual styled children can also set `toggle_semantics`. Retained C and the language builders inherit pressed semantics for single and multiple selection when using a matching provider. Action-only groups use ordinary buttons. Link variants keep their Link role. [Accessibility contract](ACCESSIBILITY.md#toggle-buttons)

The default group callback policy matches the pinned source's pointer-only callback path: mouse and touch taps request selection; keyboard and accessibility activation do not invoke the group handler. `CUI_BUTTON_GROUP_ALL_ACTIVATIONS` explicitly extends this to accepted keyboard/accessibility activations. Key repeat rejection remains Core behavior. If no group handler is installed, each child's own callback remains active, including keyboard activation. With a group handler, child callbacks are replaced. A genuine collection-background pointer activation reports `item_index == SIZE_MAX` and unchanged selection; it never reuses a previous child index.

Group disabled, child disabled and child loading states combine with OR. This intentionally avoids the pinned source's builder-order-dependent disabled propagation. Loading retains its busy description and blocks activation. Cancelled input and blocked releases do not dispatch callbacks. Pointer focus, custom cursors, slots, tooltips and Button state options remain per child. Group size/variant overrides take precedence; group compact/outline flags enable those child options. The group owns its direct child boxes, orientation, zero inter-child gap and segmented shape. First/last outer corners survive, internal corners are square, and later children omit the shared left/top border. A single child preserves its own shape. There is no invented roving-focus or mandatory-selection requirement; ordinary Core Tab behavior applies.

Under explicit or ancestor inert/layout-only scope, the styled API participates in layout and permitted paint without registering semantics, dispatching selection/hover callbacks, updating tooltip state, focusing or mutating the model or caller Button state. Custom content remains an application layout callback and must avoid side effects, as with ordinary Core layout-only composition. The staged Base API instead rejects suppressed scopes.

## Keyboard focus paint

Pass a `cui_button_focus_mode` to `cui_button_group_focus_ex` to set the focus
treatment for the group. Variant focus tints the focused child's existing
joined border at its ordinary width. A borderless child follows its Button
variant's line treatment. Outer Ring adds a three-pixel band. It inherits
ancestor clipping, and each child paints in group order, so later children
can cover the part of a ring that crosses a join. Use Variant focus for a
treatment contained by the joined border on an outlined group. One-child
groups use the standalone appearance and each child can set
`hide_focus_ring`. Classic focus, the policy used by `cui_button_group_ex`,
uses the two-pixel focus border.
[Button focus modes](BUTTON_STYLES.md#choose-how-keyboard-focus-appears)

All modes use the same controlled selection, input handling and hit bounds.
An invalid mode returns false and clears the optional result before registering
the group. The Button gallery applies the focus selector to all collection
layouts and includes the selected mode in the copied example. The grouped
focus entry point is immediate C.

## Style each segment

Use `cui_button_group_surface_ex` for per-child fills, borders, foreground,
corner radii, opacity, and drop or inset shadows. Supply one
`cui_button_surface_styles` descriptor per child in the same order as the
items. Reuse the callbacks from a [standalone Button](BUTTON_STYLES.md).
Allocate a zero-initialized `cui_button_group_surface_workspace` once and pass
it in place of the ordinary workspace.

```c
#include <cui/cui_button_styles.h>

static void paint_selected(void *user, const cui_button_style_info *info,
                           const cui_button_surface_paint *current,
                           cui_button_surface_patch *out) {
    (void)user;
    (void)info;
    (void)current;
    out->fields = CUI_BUTTON_PAINT_BACKGROUND | CUI_BUTTON_PAINT_FOREGROUND |
                  CUI_BUTTON_SURFACE_SHADOWS;
    out->value.paint.root.background = (cui_color){31, 78, 152, 255};
    out->value.paint.foreground = (cui_color){255, 255, 255, 255};
    out->value.shadow_count = 1;
    out->value.shadows[0] = (cui_box_shadow){
        .kind = CUI_BOX_SHADOW_INSET,
        .layer = {.offset_y = 2, .sigma = 1, .color = {0, 0, 0, 70}}
    };
}

bool view_mode(cui_context *ui, const cui_theme *theme, bool *selected,
               cui_button_group_surface_workspace *workspace,
               cui_button_group_options behavior) {
    const cui_button_group_styled_item items[] = {
        {.id = 201, .label = {"List", 4}},
        {.id = 202, .label = {"Grid", 4}},
    };
    const cui_button_surface_styles styles[] = {
        {.selected = paint_selected}, {.selected = paint_selected}
    };
    return cui_button_group_surface_ex(ui, 200, theme, items, selected, 2, styles, workspace,
        (cui_button_group_style_options){.behavior = behavior, .override_variant = true,
                                         .variant = CUI_BUTTON_OUTLINE},
        CUI_BUTTON_FOCUS_VARIANT, NULL);
}
```

Use the controlled selection callback above for `behavior.on_change`. The
group copies style descriptors before dispatch. A style callback sees the
final accepted selection and runs only during submission. Layout-only scopes
skip paint callbacks. Inert scopes keep their allowed paint and suppress
interaction. The group controls border widths and keeps every joined side
square. Radius patches apply to exposed corners, and the same corners shape
each child's shadows. Adjacent children paint in group order.

`workspace->status[i].rejected_phases` reports invalid paint patches for child
`i` independently of the group's selection and activation result. Pass a null
style list to use default paint. The gallery demonstrates the API when
**Surface shadows** is checked on a joined Button example. This callback API
is available in immediate C.

## Set state backgrounds on joined buttons

In a Draw V2 frame with backgrounds enabled, `cui_button_group_surface_ex_v2`
can apply a solid or gradient to each segment. Supply an optional array of
`cui_button_backgrounds` in item order. An optional parallel array supplies
the existing scalar and shadow style callbacks. The example applies the same
selected brush to both segments.

```c
#include "cui/cui_button_styles.h"

bool draw_view_mode(cui_context *ui, const cui_theme *theme, bool selected[2],
                    cui_button_group_options behavior,
                    const cui_background *selected_fill,
                    cui_button_group_surface_v2_workspace *workspace) {
    const cui_button_group_styled_item items[] = {
        {.id = 201, .label = {"List", 4}},
        {.id = 202, .label = {"Grid", 4}},
    };
    const cui_button_backgrounds backgrounds[] = {
        {.selected = selected_fill}, {.selected = selected_fill},
    };
    return cui_button_group_surface_ex_v2(ui, 200, theme, items, selected, 2, workspace,
        (cui_button_group_style_options){.behavior = behavior},
        (cui_button_group_surface_v2_options){
            .backgrounds = backgrounds, .focus_mode = CUI_BUTTON_FOCUS_VARIANT,
        }, NULL);
}
```

Allocate and zero one workspace per active submission. It has fixed capacity
for `CUI_BUTTON_GROUP_MAX_ITEMS` and needs no cleanup. Brushes and style
descriptors are copied before events dispatch. Continue to accept or reject
selection through the existing controlled callback. Paint sees the final
selection in that frame. A gradient starts at each segment's own bounds and
respects its exposed corners and ancestor clips.

The per-segment status at `workspace->surface.status[i]` combines rejected
brush and style phase bits. V1 and V2 frames with backgrounds disabled use
ordinary Button fills. The Canvas demo shows the joined palette with
**Gradient fills** enabled. Retained builders use their existing solid paint
settings.
[Background values and state precedence](BUTTON_STYLES.md#set-backgrounds-for-button-states)

## Wrap a group inside its container

Use `cui_button_group_wrap_ex` for a horizontal group whose buttons should flow
onto more rows as the container narrows. Pass a nominal logical width for a
segment. An individual Button can supply a positive `options.width` to take
more or less space. Each row has its own rounded ends and shared borders. A
segment wider than the inner width shrinks to fit on its own row. Use the same
`cui_button_group_surface_v2_workspace` as for joined gradient fills.

```c
#include <cui/cui_button_styles.h>

bool draw_calendar_toolbar(cui_context *ui, const cui_theme *theme,
                           bool selected[3], cui_button_group_options behavior,
                           cui_button_group_surface_v2_workspace *workspace,
                           float available_width) {
    const cui_button_group_styled_item items[] = {
        {.id = cui_id_from(ui, "day"), .label = {"Day", 3}},
        {.id = cui_id_from(ui, "week"), .label = {"Week", 4}},
        {.id = cui_id_from(ui, "month"), .label = {"Month", 5}, .options.width = 128},
    };
    cui_id group = cui_id_from(ui, "calendar-period");
    behavior.vertical = false;
    behavior.accessibility_label = cui_string("Calendar period");
    if (!cui_button_group_wrap_ex(
            ui, group, theme, items, selected, 3, workspace,
            (cui_button_group_style_options){
                .behavior = behavior, .design_size = CUI_DESIGN_MD,
                .override_variant = true, .variant = CUI_BUTTON_OUTLINE,
                .box = {.max_width = available_width, .padding = 8, .gap = 6,
                        .radius = 10, .background = theme->surface,
                        .border = theme->border, .border_width = 1}},
            112, (cui_button_group_surface_v2_options){.focus_mode = CUI_BUTTON_FOCUS_VARIANT},
            NULL))
        return false;
    return !cui_frame_paint_enabled(ui) ||
           cui_element_set_shadow_preset(ui, group, CUI_SHADOW_SM,
                                        (cui_corner_radii){10, 10, 10, 10});
}
```

Pass the current container budget as `available_width` for nested layouts
whose width depends on siblings. In a column whose inner width is already
known, pass zero to use that width. With neither a known width nor an explicit
width or cap, the group uses one row. `box.gap` sets the vertical row gap.
Set the group box's fill, border, padding and corners independently from
segment paint. Use the group's own ID for a [box shadow](ELEMENT_SHADOWS.md).
Selection requests, Tab order, and child callbacks follow the existing group
contract. The Button gallery's **Joined · wraps on resize** example shows the
group at wide and narrow canvas sizes.

## Retained action groups in C

Create a `CUI_BRIDGE_BUTTON_GROUP` under a retained container and add direct
`CUI_BRIDGE_BUTTON` children. The group joins them horizontally by default.
Use its ordinary text setter to name the toolbar for accessibility. Each
child keeps its own label, size, variant, disabled state and supported Button
shadows. Configure orientation and a shared focus treatment on the group.
Use `cui_bridge_button_set_paint_v1` on a child for copied phase paint.
The Selected phase sees the committed group selection during the same step.
[Retained paint example](BUTTON_STYLES.md#configure-copied-paint-in-retained-c)

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_week_button(cui_bridge_app *app, cui_bridge_node parent,
                                  cui_bridge_node *week) {
    if (!week)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!(cui_bridge_button_group_versions() & CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1))
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    cui_bridge_node group;
    cui_bridge_status status =
        cui_bridge_node_create(app, parent, CUI_BRIDGE_BUTTON_GROUP, "range-actions", &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_text(app, group, "Time range");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_button_group_configure_v1(
            app, group, 0, CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1);
    cui_bridge_node day, child;
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "show-day", &day);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, day, "Day");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "show-week", &child);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, child, "Week");
    if (status == CUI_BRIDGE_OK)
        *week = child;
    else
        (void)cui_bridge_node_remove(app, group);
    return status;
}
```

Step the app and handle the ordinary queued Click events for the child
handles. Mouse, keyboard and accessibility activation follow the Button
queue contract, including stale-handle filtering. Disabling the group
suppresses its child actions. Set `CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1`
for vertical joins. The group supports up to 256 children and uses a
single workspace per app, allocated when its first group is created.
Python, JavaScript, TypeScript, Go and Rust also expose these groups.

## Share segment styles in retained C

Set a common design size and Button variant when every segment belongs to
the same visual control. A named size overrides each segment's size. Use
`CUI_BRIDGE_SIZE_INHERIT` to keep individual sizes. The variant override
is explicit, and Compact and Outline are the same options as on the
immediate Styled group. Passing NULL restores each child's own size and
variant. The group's axis and focus treatment have separate settings.

Use `cui_bridge_button_group_set_background_v1` for a shared gradient or
solid fill in Draw V2. A segment can override that fill in the same phase
using `cui_bridge_button_set_background_v1`.
[Retained Draw V2 guide](BRIDGE_DRAW_V2.md#style-button-states-and-joined-segments)

```c
const cui_bridge_button_group_style_v1 style = {
    .struct_size = sizeof style,
    .schema_version = 1,
    .flags = CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1,
    .variant = CUI_BRIDGE_BUTTON_OUTLINE,
    .design_size = CUI_BRIDGE_SIZE_MD,
};
cui_bridge_status status = cui_bridge_button_group_set_style_v1(app, group, &style);
const cui_bridge_button_paint_v1 selected = {
    .struct_size = sizeof selected,
    .schema_version = 1,
    .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1,
    .background_rgba = 0x244980ff,
    .foreground_rgba = 0xffffffff,
};
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_button_group_set_paint_v1(
        app, group, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &selected);
```

For each phase, the group contributes the default fields. A Button's
own patch in that same phase overrides the fields it supplies. A local
radius can replace the group's corners, and a local empty shadow list
clears the group's shadow layers. Join masks still keep internal corners
square. The ordinary Button phase order still applies, including replay
of Instance fields for Selected and Disabled. Use Selected paint for
colors that should vary with selection. Clear an individual phase by
passing NULL for that phase. The setters copy their inputs and apply
to Buttons added later. A shared Ghost variant uses its normal hover
paint. Use a Hover phase patch to customize it. [Button phase order](BUTTON_STYLES.md)

Use `cui_bridge_set_design_size(app, group, CUI_BRIDGE_SIZE_SM)` to resize
the segments without changing the group's paint or selection. The most
recent write through the shared setter or the group style sets the size.
`CUI_BRIDGE_SIZE_INHERIT` restores the sizes of individual Buttons. Use
`cui_bridge_set_control_cursor_v1` on the group for a cursor shared by its
segments. An individual Button can override it. Set that Button to
`CUI_BRIDGE_CURSOR_INHERIT_V1` to follow the group again.

Probe `CUI_BRIDGE_BUTTON_GROUP_SHARED_STYLE_V1` in
`cui_bridge_button_group_versions()` when using an installed provider.
The runnable C schedule example gives Day and Week a shared size and
selected foreground, lets Week override its selected fill, and updates the
summary from the same copied Change event.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_button_group_style_example
./build/bridge_button_group_style_example
```

Add `--native /path/to/font.ttf` to launch the example with an SDL-enabled
build. The shared setters are available to C callers. Existing language
builders can continue to style each child. [C schedule](../bindings/bridge/examples/button_group_style.c)

## Style the retained group shell

Check for `CUI_BRIDGE_BUTTON_GROUP_SHELL_V1` before calling
`cui_bridge_button_group_set_shell_v1` on an installed provider. The setter
copies the configuration on the app thread between steps. Pass NULL to reset
it. The shell owns its solid fill, border, corners and padding. A positive
`segment_width` enables horizontal wrapping and `row_gap` specifies spacing
between rows. A root group follows the current viewport width. A group
directly inside a root Column follows its padded inner width. Direct groups
in a Dialog or AlertDialog Footer also follow the current space for actions.
Set `max_width` to cap the group or to supply a width inside an unresolved
parent. [Responsive Footer example](DIALOG_COMPOSITION.md#join-named-footer-actions-in-a-buttongroup)

In a named Notification Body or Actions slot, the group accounts for the
card width and padding of containers such as GroupBox. The existing segment
handles retain focus and selection when the rows reflow. Run
`./build/bridge_button_group_style_example --notification` for the
windowless schedule example. Add `--native /path/to/font.ttf` after
`--notification` to launch it with an SDL-enabled build.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_calendar_group(cui_bridge_app *app, cui_bridge_node group) {
    if (!(cui_bridge_button_group_versions() & CUI_BRIDGE_BUTTON_GROUP_SHELL_V1))
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    const cui_bridge_button_group_shell_v1 shell = {
        .struct_size = sizeof shell, .schema_version = 1,
        .max_width = 480, .padding = 8, .radius = 10,
        .segment_width = 112, .row_gap = 6, .border_width = 1,
        .background_rgba = 0xe8edf5ff, .border_rgba = 0xc2cdddff,
    };
    return cui_bridge_button_group_set_shell_v1(app, group, &shell);
}
```

Use `cui_bridge_set_box_shadows_v1` on the group handle for its shadow.
Each segment can still use its own phase or shadow settings. For a vertical
group, keep `segment_width` and `row_gap` at zero. The retained schedule
example uses a wrapped outlined selector and applies its existing typed
selection notifications. Shell authoring is available in C.
[Retained schedule](../bindings/bridge/examples/button_group_style.c)

## Fit joined actions beside a document

Put an ordinary ButtonGroup and a growing TextView in the same definite Row.
The group contributes its current label widths, compact sizing if enabled,
and shell padding before the document wraps. A vertical group contributes
its widest segment. This also works when the group is inside a fitting
tools Column. A group configured to wrap its segments follows its own
[allocated-width rules](#style-the-retained-group-shell).

For example, add a growing `document` and these controls to a
`review_row` in the [retained C workspace](RESPONSIVE_LAYOUT.md#reflow-an-editing-row).
Here `check` checks each bridge result, as in the runnable workspace.

```c
check(cui_bridge_set_visual_size(app, review_row, -1, 0));
check(cui_bridge_set_gap(app, review_row, 12));
check(cui_bridge_set_visual_size(app, document, -1, 160));

cui_bridge_node actions, preview, publish;
check(cui_bridge_node_create(app, review_row, CUI_BRIDGE_BUTTON_GROUP,
                             "Review actions", &actions));
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "preview", &preview));
check(cui_bridge_set_text(app, preview, "Preview"));
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "publish", &publish));
check(cui_bridge_set_text(app, publish, "Publish"));
```

Both action handles still deliver their ordinary Click. Changing the Publish
caption or the surrounding type updates the text wrapping on that step.
Use a [responsive pane policy](RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit)
when the action group and document should stack at narrow widths.

A horizontal or vertical nonwrapping ButtonGroup can also set the height
of an ordinary action Row above a filling viewport. The Row accounts for
the current segment typography and shell padding.
[Action row guide](RESPONSIVE_LAYOUT.md#fit-an-action-row-above-a-growing-workspace)

To put a wrapping ButtonGroup above a scrolling document, make the group
and a filling TextView direct children of a definite-width, definite-height
Column. The group takes its current rows, shell padding, and row gaps. The
TextView gets the remaining height on the same step as the wrap. This works
inside growing nested Columns and inside the action Column of a responsive
header. [Responsive workspace guide](RESPONSIVE_LAYOUT.md#stack-a-header-above-a-filling-document)

## Retained single and multiple selection in C

Use `cui_bridge_button_group_set_selection_v1` to set the mode and the initial
value after creating the children. Single selection allows zero or one child.
Activating a different child selects it and clears the previous choice.
Activating a selected child in Multiple mode toggles it off. Each accepted
activation queues the ordinary Button Click. When the value changes, the group
queues a Change immediately after that Click. Action mode is the default. It
still queues only child clicks. Activating the group background has no effect.
An Action-mode group directly in a retained Dialog or AlertDialog Footer can
mark individual Buttons as named dialog actions. These use the owning
dialog's dismissal policy. [Joined Footer actions](DIALOG_COMPOSITION.md#join-named-footer-actions-in-a-buttongroup)

Pass complete live child handles when setting the value. The setter is silent
and replaces the selection after validating every handle. Removing a child also
updates the live selection silently. `cui_bridge_button_group_get_selection_v1`
copies the current value in the order of the children. It can be newer than a
Change notification already in the queue.

```c
#include <cui/cui_bridge.h>

cui_bridge_status choose_initial_range(cui_bridge_app *app, cui_bridge_node group,
                                       cui_bridge_node day) {
    if (!(cui_bridge_button_group_versions() & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_button_group_set_selection_v1(
        app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1, &day, 1);
}

static int same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

/* Call after each step. This example owns the app's only event drain. */
cui_bridge_status handle_range_changes(cui_bridge_app *app, cui_bridge_node group,
                                       cui_bridge_node day, cui_bridge_node status_label) {
    cui_bridge_button_group_notification_v1 event;
    cui_bridge_node selection[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN];
    char text[4097];
    uint32_t text_required, count;
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_button_group_notification_v1(
            app, sizeof event, 0, &event, text, sizeof text, &text_required,
            selection, CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN, &count);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (event.change.mode && same_node(event.notification.node, group) && count == 1) {
            status = cui_bridge_set_text(app, status_label,
                same_node(selection[0], day) ? "Showing today" : "Showing this week");
            if (status != CUI_BRIDGE_OK)
                return status;
        }
        /* Dispatch other notifications here in larger applications. */
    }
}
```

The retained value commits during submission. Use the Change to apply a side
effect such as updating a filtered view. The Click can still serve independent
button actions. The immediate C API remains available for synchronous approval
or rejection of a selection request.

The typed poller returns copied child handles in presentation order and includes
the initiating child, selection mode, frame, and available source and event
index. Those handles can outlive their positions in the tree. A pending
notification for a removed group is discarded. If text or selection capacity
is too small, the two required sizes are reported and the live event stays
queued. The fixed-size V1 pollers can still consume a group Change. Their legacy
view exposes the count and the selected handle for Single mode. The click-only
poller skips Change.

A changed activation commits only if the queue has room for both entries and
the copy can be allocated. `cui_bridge_step` reports capacity or out-of-memory
on rejection. Earlier admitted activations keep their committed values and
queued events. Snapshot storage is bounded by the app's event limit and 256
handles per snapshot. Draining or discarding an event releases its copy.

## Build a retained group in Python

Add direct Buttons with `children` before setting the selection. Use
`orientation("vertical")` for a vertical group and set the shared
`focus_treatment` on the group. The default `"action"` mode leaves each Button
responsible for its own `on_click`. In `"single"` or `"multiple"` mode,
`on_change` receives a `ButtonGroupChange` after the native frame returns.

```python
from cui_bridge import App, button, button_group, column, label

day, week = button("Day"), button("Week")
status = label("Showing Day")

def update_range(event):
    status.label(f"Showing {event.selected_buttons[0].key}")

ranges = (button_group("range").children(day, week)
          .focus_treatment("outer-ring").selection("single", day)
          .on_change(update_range))

with App() as app:
    app.mount(column().gap(12).children(ranges, status))
    app.step()
    app.dispatch()
```

Use either `app.dispatch()` for callbacks or `app.poll_events()` to consume the
same events yourself. A changed activation queues the child Click immediately
before the group Change. The Change contains a copied tuple of full handles
and the corresponding Buttons in child order. A stale child has its original
handle and a `None` Button reference. `activated_handle`, `activated_button`,
`source` and `event_index` identify the activation when available.
`current_selection()` returns `(mode, buttons)` for the live value. Replace it
silently with `selection(mode, *buttons)`, including inside a Python callback.
The callback observes a committed value. Use the immediate C route for
synchronous approval or rejection.

Use `app.supports_button_groups()` for Action presentation and
`app.supports_button_group_selection()` for Single and Multiple support.
The [runnable example](../bindings/python/examples/button_group.py) steps
headlessly by default. Pass `--font /path/to/font.ttf` to open the SDL reporting
view with a compatible native build.

## Build a retained group in JavaScript or TypeScript

Use `button_group(key).children(...buttons)`. Choose Action, Single or Multiple
with `selection(mode, ...buttons)`. Check `app.supports_button_groups()` for
joined actions and `app.supports_button_group_selection()` for selection.

```javascript
const {App, button, button_group, column, label} = require('./bindings/node/index.cjs');

const app = new App();
try {
  const day = button('day').label('Day');
  const week = button('week').label('Week');
  const status = label('Showing Day');
  const ranges = button_group('range').children(day, week)
    .focus_treatment('outer-ring').selection('single', day)
    .on_change(event => status.label(event.selectedButtons[0] === week ? 'Showing Week' : 'Showing Day'));
  app.mount(column().gap(12).children(ranges, status)).step();
} finally {
  app.dispose();
}
```

`app.step()` dispatches after the native frame. The initiating Button's
`on_click` comes immediately before the group `on_change` if the selection
changes. A group callback receives a `ButtonGroupChangeEvent` with copied
`selectedHandles`, `selectedButtons`, and the available activation evidence.
`current_selection()` reads the live `{mode, selectedButtons}` and may be
newer than a pending event. `selection()` applies programmatic changes silently.

For manual dispatch, pair `app.step_only()` with
`app.poll_button_group_notification_v1()`. That poller drains the same queue
as `step()` and the other notification pollers. It returns ordinary V1
notifications and adds the `kind: 'button-group-change'` snapshot with its exact
`bigint` frame sequence. A removed child can appear as an `undefined` Button
reference with its original handle preserved. The JavaScript and TypeScript
examples show a view updating after a selection.
[JavaScript](../bindings/node/examples/button-group.cjs) ·
[TypeScript](../bindings/typescript/examples/button_group.ts)

## Build a retained group in Go

Use `cui.ButtonGroup(key).Children(...)` with direct Buttons. The group starts
in horizontal Action mode. `ButtonGroupLayout` selects its orientation and
common focus paint. `ButtonGroupSelection` selects Single or Multiple mode
and an initial value. Probe Action and layout with
`app.SupportsButtonGroups()`, and selection with
`app.SupportsButtonGroupSelection()` when using a shared bridge.

```go
day := cui.Button("day").Text("Day")
week := cui.Button("week").Text("Week")
status := cui.Label("Showing Day")
ranges := cui.ButtonGroup("range").Children(day, week).
    ButtonGroupLayout(cui.ButtonGroupHorizontal, cui.ButtonFocusOuterRing).
    ButtonGroupSelection(cui.ButtonGroupSingle, day).
    OnButtonGroupChange(func(change cui.ButtonGroupChange) {
        if len(change.SelectedButtons) == 1 && change.SelectedButtons[0] == week {
            _ = status.SetText("Showing Week")
        } else {
            _ = status.SetText("Showing Day")
        }
    })
err := app.Mount(cui.Column("report").GapUnits(3).Children(ranges, status))
```

`app.Dispatch()` invokes callbacks after `Step`. For manual delivery, use
`app.PollButtonGroupEvent()` to consume the same FIFO. Its `Change` field is
present on typed group snapshots. Existing `PollEvent()` can still consume
the ordinary projection. A changed activation queues a child Click followed by
the group Change. A typed `OnButtonGroupChange` handler takes precedence over
`OnChange` for the group event. Pass `nil` to restore ordinary delivery.

The Change owns its copied selection and the available activation evidence.
`SelectedButtons` and `ActivatedButton` can contain nil references for removed
children. The corresponding handles remain available. Use
`CurrentButtonGroupSelection()` for the latest state and
`SetButtonGroupSelection(mode, buttons...)` for an atomic, silent update on
the app goroutine, including from a Go callback.

Run the [complete report](../bindings/go/examples/button_group/main.go) from
`bindings/go` with `go run ./examples/button_group`. It opens no window and
verifies a clicked range updates the report. For a native Linux window,
use `go run -tags cui_native ./examples/button_group --font /path/to/font.ttf`.
For an existing SDL shared bridge, set `CUI_BRIDGE_LIBRARY` to its absolute
path and use `-tags cui_dynamic` instead.

## Build a retained group in Rust

Check `app.supports_button_groups()` for joined Action groups and
`app.supports_button_group_selection()` for Single and Multiple support.
Use `app.build_button_group(Some(parent), key)` or pass `None` for a root.
Then use the ordinary Button builder with the group as parent.

```rust
let range = app.build_button_group(Some(report), "range")?
    .button_group_layout(ButtonGroupOrientation::Horizontal, ButtonFocusMode::OuterRing)?
    .finish();
let day = app.build_child(range, Kind::Button, "day")?.text("Day")?.finish();
let week = app.build_child(range, Kind::Button, "week")?.text("Week")?.finish();
app.set_button_group_selection(range, ButtonGroupMode::Single, &[day])?;
app.on_button_group_change(range, move |change| {
    if change.selected.first().and_then(|item| item.node) == Some(week) {
        println!("Showing the last week.");
    }
})?;
```

A changed activation queues a child Click followed by the group Change.
`dispatch()` runs handlers after `step()`: the typed group handler takes
precedence over `on_change_event`. To restore ordinary group delivery, call
`clear_button_group_change_handler`. Handlers borrow a snapshot for the call.
Clone it for deferred use. A snapshot preserves the removed child's handle
even when its `node` is absent. The source and event index are optional.

Edit app-owned data inside the handler. To mutate the UI, apply the update
after `dispatch()` or in the `run_with` after-frame hook, which receives
`&mut App`. The live `button_group_selection` getter can be newer than a
queued Change. `set_button_group_selection` updates the mode and value
atomically and silently. Both require the selection capability.

For manual delivery, use `poll_button_group_notification_v1` to read owning
`Ordinary(NotificationV1)` or `Change(ButtonGroupChange)` entries from the
same queue. Polling does not run handlers or repeat changes. Older providers
without the optional selection exports return an availability error and
preserve pending events for the existing pollers or dispatch.

Run the [complete reporting UI](../bindings/rust/examples/button_group.rs)
from `bindings/rust` with `cargo run --offline --locked --example button_group`.
It verifies the view update headlessly. With the documented native build
dependencies installed, launch the same UI with
`cargo run --features native --example button_group -- --font /path/to/font.ttf`.
[Native dependencies and shared-provider setup](RUST_BUILDERS.md)

## Base composition

For Base composition, open the actual group box, call `cui_base_button_group_begin`, open each stable child box and call `cui_base_button_group_item` once, then call `cui_base_button_group_end` before closing the group. Missing/duplicate registration, stale frames, cross-context workspace reuse and reentrant dispatch reject without application callbacks. Partial Core registration is not rolled back; retain ordinary Core error handling. Reset abandoned workspaces before reuse, context recreation, or a complete 64-bit frame-sequence cycle.

Core's read-only `cui_event_accepted_activation` reports only activation accepted during current widget registration, in original frame-event order. Raw `cui_event_activation` remains compatible. Current disabled/loading role/modal metadata can invalidate a record; the query does not consume it. `cui_frame_sequence` is nonzero only during ordinary interactive submission and increments on successful begin even with zero delta time. `cui_frame_is_submitting` also admits passive inert/layout-only submission. Both reject measurement, layout resolution, prepaint and outside-frame queries; neither is a clock or persistent context identity.

Evidence: focused Core and Base tests cover multiple queued events, controlled accept/reject, source/all activation policies, cancellation, background identity, disabled/loading, snapshot and workspace lifecycle. Styled tests measure joins and text containment across four legacy sizes, fourteen design sizes, two density fonts, both axes and twelve variants, plus passive ancestry. Actual Chromium 1208 runs the WASM Core/components/software painter and genuine mouse/CDP touch events, checking joined pixels, shipped SVG pixels, custom cursor and callback behavior. The SDL Xvfb fixture pushes real SDL events through the adapter and renders native draw commands; it is queued-event evidence, not physical OS/device coverage. These tests do not establish complete Button-family parity, native font coverage at every size, or physical touch-device behavior.
