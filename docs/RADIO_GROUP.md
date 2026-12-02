# RadioGroup

`cui_radio_group` supplies a bounded collection of up to 64 radio options. Each
item has a stable, unique, nonzero `cui_id`, a label and an optional disabled flag.
The application owns one selected ID (`0` means no selection) and persistent
`cui_radio_group_state`. Existing `cui_radio` and `cui_radio_ex` remain compatible.

```c
#include <cui/cui_radio_group.h>

typedef struct {
    cui_id selected;
    cui_radio_group_state radio;
} settings;

static void accept_delivery(void *user, cui_id requested) {
    settings *model = user;
    model->selected = requested;
}

void delivery_settings(cui_context *ui, const cui_theme *theme, settings *model) {
    cui_radio_group_item items[] = {
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false},
        {cui_id_from(ui, "express"), cui_string("Express unavailable"), true}};
    cui_radio_group(ui, cui_id_from(ui, "delivery"), theme, items, 3,
        &model->selected, &model->radio,
        (cui_radio_group_options){.name = cui_string("Delivery options"),
            .vertical = true, .on_change = accept_delivery, .change_user = model});
}
```

With a callback, each validated request invokes it once; the group does not write
the selected model. Accept by updating the selected ID synchronously, or reject by
leaving it unchanged. Without a callback, the group updates the selected ID.
Activating the already selected option produces no callback. Requests are resolved
before any option is painted, so accepted and rejected state produce coherent
checked snapshots and selected marks in the same frame. Multiple queued navigation
events advance in order. A callback must not change the item array or destroy its
model during the call. Labels/items are borrowed for the synchronous frame build;
retain ordinary Core text lifetimes through rendering as required by the host.

Arrow keys move focus and request selection, skipping disabled items and wrapping.
Home and End choose the first and last enabled option. Enter/Space activate the
focused option. One enabled item is in the Tab sequence: the focused item while
focus is within the group, otherwise the selected enabled item or first enabled
item. `skip_tab` removes all group options from that sequence while pointer focus
and explicit keyboard focus remain available. Disabled groups have no tab stop and
reject activation. A removed or newly disabled focused item moves focus to an
enabled fallback, without inventing a selection callback. An empty/all-disabled
group clears its own focus. External focus is retained.

Selection IDs are stable across reorder. A removed selection stays caller-owned
and paints no selected option; a disabled selected option remains checked but
cannot activate. The application decides whether to clear or replace those model
values. This preserves controlled callback semantics during collection changes.
Invalid inputs (duplicate/zero IDs, more than 64 items, invalid sizes or gaps) return
`valid=false` before registering the collection. No heap allocation is performed.

The collection emits RADIOGROUP semantics with orientation/name/required/invalid;
children emit RADIO with parent, checked, disabled, position and set size. These
are portable snapshots, not a native OS accessibility bridge. Shared cursor and
interaction queries can be applied to stable item IDs after submission.

The component supports four legacy control sizes and all 14 design sizes,
including theme density. It uses the existing selection mark renderer and the
same indicator/font/theme colors as the standalone radio. The separate base API
registers/reduces behavior without styled layout; a custom renderer must submit
boxes with the same IDs. Do not register another interactive radio with the same
ID after calling the base API. Standalone Radio accepts decorative composition
through `cui_radio_options.content`.

