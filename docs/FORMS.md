# Form and Field

The frozen 0.7.1 Form composes application-owned controls. It does not store
values, validate inputs, or submit automatically. CUI follows that contract:
`cui_form` accepts a borrowed array of typed `cui_form_field` descriptors and
callbacks for controls, labels, descriptions, and the optional footer. Callbacks
run each frame for visible fields. The application owns callback data and strings.

The default is one column, vertical labels, 140-pixel horizontal label width,
medium density, and no footer. Use `cui_form_options_default`, or zero initialize
options. Width defaults to 480. Columns and label orientation are independent.
Small and extra-small use a 6-pixel row gap, medium 8, and large 12; the default
column gap is three times that. Positive gap overrides and label text sizes are
supported. Field alignment controls the horizontal label/control alignment.

`column_span` defaults to one. `column_start` and `column_end` use one-based CSS
grid lines; negative lines count backwards from the end, so `-1` is the final
line. Zero means automatic placement. Explicit start/end determine the span.
Fields flow in descriptor order without overlapping: when a requested start is
behind the placement cursor or the span cannot fit, a new row starts. Hidden
fields occupy no cells and invoke no callbacks. Set `no_label_indent` to omit the
label slot and horizontal description indentation. The footer spans the full
width below all fields and aligns its callback content to the trailing edge.

`cui_form_plan` supplies allocation-free placement and widths for custom renderers.
It validates all descriptors before changing output. Limits are 64 columns and
256 fields; invalid spans, lines, widths, strings, duplicate IDs, and insufficient
output capacity are reported. Columns are explicit; applications choose their
responsive column count. This is ordinary row/column composition over core Clay
layout, with no additional general-purpose layout tree.

`cui_base_form` submits passive group/field/label semantics without painting or a
theme implementation dependency. Set each field's `control` to the actual input
ID. `cui_form_associate_control` preserves its existing semantics while attaching
field parent, label, description, required, invalid, and read-only metadata.
Styled composition invokes it after the control callback. When rendering a custom
base form, call it after submitting each control. Error text replaces the
ordinary description when invalid, and styled forms use the danger token. With
the optional Linux provider, the associated semantic label is exposed through
[AT-SPI LabelledBy](NATIVE_ACCESSIBILITY.md#label-relationships).

For example, retain a `cui_edit` and `cui_input_state` in application state, and
provide a control callback that calls `cui_input_ex` at the supplied width. Pass
required, invalid, disabled, and read-only options to that control as appropriate.
Then supply `.control = input_id`, `.render_control = callback`, and `.user = state`
in the field. Arbitrary controls govern their own disabled behavior; passive form
metadata does not prevent a custom callback from changing application state.
Required fields show a themed asterisk. Supply an accessible label string even
when drawing a custom label callback. Attach submission to the footer's Button.

Tests cover validated placement and transactional failure, spans and negative
lines, conditional fields, four themes, both label orientations, shared row
geometry, full-width fields, dynamic descriptions, trailing footer, accessible
associations, and real Input edits/read-only/disabled events. The base test links
only core and form-base, with no styled or theme implementation.

## Reflow a form and share its typography

Use `.width = -1` to fit a Styled C Form to a definite, unclipped Column.
It plans its cells from the Column's current inner width, after padding. The
form and its callbacks are omitted when that width is zero. A 100% Column
inside a fixed Column can pass that width down. If the parent's width is
unresolved at submission, pass a positive width explicitly.
The standalone planner and passive Base form accept explicit widths and
retain the 480-pixel default for zero.

Pass the current container's inner width in logical pixels to
`cui_responsive_query` to choose a label layout. Include `cui/cui_responsive.h`
for the width helpers. Use `cui_responsive_fits` to place labels beside the controls
when both fit. The same IDs, editors, callbacks and validation state work in
both layouts.

```c
/* width is the current inner width. Keep fields and their editors across frames. */
const float label_width = 184;
cui_responsive layout = cui_responsive_query(width, NULL);
cui_begin_box(ui, form_scope, (cui_box){.width = width, .fixed_width = true});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 24,
    .style = {.family = serif_family}, /* Register this family with your host. */
    .line_height = 29,
});
cui_form(ui, form_id, &theme, fields, field_count,
    (cui_form_options){.width = -1, .label_width = label_width,
        .horizontal_labels = cui_responsive_fits(layout, label_width, 232, 12),
        .name = cui_string("Profile"), .render_footer = draw_save_button});
cui_end_box(ui);
```

The labels and required markers use 87.5% of the scoped base size. Help and
validation use 75%. A positive `label_text_size` overrides the label and marker
size. An explicit line height applies to all four roles, and zero uses natural
line spacing. The label wraps in its allotted width with room for the marker.
Help and validation wrap in the current control column and keep their entire
semantic description. Form keeps the theme's text, muted and danger colors.
Custom label and description callbacks draw their own content.

The gallery's **Larger type** option runs this immediate C rule. Retained C
can [reflow a Form in a responsive pane](#fit-a-retained-form-to-its-pane).

This provides the Form/Field composition contract, not a validation engine or a
claim of full framework parity. Existing Input/Editor limitations carry through
the application-supplied control, including incomplete multiline presentation,
IME, grapheme navigation, and native accessibility bridges.

## Fit a retained Form to its pane

Set the Form width to `-1` to use the current inner width of its Column or
its share in a definite Row. Labels start above the controls.
To put them beside controls whenever there's room, set a local breakpoint.
Choose an inline minimum wide enough for the label, gap, and usable control.
Configure growing inputs with `width = -1` so they use their own field lane.

```c
const cui_bridge_form_layout_v1 labels = {
    .struct_size = sizeof labels,
    .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
    .label_width = 152,
    .inline_min_width = 440,
};
cui_bridge_status status = cui_bridge_set_visual_size(app, form, -1, 0);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_form_configure_layout_v1(app, form, &labels);
```

The threshold uses the Form's resolved width, so a sidebar can change the
label layout without changing the window size. The same fields keep their
drafts, focus and accessible associations during reflow. Set
`cui_bridge_set_text_defaults_v2` on the enclosing Column to share font
styling and wrap built-in labels and help text. Pass `NULL` to the Form
layout setter to restore stacked labels at every width. An unresolved
allocation uses the Form's 480-pixel default.

Build the [notification preferences example](../bindings/bridge/examples/form_sizes.c)
and try both layouts. The delivery preview fills the space between the
form summary and the Save controls. Changing the digest, report count or
format updates the preview. The status Tag and Progress track remain below it
as the page narrows or the controls change size.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_form_sizes_example
./build/bridge_form_sizes_example
./build/bridge_form_sizes_example --narrow
```

Open it in a resizable native window using
`./build/bridge_form_sizes_example --native third_party/inter/Inter-Regular.otf`.

## Reserve Form height beside a growing viewport

Place a retained Form and a viewport in the same definite Column. The
viewport uses the remaining height after the Form's fields, wrapped labels
and descriptions, and gaps. Child order controls whether the Form sits
above or below the viewport. A growing Form uses the current Column width
at every resize. A fixed Form keeps its authored width.

```c
cui_bridge_set_gap(app, settings_column, 8);
cui_bridge_set_visual_size(app, form, -1, 0);
cui_bridge_set_visual_size(app, preview, -1, -1);
```

The height calculation supports measurable controls such as Input, InputGroup,
NumberInput, Button, Checkbox, Switch, Toggle, standalone Radio, Select,
Combobox, Menu, DropdownButton and Textarea. A popup uses the space above
or below its trigger without moving the following fields.
Checkbox, Switch, Toggle and Radio labels wrap at their field width, after the Form
allocates space for inline or stacked labels. A growing Textarea can also sit
inside a definite editing Row. A Form above the viewport reserves the edited
Textarea's height on the same frame. A Form below an already submitted
viewport measures committed text at the new width and requests another
frame if the edit changes that height. A field with custom or unmeasurable
content uses ordinary layout.

# InputGroup

For a search field with a leading magnifier, use one inline custom addon. Retain
the editor and `cui_input_group_state` in application state. The callback paints
only the icon; the group handles clicking the prefix to focus the editor:

```c
#include "cui/cui_form.h"
#include "cui/cui_icon.h"

static void search_prefix(cui_context *ui, const cui_theme *theme, void *user,
                          bool disabled, bool readonly, float width) {
    (void)user; (void)disabled; (void)readonly; (void)width;
    cui_icon_error error = cui_icon_named(ui, cui_id_from(ui, "search/icon"), theme,
        cui_string("search"), (cui_icon_options){.size = CUI_ICON_CUSTOM, .custom_size = 16});
    if (error != CUI_ICON_OK) { /* report the missing asset through your host */ }
}

void draw_search(cui_context *ui, const cui_theme *theme, cui_edit *query,
                 cui_input_group_state *state) {
    cui_input_group_addon prefix = {
        .id = cui_id_from(ui, "search/prefix"), .width = 24,
        .alignment = CUI_INPUT_GROUP_INLINE_START,
        .kind = CUI_INPUT_GROUP_CUSTOM, .render = search_prefix
    };
    cui_input_group(ui, cui_id_from(ui, "search/group"), cui_id_from(ui, "search/input"),
        theme, query, state, &prefix, 1, (cui_input_group_options){.width = 300,
            .name = {"Search mail", 11}, .placeholder = {"Search mail", 11}});
}
```

This uses the embedded `search` artwork and one shared input frame. The Form
headless test checks icon placement and prefix-click focus followed by typing.
Input's own options do not provide adornment slots; InputGroup owns that layout.

`cui_input_group` composes exactly one retained `cui_edit` with up to 64 borrowed
addons. `cui_input_group_state` retains input drag state, horizontal scroll, and
measured viewport bounds. Programmatic editor updates use the ordinary Edit API;
only actual user text changes set the returned `input.changed` flag.

Each addon has a distinct stable ID, position (`INLINE_START`, `INLINE_END`,
`BLOCK_START`, `BLOCK_END`), optional width, and text/button/custom kind. Addons on
the same side keep array order. Custom render callbacks receive the inherited
disabled/read-only policy. Buttons default to ghost presentation, with primary,
secondary, outline, and danger variants. Styled addon Buttons use the theme's
Button fills for hover and press, including while Space is held. Disabled and
loading actions keep their resting fill and cannot activate. Text affixes
stay passive. `activated_addon` returns the last activated built-in action in the
frame; the application performs its action. Custom interactive content owns its
callbacks and must respect the supplied disabled policy.

The group paints one shared theme frame; the input's own frame is transparent.
The field and addons share Input metrics: extra small 20px, small 24px, medium 32px and large 44px at the default 16px theme scale. The medium preset is the default. Theme scaling and an explicit group font size scale these dimensions together. Inline addons remain in the same row; block addons intentionally occupy rows above or below it. The gallery defaults to inline prefix/field/suffix/action and exposes block addons through its mode selector. Invalid edits
highlight the shared frame. Disabled input disables the group and built-in
buttons. Read-only preserves focus, selection/copy behavior, and addon actions.
Clicking an addon or empty group inset focuses the editor; clicking an action
keeps action focus. Root/child semantics retain input accessible name, hierarchy,
read-only/error state, and loading action status.

`cui_base_input_group` owns all input reduction and action behavior without theme
painting. Link core, base, edit, and form-base for this API. A custom renderer
supplies addon/root/input bounds and can retain its own input viewport rectangle.
The styled group uses Input's paint code and the same font for its shaped or
measured hit tests. It reduces the editor once. Its additional implementation link is
components/theme, already required by styled Input.

A retained C InputGroup can also mount in a Notification Body or Actions
slot. The card sets the available width. The editor and its Item actions keep
their ordinary event targets. [Edit a title in a Notification](NOTIFICATION_COMPOSITION.md#edit-a-title-in-retained-c)

### Fit a retained InputGroup to a pane

Set width to `-1` with `cui_bridge_set_visual_size` to use the current
inner width of a definite Column, such as a responsive pane. In a definite
Row, a growing group shares the width left by its siblings.

```c
/* draft_title is an InputGroup inside a definite-width Column. */
cui_bridge_set_visual_size(app, draft_title, -1, 0);
cui_bridge_set_step_status(app, reset_title, CUI_INPUT_GROUP_INLINE_END);
```

The field and inline actions stay in one row. Inferred action widths can
shrink when space is tight. The group uses 280 logical units if the
allocation is unresolved. A width of two logical units or less omits the
field and actions for that frame. The draft stays in the retained editor.
Width `0` restores the ordinary 280-unit default. A positive width keeps
the existing fixed-width behavior.

In a Column with a definite height, the group also reserves the current
editor row and one row for each occupied block-start or block-end
alignment. Several addons at the same block alignment share one row.
A filling viewport can use the height left after that reservation. Changes
to the group's size, scoped typography or addon alignment take effect on
the same step. [Workspace layout](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

The [Projects workspace](../bindings/bridge/examples/responsive_workspace.c)
shows a fill-width title field and a Reset action. Enter and addon activation
remain independent. See [Input Submit](INPUT_SUBMIT.md) to receive a copy of
the current value on Enter.

### Set cursors for the field and actions

In retained C, set the cursor on the group to affect its editable field.
Each addon Button is an Item and takes its own cursor. Call between steps.

```c
cui_bridge_set_control_cursor_v1(app, draft_title, CUI_BRIDGE_CURSOR_TEXT_V1);
cui_bridge_set_control_cursor_v1(app, reset_title, CUI_BRIDGE_CURSOR_POINTER_V1);
```

With immediate Styled C, use `cui_set_cursor(ui, input_id, CUI_CURSOR_TEXT)`
after drawing the group. Apply the same function to an addon's own ID.
[Shared cursor contract](INTERACTION.md#customize-a-control-cursor-in-c)

### Share typography across the field and addons

A Styled single-line group uses `cui_set_text_defaults_v2` on its containing
box. The field and built-in addon labels share the face, weight and line
height. The default Medium group takes the scoped font size. Explicit group
font size and other component sizes take precedence. The row grows with a
taller line. Inferred addon widths use the same font and contract on narrow
rows to leave room for the editor. Explicit addon widths must fit the row's
budget. Custom addon renderers can read the same box defaults.

Scoped foreground colors the enabled value and ordinary action labels.
Passive affixes, placeholders and primary or danger actions keep their
theme colors. Pointer hit testing, selection, masked text and the IME anchor
use the resolved font.

<!-- input-group-typography-example-begin -->
```c
#include <cui/cui_form.h>

cui_input_group_result draw_address(cui_context *ui, const cui_theme *theme,
                                    cui_id group, cui_id field, cui_id prefix,
                                    cui_id suffix, cui_id action, cui_edit *edit,
                                    cui_input_group_state *state, uint32_t family,
                                    float width) {
    const cui_input_group_addon addons[] = {
        {.id = prefix, .label = {"https://", 8}},
        {.id = suffix, .label = {".example.com", 12},
         .alignment = CUI_INPUT_GROUP_INLINE_END},
        {.id = action, .label = {"Open", 4},
         .alignment = CUI_INPUT_GROUP_INLINE_END, .kind = CUI_INPUT_GROUP_BUTTON,
         .variant = CUI_INPUT_GROUP_PRIMARY}
    };
    cui_begin_box(ui, 0, (cui_box){.width = -1});
    bool styled = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
        .font_size = 20, .line_height = 30,
        .style = {.family = family, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}
    });
    cui_input_group_result result = {.error = CUI_FORM_INVALID};
    if (styled)
        result = cui_input_group(ui, group, field, theme, edit, state, addons, 3,
                                 (cui_input_group_options){.width = width,
                                     .name = {"Workspace address", 17}});
    cui_end_box(ui);
    return result;
}
```
<!-- input-group-typography-example-end -->

Choose **Shared typography** in the gallery. Use the same font scope from
retained C through `cui_bridge_set_text_defaults_v2` on a Row or Column that
contains the Input Group. The language builders expose size and foreground.
[Retained typography](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)

The group inherits the currently implemented Input/Editor slice. Multiline
editors compose with block addons, but sophisticated Textarea row auto-growth,
multiline caret/selection presentation, tokens, password toggle, attachment paste
hooks, tooltips, and built-in dropdown/popover addon builders remain outside this
module. Applications can compose existing menu/popover controls in custom addons;
this does not establish full InputGroup/editor family parity.