Radio and RadioGroup use the containing box's typography for built-in text.
A description uses seven eighths of the label size, the same face and the
same line-height policy. The description keeps the theme's muted color.
The style callbacks receive these resolved defaults and can refine them.
[Choice typography example](CONTROLS.md#share-typography-across-choice-controls)

## Style the group and its options

Use `cui_radio_group_present_styled` to customize the container and rows.
Pass the same `cui_radio_styles` item callbacks to
`cui_radio_present_styled` for a standalone option. Callbacks receive the
resolved theme, size and state as editable paint. The `cui_box` fields control
padding, gaps, backgrounds, borders and radii. Set indicator sizes in logical
pixels. Label and description paint use the standard CUI font family, weight,
size and line-height controls.

```c
static void emphasize_selected(cui_context *ui, void *user, cui_id option,
                               bool checked, bool disabled, cui_radio_paint *paint) {
    (void)ui;
    (void)option;
    (void)checked;
    (void)disabled;
    const cui_theme *theme = user;
    paint->root.padding = 8;
    paint->root.radius = theme->radius;
    paint->root.background = theme->secondary;
    paint->label.style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
}

/* Inside composition, with a writable theme and caller-owned selected/state. */
cui_radio_group_present_styled(ui, group_id, theme, items, item_count, &selected,
    &state, (cui_radio_group_options){.vertical = true},
    (cui_radio_group_presentation){0}, NULL, 0,
    (cui_radio_group_styles){.items = {.checked = emphasize_selected, .user = theme}},
    (cui_selection_handler){0});
```

Selection requests and observers run before painting. Each option applies
the instance callback, then the checked callback if selected, and the disabled
callback if ineligible. The optional group callback runs first. Paint and
userdata are borrowed for the synchronous call. Use interaction queries from
style callbacks and leave composition and the selection model alone. Group
orientation comes from `options.vertical`. The built-in fill and checkmark can
animate together. A callback that sets the indicator background chooses the
fill for that frame, and mark alpha still follows the motion sample.

Try **Styled cards** in the Radio gallery to copy a complete C example with a
styled container, hover and checked rows. Custom paint callbacks are immediate C
APIs. The retained bridge and its language builders set copied state layers
for the group and its options.
[Retained C](BRIDGE_COMPONENTS.md#style-retained-radio-states-from-c) ·
[Language examples](BRIDGE_COMPONENTS.md#style-radio-states-in-language-builders)

## Style the indicators by state

Use `cui_radio_group_present_styled_v2` in a frame with Draw V2 backgrounds
enabled. Pass one palette per item in submission order. The function copies
the brushes into caller-owned scratch before it dispatches selection callbacks.
Keep the scratch workspace separate from the brushes and available for the
entire call. Callbacks must leave the workspace alone. Store it on the
application model and reuse it across calls when those calls run sequentially.

```c
#include <cui/cui_radio_group.h>

bool draw_delivery_options(cui_context *ui, const cui_theme *theme,
                           cui_id *selected, cui_radio_group_state *state,
                           cui_radio_group_background_workspace *scratch) {
    const cui_radio_group_item options[] = {
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false},
    };
    cui_background standard, priority;
    if (!cui_background_make_solid((cui_background_color){0.16f, 0.25f, 0.70f, 1},
                                   &standard) ||
        !cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.45f, 0.10f, 0.64f, 1}, 0},
            (cui_background_stop){{0.78f, 0.18f, 0.25f, 1}, 1}, &priority))
        return false;

    const cui_state_backgrounds palettes[] = {
        {.selected = &standard}, {.selected = &priority},
    };
    cui_radio_group_event_result result = cui_radio_group_present_styled_v2(
        ui, cui_id_from(ui, "delivery-options"), theme, options, 2, selected, state,
        (cui_radio_group_options){.vertical = true, .name = cui_string("Delivery")},
        (cui_radio_group_presentation){0}, NULL, 0, (cui_radio_group_styles){0},
        (cui_selection_handler){0},
        (cui_radio_group_backgrounds){.items = palettes, .count = 2, .workspace = scratch});
    return result.legacy.valid;
}
```

For a standalone option, use `cui_radio_present_styled_v2` with the shared
integer value or `cui_radio_events_v2` with a caller-owned Boolean.
The fill applies to the indicator. An authored focus fill takes precedence
while keyboard focus is visible and its ring is enabled. Otherwise the
selected, pressed or hovered state determines the phase, with the normal
entry as fallback. A disabled option uses the disabled entry or the built-in
fill. Group acceptance updates the fill in the same submission. A controlled
standalone request keeps the submitted Boolean for that frame. Invalidate
after accepting a request so the next submission paints the new value.
The mark keeps its motion settings.

An invalid brush sets a bit at its `CUI_STATE_BACKGROUND_*` phase in the
standalone output or the workspace's `rejected_phases[i]`. Draw V1 and Draw V2
frames without backgrounds use the ordinary fills. In the WASM gallery,
**Gradient fills** demonstrates both group and standalone use.
[Retained C example](BRIDGE_DRAW_V2.md#style-retained-radio-indicators)

## Set keyboard tab order

Set `.custom_tab_index = true` and a signed `.tab_index` on the immediate C
presentation. Lower indices come first. Controls at the same index follow
submission order, and ordinary stops use index zero. One group option at a time
remains in the Tab sequence. Arrow keys, Home and End still follow item order.
Disabled options and `skip_tab` remain ineligible.

```c
cui_radio_group_present(ui, group_id, theme, items, item_count,
    &selected_id, &navigation, (cui_radio_group_options){.vertical = true},
    (cui_radio_group_presentation){.custom_tab_index = true, .tab_index = -2},
    (cui_selection_handler){0});
```

Pass the same presentation to `cui_radio_group_present_with_content` when
options include descriptions or tooltips. For standalone Radio, set the fields
on `cui_radio_presentation` in `cui_radio_present`. Its existing
`cui_radio_options.tab_index` alias remains Checkbox-only.

Try **Custom tab order** in the WASM Radio demo. Tab visits the delivery
options before the reset button, even though the button appears first.
Retained C, Python, JavaScript, TypeScript, Go and Rust expose the same
ordering through the optional bridge feature. [Retained examples](BRIDGE_COMPONENTS.md#set-signed-radio-tab-order)

## Add descriptions and custom content

`cui_radio_group_present_with_content` accepts one optional descriptor per
option. Use `description` for supporting text. The item label remains the
accessible name, and the supporting text is also the semantic description.
Use `max_width` to cap the option's text column in logical pixels. Leaving it
zero lets the parent layout determine the available space.

```c
const cui_radio_group_content content[] = {
    {.description = cui_string("Arrives in four business days"), .max_width = 205},
    {.description = cui_string("Arrives Wednesday with tracked delivery"), .max_width = 205}
};

cui_radio_group_present_with_content(
    ui, group_id, theme, items, 2, &selection, &navigation,
    (cui_radio_group_options){.vertical = true, .name = cui_string("Delivery options")},
    (cui_radio_group_presentation){.motion = &motion}, content, 2,
    (cui_selection_handler){0});
```

Supply `content` and exactly one descriptor per item, or pass `NULL, 0`. A
zeroed descriptor preserves ordinary label layout for that option. The
presenter copies the small descriptor array before synchronous selection
requests. Description bytes and callback userdata still follow ordinary
frame lifetimes. An optional `content` callback runs once per submitted row
after the selection request and observer have completed. Its subtree paints
and participates in layout while the row remains the only focus and
activation target. Submit decorative content such as styled labels or art
and put selection instructions in the accessible name or description.

Retained applications can attach copied description text to each direct
RadioGroup Item with the existing detail setter. The runnable delivery forms
use that path. [Retained descriptions](BRIDGE_COMPONENTS.md#describe-retained-radio-options)
The C bridge and all five language bindings can opt into children from a
bounded set of decorative nodes. In retained C, set the group's accessible
name with `cui_bridge_set_text`. Both Radio and RadioGroup can be mounted in
a Notification Body or Actions slot.
[Retained decorative content](BRIDGE_COMPONENTS.md#compose-retained-radio-option-content) ·
[Report visibility example](NOTIFICATION_COMPOSITION.md#choose-report-visibility-in-retained-c)

## Add a tooltip

Keep one zero-initialized `cui_radio_tooltip_state` per option in the same
model as the selection. Build the hint descriptor during submission and
pass the viewport in logical pixels. Give the hint its own stable ID.
Use the same state and ID on successive frames.

```c
/* The model retains priority_hint_state. The host supplies viewport. */
const cui_radio_tooltip priority_hint = {
    .id = cui_id_from(ui, "priority-hint"),
    .state = &priority_hint_state,
    .text = cui_string("Track your package online"),
    .options = {
        .viewport = viewport,
        .side = CUI_POPUP_RIGHT,
        .width = 220,
        .gap = 8,
        .open_delay = .35f,
    },
};
const cui_radio_group_content content[] = {
    {.description = cui_string("Arrives in four business days")},
    {.description = cui_string("Arrives Wednesday"), .tooltip = &priority_hint},
};
cui_radio_group_present_with_content(
    ui, group_id, theme, items, 2, &selection, &navigation,
    (cui_radio_group_options){.vertical = true, .name = cui_string("Delivery options")},
    (cui_radio_group_presentation){0}, content, 2, (cui_selection_handler){0});
```

Standalone Radio accepts the same descriptor through
`(cui_radio_presentation){.tooltip = &priority_hint}` in `cui_radio_present`.
Use the ordinary label or the standalone accessibility label to name the
option. An explicit group description takes precedence over the tooltip in
the option's accessibility details. The radio row remains the focus and
activation target.

The common Tooltip opens after hover or focus and dismisses on Escape. A tap
may open it when the host focuses the option. Either disabled flag hides it.
Omitted and inert frames break the delay sequence. Reset the state when
recreating the UI context. Honor `cui_needs_redraw` while Tooltip delays are
pending. An unavailable viewport hides the panel until valid bounds return.

Descriptors and state must stay valid through the submission, including any
synchronous selection and decoration callbacks. Text follows the ordinary
frame lifetime. Distinct tooltips need distinct IDs and state. Local tooltip
ID conflicts and missing text or state reject the submission before selection.
Global ID conflicts follow the normal composition error contract.

The WASM gallery shows the Priority hint. Retained C applications can use
the copied [bridge tooltip setter](BRIDGE_COMPONENTS.md#add-tooltips-to-retained-radio-options).

## Animate the marks

For animated RadioGroup presentation, keep a zero-initialized
`cui_radio_group_motion` beside the selected ID and navigation state. Give each
group its own motion state. Pass it to `cui_radio_group_present` each frame.

```c
/* Keep these fields in the application model. Initialize them once. */
typedef struct {
    cui_id selected;
    cui_radio_group_state navigation;
    cui_radio_group_motion motion;
} delivery_choice;

double draw_delivery_choice(cui_context *ui, const cui_theme *theme,
                            delivery_choice *choice) {
    cui_radio_group_item items[] = {
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false}};
    cui_radio_group_event_result result = cui_radio_group_present(
        ui, cui_id_from(ui, "delivery"), theme, items, 2,
        &choice->selected, &choice->navigation,
        (cui_radio_group_options){.vertical = true, .name = cui_string("Delivery")},
        (cui_radio_group_presentation){.motion = &choice->motion},
        (cui_selection_handler){0});
    return result.legacy.valid ? choice->motion.next_wake_seconds : 0;
}
```

Use the returned deadline on the frame clock. Zero means the animation needs
no frame. The first submission snaps to the model. Later accepted selections
crossfade the outgoing and incoming marks and their circular fills. Selection callbacks,
keyboard focus and checked semantics reflect the new choice in that frame.
Reversing selection redirects the running spring. Motion follows stable item
IDs on reorder, and removed options release their slots. The theme's
`spring_control` and the context's reduced-motion preference govern the fade.

Use `presentation.parts` and `presentation.part_count` to combine animation
with [named indicator styling](NAMED_SELECTION_INDICATORS.md). Existing
`on_change` and typed selection observers preserve their synchronous order.
With a null motion pointer, the style has immediate marks.

### Standalone Radio

Use `cui_radio_present` when a standalone Radio needs an animated mark. Retain
one zero-initialized `cui_radio_motion` per option. The existing shared integer
and `bool` change result follow `cui_radio_ex`. For sibling choices, use
RadioGroup when you need coordinated paint, checked semantics and arrow navigation.

```c
/* Keep selected and priority_motion in your application model. */
bool changed = cui_radio_present(ui, cui_id_from(ui, "priority"), theme,
    cui_string("Priority"), &selected, 1, (cui_radio_options){0},
    (cui_radio_presentation){.motion = &priority_motion});
```

Schedule `priority_motion.next_wake_seconds` as you would for the group. The
context reduced-motion setting applies to both. A retained C app can opt in
with `cui_bridge_radio_set_motion_v1`. See [the bridge guide](BRIDGE_COMPONENTS.md#animate-retained-radio-selection-from-c).

The headless test asserts same-frame selection paint, semantic set relationships,
callback rejection/acceptance, selected no-op, keyboard wrap/disabled skipping,
queued navigation, one tab stop, touch drag/cancel suppression, focus cleanup,
bounded validation and all 14 design sizes at two densities. Motion tests check
stable mark geometry and state across reorder, removal and disabled options.
Chromium checks fading, reversal, reduced motion and that frames stop when the
fade settles. It also exercises mouse, keyboard and CDP touch on the visible options.
Chromium touch emulation is not evidence from a physical mobile device.

### Request standalone selection

Use a controlled boolean when the application can decline selection. Keep
`choice` alive between frames and pass it to `draw_choice` inside your
application's parent box. The handler runs synchronously. This example accepts
when `editable` is true and requests a new frame to display the assigned value.

```c
#include <cui/cui_components.h>

typedef struct {
    cui_context *ui;
    bool checked, editable;
} choice;

static void request_priority(void *user, const cui_component_boolean_request *event) {
    choice *model = user;
    if (model->editable) {
        model->checked = event->requested;
        cui_invalidate(model->ui);
    }
}

cui_component_action_result draw_choice(choice *model, cui_id id, const cui_theme *theme) {
    return cui_radio_events(model->ui, id, theme, cui_string("Priority"), model->checked,
        (cui_radio_options){0}, (cui_radio_presentation){0}, (cui_radio_styles){0},
        (cui_component_boolean_handler){request_priority, model});
}
```

Use `request_count` to summarize deliveries. Perform the assignment through
one path. The handler in this example owns the assignment. See
[Controlled boolean requests](BOOLEAN_EVENTS.md#standalone-radio) for timing,
payload ownership and compatibility.
