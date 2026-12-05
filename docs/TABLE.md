# Table and DataTable

The frozen GPUI Kit 0.7.1 Table is a stateless composition of sections, rows and
cells. DataTable adds a data delegate, scrolling, selection and column management.
This module provides both composition primitives and a retained data model, with
portable C11 public types and independent base behavior.

`cui_table_begin`, `cui_table_begin_row`, `cui_table_begin_cell` and
`cui_table_end` compose a themed table containing arbitrary caller content. Every
begin requires a matching end. These register passive table, row and cell roles;
callers can set semantic parent and descriptive details using core setters. Head-cell, header/body/footer section and caption helpers preserve that composition. Validated cell-span helpers sum explicit column widths; failed validation does not begin a box. Callers place captions after their sections and provide accessible head-cell names. There are no implicit data cell labels.

## Row and header colors

Set `custom_background` with a `cui_color` on each composable Table row.
For stripes, set it on every second body row using the row's position in
the displayed order. Supply readable foreground colors for the content
you draw. This example goes inside an active frame.

```c
void draw_files(cui_context *ui, const cui_theme *theme) {
    const float width = 240, height = 32;
    cui_table_begin(ui, cui_id_from(ui, "files-table"), theme, width);
    cui_table_begin_row_ex(ui, cui_id_from(ui, "files-header"), theme,
        (cui_table_row_options){.height = height, .header = true,
            .custom_background = true, .background = theme->accent});
    cui_table_begin_head_cell(ui, cui_id_from(ui, "files-name"), width, height,
                              CUI_TABLE_ALIGN_LEFT, cui_string("Name"));
    cui_text(ui, cui_string("Name"), theme->font_size, theme->accent_foreground);
    cui_table_end(ui);
    cui_table_end(ui);

    const char *files[] = {"Notes", "Roadmap"};
    for (size_t row = 0; row < sizeof(files) / sizeof(files[0]); ++row) {
        if (!cui_push_id(ui, files[row]))
            continue;
        cui_table_begin_row_ex(ui, cui_id_from(ui, "row"), theme,
            (cui_table_row_options){.height = height,
                .custom_background = row % 2 != 0, .background = theme->muted_background});
        cui_table_begin_cell(ui, cui_id_from(ui, "name"), width, height,
                             CUI_TABLE_ALIGN_LEFT);
        cui_label(ui, theme, cui_string(files[row]));
        cui_table_end(ui);
        cui_table_end(ui);
        cui_pop_id(ui);
    }
    cui_table_end(ui);
}
```

DataTable's `cui_table_options.striped` alternates unselected data cells by
model row position. It uses the theme's `surface` and `background`, with
`muted_background` as the alternate when those tokens are equal. Selected
cells use `primary` and `on_primary`. Scrolling preserves the stripe phase,
and selection follows the row key when the caller rebinds sorted records.
Try **Custom header** and **Alternating rows** in the Table gallery, or
**Alternating rows** in DataTable.

## Resolve a shared column grid

Use `cui_table_resolve_grid_v1` to get column widths and the Table's
layout width from the available width. A zero grow weight holds a track at
its minimum when space permits. The other tracks divide the remaining space
by weight, with any minimum-bound track held before the rest are sized.

```c
const cui_table_grid_column_v1 columns[] = {{80, 0}, {100, 1}, {60, 2}};
float widths[3], table_width;
if (!cui_table_resolve_grid_v1(viewport_width, columns, 3,
        CUI_TABLE_GRID_OVERFLOW_V1, widths, &table_width))
    return;
/* Submit the Table at table_width and use widths for every row. */
```

At 500 logical pixels this resolves to 80, 140 and 280. At 180, overflow
keeps the columns at 80, 100 and 60, and reports 240 as the Table width.
Use that width for the content of a horizontal scroll viewport. Choose
`CUI_TABLE_GRID_FIT_V1` to scale all minima down when they cannot fit. An
all-fixed grid can leave trailing space. Compute the grid once per chosen
width and reuse it for headers, ordinary cells and spans.

## Span adjacent columns

To span existing columns in an immediate Table, sum their resolved widths
with `cui_table_span_width` and pass the result and the one-based first column
index to `cui_table_begin_cell_spanning_v1`. Advance the next cell's index by
the span. This example draws a header across the first two columns.

```c
float wide;
if (cui_table_span_width(widths, column_count, 0, 2, &wide) &&
    cui_table_begin_cell_spanning_v1(ui, heading_id, theme,
        (cui_table_cell_options){.width = wide, .height = 32, .header = true,
            .name = cui_string("File details"), .parent = row_id,
            .row_index = 1, .column_index = 1}, 2)) {
    cui_label(ui, theme, cui_string("File details"));
    cui_table_end(ui);
}
```

Use the total logical column count on the Table even when a row has fewer
cells. The browser gallery's **Merged cells** option shows spans in a header
and a body row. The canvas accessibility mirror exposes each span as one cell.

## Style one cell

Use `cui_table_begin_cell_styled_v1` with the same cell options and column span.
Choose individual fields to override padding, fill, border and corners. Padding
and border order is left, right, top, bottom. Corners are top left, top right,
bottom left, bottom right. Colors for immediate cell contents remain under the
caller's control.

```c
const cui_table_cell_style_v1 paint = {
    .fields = CUI_TABLE_CELL_STYLE_PADDING_V1 | CUI_TABLE_CELL_STYLE_BACKGROUND_V1 |
              CUI_TABLE_CELL_STYLE_BORDER_V1 | CUI_TABLE_CELL_STYLE_CORNERS_V1,
    .padding = {12, 4, 2, 2},
    .background = theme->primary,
    .border_widths = {3, 0, 0, 0},
    .border = theme->focus,
    .corners = {0, 6, 0, 6},
};
if (cui_table_begin_cell_styled_v1(ui, cell_id, theme, cell, 1, &paint)) {
    cui_text(ui, cell.name, theme->font_size, theme->on_primary);
    cui_table_end(ui);
}
```

Present fields honor zero values, including transparent fills. On narrow cells,
positive assigned dimensions constrain the physical insets. Cell widths,
spans and semantics stay the same. Try **Cell styles** in the gallery.

## Style a retained Table in C

Create a `CUI_BRIDGE_TABLE` with an Item for each row and Item children for
its cells. The first row supplies column headings. Set the colors once on the
Table and choose the row scale with the common size setter.

```c
const cui_bridge_table_row_style_v1 rows = {
    .struct_size = sizeof rows,
    .schema_version = 1,
    .fields = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1 |
              CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1,
    .header_rgba = UINT32_C(0xdceaffff),
    .alternate_rgba = UINT32_C(0xf1f5fbff),
};
cui_bridge_status paint = cui_bridge_table_set_row_style_v1(app, table, &rows);
cui_bridge_status size = cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_LG);
```

Colors are copied as 0xRRGGBBAA. Each absent field inherits its normal paint.
Set the corresponding field with a zero-alpha color for a transparent
background. You can also set the regular body color. The second and every
subsequent even body row use the alternate in the current display order.
The background covers the full width, including when a row has fewer cells.
Choose fills that keep the theme's text readable.

Pass NULL to restore theme colors. The getter returns the copied override or
EMPTY for theme defaults. Size controls row height, cell insets and text
metrics. Inherit restores the 32-pixel row, four-pixel insets and theme text
size. Set the table width separately with `cui_bridge_set_visual_size`.
These settings leave the Table's passive semantics and event queue intact.
Use the separate DataTable for virtual data and interactive sorting.

### Group rows and add a caption

Create section Items with `cui_bridge_table_section_create_v1`. Add ordinary
row Items to a section and cell Items to each row. The Table displays Header
first, then Body groups in insertion order, then Footer. You can omit the
Header or Footer and create more than one Body group.

```c
cui_bridge_node header, body, footer, caption;
require(cui_bridge_table_section_create_v1(
    app, table, CUI_BRIDGE_TABLE_SECTION_HEADER_V1, "files-header", &header));
require(cui_bridge_table_section_create_v1(
    app, table, CUI_BRIDGE_TABLE_SECTION_BODY_V1, "files-body", &body));
require(cui_bridge_table_section_create_v1(
    app, table, CUI_BRIDGE_TABLE_SECTION_FOOTER_V1, "files-footer", &footer));
require(cui_bridge_table_caption_create_v1(app, table, "files-caption", &caption));
require(cui_bridge_set_text(app, caption, "Workspace files ready for review"));
```

All sections share the column grid. Header rows expose column headings.
Body stripes continue across groups. Footer rows expose ordinary cells and
count toward the table's row count. Use a full-width cell span to show a
summary. A caption is a text-only Item below the grid and the Table key
provides the accessible table name. Flat Tables can also have a caption.
Choose direct rows or explicit sections when creating a Table.

### Use a condensed face in a retained Table

Register the actual condensed font file under a family ID and set the text
defaults on the Row or Column containing the Table. The rest of the app
can continue using its own face. An SDL app can use the following helper
after creating the container.

```c
cui_bridge_status set_table_type(cui_bridge_app *app, cui_bridge_node scope,
                                 const char *condensed_font_path) {
    const uint32_t condensed = 17;
    cui_bridge_status status = cui_bridge_register_font_face_v1(
        app, condensed, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, condensed_font_path);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = condensed,
        .font_size = 14,
        .line_height = 20,
    };
    return cui_bridge_set_text_defaults_v2(app, scope, &type);
}
```

Built-in cells use the enclosing face, weight, italic, monospace, tracking
and line height. An inherited size applies when the Table size is
`CUI_BRIDGE_SIZE_INHERIT`. A named size keeps its font size and padding.
Rows can grow beyond their baseline height to fit one line and the default
insets. The grid keeps its column widths and clips content to its cells.
Custom cell insets and composed children still control their own layout.
The caption inherits the enclosing typography and uses its own line height.
The Table's text color rules still apply.

The runnable native typography example includes a release queue Table.
Pass the condensed font as the alternate face to try it in a window.
Immediate C Table cells submit their own text. Use scoped text in that
content and set the same defaults for the built-in caption.
[Build the example](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)

### Style a table, section, row or caption

In immediate C, pass a `cui_table_part_style_v1` to the checked
`cui_table_begin_styled_v1`, `cui_table_begin_section_styled_v1`,
`cui_table_begin_row_styled_v1` or `cui_table_caption_styled_v1`.
Set field flags to override the fill, physical border edges or individual
corner radii on the submitted box. A section fill is behind its child rows.
For a row that should reveal that fill, set `custom_background = true` with
a zero-alpha `background`. Set text colors when drawing your cells. The
caption draws in the supplied theme's muted color.

In retained C, call `cui_bridge_table_set_part_style_v1` on any static Table
part. This example styles the Footer group in the review queue.

```c
const cui_bridge_table_part_style_v1 footer_style = {
    .struct_size = sizeof footer_style,
    .schema_version = 1,
    .fields = CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1 |
              CUI_BRIDGE_TABLE_PART_STYLE_BORDER_V1 |
              CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1,
    .background_rgba = UINT32_C(0x18426aff),
    .border_rgba = UINT32_C(0x74b9eeff),
    .border_widths = {0, 0, 2, 0}, /* L, R, T, B */
    .text_rgba = UINT32_C(0xffffffff),
};
require(cui_bridge_table_set_part_style_v1(app, footer, &footer_style));
```

Groups paint their authored fill once, including translucent fills. The fill
backs rows with no authored row background. Header, body and stripe colors
from the table's row palette paint over it. An explicit row style takes
precedence over the palette. The root fill is visible wherever descendants
leave it exposed. Text color inherits from Table to section to row. A cell
can override the built-in label color. Composed cell content starts with the
row's color and can set its own text style. A caption can use a local color
and otherwise uses the Table's authored text color or the theme's muted color.

Part styling preserves the grid and accessible names. Padding is a cell
option. Pass NULL or zero flags to restore the part's defaults. Read back
an authored record with `cui_bridge_table_get_part_style_v1`. These dedicated
helpers are available in C.

### Set column widths and alignment

Set fixed widths for short values and give growing columns a minimum and a
positive share of the remaining space. Choose heading and body alignment
independently. This example gives extra width to the file name.

```c
const cui_bridge_table_column_style_v1 columns[] = {
    {.minimum = 144, .grow = 1},
    {.minimum = 120, .header_align = CUI_BRIDGE_TABLE_ALIGN_CENTER_V1,
                     .cell_align = CUI_BRIDGE_TABLE_ALIGN_CENTER_V1},
    {.minimum = 120, .header_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1,
                     .cell_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1},
};
cui_bridge_status status = cui_bridge_table_configure_columns_v1(
    app, table, columns, sizeof columns / sizeof columns[0], sizeof columns[0]);
```

Pass up to 64 copied styles in displayed order. Widths use logical pixels.
A column with zero grow holds its minimum while the minima fit. If they
exceed the table's width, all minima shrink in proportion. Unspecified
columns grow equally from one pixel and align left. Unused trailing space
keeps the row background without creating a cell.

Styles outside the current column count apply when those columns are added.
Use `cui_bridge_table_get_column_style_v1` to copy an authored style by
zero-based index. Pass NULL and zero count with the same element size to
restore equal widths. These APIs are synchronous on the owner thread between
steps and emit no events. The dedicated column and palette helpers are
available in C.

For the same proportional behavior in retained C, pass those column
descriptors to `cui_bridge_table_configure_grid_v1` and choose
`CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1` or
`CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1`. Read the authored policy
with `cui_bridge_table_get_grid_policy_v1`. The original column setter still
reserves all minima before distributing extra width. Overflow bases the
actual Table width on the minima and the authored visual width. To keep that
overflow contained, put the Table inside a [horizontal Scrollable](SCROLL.md#choose-scroll-axes-in-retained-c).
Use the resolved Table width as the explicit content extent and update it
when the columns change. Proportional modes treat an authored width below
one logical pixel as one.

For retained C, pass the cell Item to
`cui_bridge_table_set_cell_span_v1(app, cell, 2)`. Its width and first column
follow the row automatically. Alignment comes from the first covered column.
The widest row determines the logical grid, which holds up to 64 columns.
Set the span back to one before adding a cell that would exceed the limit.
`cui_bridge_table_get_cell_span_v1` reads the authored value or one for an
ordinary cell. The setter applies to headings and body cells and emits no events.

Use `cui_bridge_table_set_cell_style_v1` on that same Item for copied style.
Initialize the record with `.struct_size = sizeof style` and
`.schema_version = 1`. Use `CUI_BRIDGE_TABLE_CELL_STYLE_TEXT_V1` with
`text_rgba` for the built-in label color. Colors are 0xRRGGBBAA. The getter
copies the authored record or returns EMPTY. Pass NULL to reset. The C review
queue styles its full-width summary cell this way.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_table_summary_example
./build/bridge_table_summary_example
./build/bridge_table_summary_example --native third_party/inter/Inter-Regular.otf
```

The first run checks geometry and both review actions headlessly. The native
command opens a review queue with mixed column widths, a custom header,
alternating rows and a caption. Its Footer has a styled summary cell that
spans the full width and contains a Badge, a Label and a live Review files
DropdownButton.
[C review queue](../bindings/bridge/examples/table_summary.c) · [Native starter prerequisites](NATIVE_APP_STARTER.md#prerequisites)

### Fit a retained Table to a responsive pane

Give the Table a width of `-1` to follow a definite-width Column or share a
definite Row with other content. The Table takes its allocated width
and recalculates the grid in the same frame that the pane resizes or stacks.
Use a growing column track to absorb extra
space. Proportional Fit shrinks column minima together when space runs low.
Beside a growing sibling, a fixed Table reserves its resolved grid width.
Proportional Overflow can make that width larger than the value passed to
`cui_bridge_set_visual_size`.

```c
const cui_bridge_table_column_style_v1 columns[] = {
    {.minimum = 140, .grow = 1}, {.minimum = 96},
};
cui_bridge_status status = cui_bridge_set_visual_size(app, table, -1, 0);
if (status == CUI_BRIDGE_OK)
    status = cui_bridge_table_configure_grid_v1(
        app, table, columns, 2, sizeof columns[0],
        CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1);
```

A definite inner width of zero omits the Table for that frame. If the
parent's sizing still depends on its children, the Table uses its default
480 logical pixels. Positive widths fix the requested size. Proportional
Overflow can extend past the resolved pane width to preserve column minima.
The [retained workspace example](RESPONSIVE_LAYOUT.md#set-padding-and-alignment-in-retained-c)
puts a fitted Table beside project details in a shared Row.

### Compose a heading or body cell

Call `cui_bridge_table_cell_content_create_v1` on a retained cell Item.
The handle it returns is a Row owned by that Item. Set the Item's text to
the accessible summary and add visible content to the Row.

```c
cui_bridge_node content, badge, label;
require(cui_bridge_set_text(app, cell, "1 of 3 files approved"));
require(cui_bridge_table_cell_content_create_v1(app, cell, "review-summary", &content));
require(cui_bridge_set_gap(app, content, 8));
require(cui_bridge_node_create(app, content, CUI_BRIDGE_BADGE, "review-badge", &badge));
require(cui_bridge_set_text(app, badge, "Review"));
require(cui_bridge_node_create(app, content, CUI_BRIDGE_LABEL, "review-text", &label));
require(cui_bridge_set_text(app, label, "1 of 3 files approved"));
```

Use Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon or Image children.
Compose within the cell's padding and first column's alignment. The cell
clips content to its bounds and uses its existing design size for height.
Style a composed Row or Column through `cui_bridge_set_text_defaults_v2`. The Item's
cell text color override still styles the built-in label.

Each cell accepts one content Row. A slot with children replaces the
built-in label visually. Removing the children or the Row restores it.
Deleting the cell also deletes that subtree. Content is passive and the
cell supplies its accessible name. Use the owner thread between steps.
The complete [review queue](../bindings/bridge/examples/table_summary.c)
includes a `require` helper that checks each bridge status.

### Put live controls in a cell

Use `cui_bridge_table_cell_live_content_create_v1` on a heading or body
cell Item. Add an ordinary control to the returned Row and use that
control's standard event and value APIs.

```c
cui_bridge_node content, review;
require(cui_bridge_set_text(app, cell, "1 of 3 files approved"));
require(cui_bridge_table_cell_live_content_create_v1(app, cell, "review-content", &content));
require(cui_bridge_node_create(app, content, CUI_BRIDGE_BUTTON, "review", &review));
require(cui_bridge_set_text(app, review, "Review files"));
require(cui_bridge_set_design_size(app, review, CUI_BRIDGE_SIZE_XS));
```

After each step, poll the Button's activation by its own handle. The
WASM Table preview shows this composition in immediate C.

The live slot accepts the display kinds listed above plus Button, Checkbox,
Switch, Toggle, Slider, Input, NumberInput, Rating, Select, Combobox, Menu,
DropdownButton, DatePicker, DateTimePicker and palette ColorPicker. The slot
or its nested Rows and Columns lay out
controls within the cell's padding and alignment.
An Item supplies the cell name and any visible controls have their own
names and focus stops. A control fully clipped by the cell leaves the
completed focus and accessibility snapshot. Queued input uses the previous
painted geometry, following the normal frame contract. Each cell accepts
one live or passive slot. These helpers are available in C. Nested viewports
are outside the retained cell contract.

### Put a choice menu in a retained Table cell

Create Items directly under Select, Combobox, Menu or DropdownButton.
Each trigger fits the available cell width. Its popup opens in the host,
so an option can be picked beyond the cell or its enclosing scroll panel.
Escape returns focus to the trigger and an outside press can still activate
the control it hits. Disabling, removing or fully clipping the anchor
retires the popup. A queued selection or command is discarded when an
enclosing Scrollable moves or the cell changes size in that step. After
layout settles, the control can reopen with its existing value.

For a DropdownButton, poll the primary Click and opt into
`CUI_BRIDGE_VALUE_MENU_COMMAND_V1` to receive the caret menu's typed Item
command. Both records identify the DropdownButton. The table keeps its
accessible cell name and grid position, and introduces no table selection.
The [runnable review queue](../bindings/bridge/examples/table_summary.c)
sets the caption to **Review queued** after a primary Click or **Draft
approved** after a menu command. The headless invocation exercises both.

### Put a date, time or color picker in a retained Table cell

Create DatePicker, DateTimePicker or ColorPicker under the same live cell
Row. The calendar or palette opens outside the cell's clip. Choose the
Table's row size and the picker's design size to fit the controls. When
using Clear, set the trigger width with `cui_bridge_set_visual_size` and
leave room beside it. ColorPicker starts with the compact theme palette.
Use `cui_bridge_color_picker_set_popup_v1` to copy a custom set of RGBA
swatches. Pass NULL to restore the theme palette.

Poll DATE, DATE_RANGE, DATE_TIME or COLOR_RGBA as for a standalone picker.
Opt into DATE_PICKER_POPUP or COLOR_PICKER_POPUP to observe the respective
popup events. A cell size change or movement of its enclosing Scrollable
retires the open popup silently and discards stale input. The committed
value remains. See the [appointment source](../bindings/bridge/examples/date_time_appointment.c).
The example changes an appointment's minute and copies the typed value to a
summary label. Run it headless with:

```sh
cmake --build build --target bridge_date_time_appointment_example
./build/bridge_date_time_appointment_example --table
```

## Virtual DataTable

`cui_table_column_default(key, label)` supplies a 100-pixel, resizable, movable column with a 20-pixel minimum and optional sorting disabled. `cui_table_options_default()` enables border and scrollbars with row selection and no stripes, matching the supported reference defaults. Zero initialization remains available for applications choosing their own configuration. Widths remain bounded by CUI's 65,536-pixel safety limit.

Create `cui_table_model` with a bounded row capacity, then bind borrowed rows and
mutable columns. Rows and columns need nonzero unique keys within each dimension.
Binding rejects invalid labels, duplicate keys, excessive counts, invalid widths
and invalid width limits transactionally. Maximum capacity is one million rows
and 128 columns. The model allocates two row-key hash banks once at creation;
rendering, navigation, resize and movement do not allocate. Caller metadata stays
valid until a successful bind. Rebind after changing row ordering or keys; the
caller implements sorting/filtering and may keep selection keyed through both.
Columns may be mutated through resize and move functions between frames. Columns marked fixed_left must form a contiguous prefix. Their header and cells remain fixed horizontally, with separate clip scopes preventing scrolling cells from receiving input beneath pinned cells. Column movement cannot cross the pinned boundary. Keep the total pinned width below the viewport width to leave space for scrolling columns. The column viewport describes the scrolling suffix; fixed columns are available through dedicated count/width accessors. The retained bridge and language builders can pin a leading prefix in display order. [Retained pinning guide](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c)

`cui_table_state` is caller controlled: selected row/column, keyboard cursor, sort
column/direction, horizontal/vertical scroll and transient resize gesture. Row,
column and cell selection use the same state; zero keys mean no selection. The
reducer returns change flags and activated keys. Sort activation cycles default,
ascending and descending; a newly activated column starts ascending. Sorting is
requested by the result, without rearranging caller data automatically. On `sort_changed`, sort your application records, reorder the borrowed row array, then call `cui_table_bind` and invalidate the UI. Resolve cell labels from the newly ordered row keys, rather than from the original position. The gallery demonstrates ascending/descending/default ordering for Name and numeric Size, with stable key order for equal Status values.

The pure base API separates input reduction from semantic submission. A custom
renderer can call `cui_table_reduce`, submit the root outside clip scopes, submit
headers inside their pane clips, and submit body semantics inside its translated
body clip. Per-column/row/cell submission helpers support distinct pinned and scrolling clip scopes. Lay out the public stable header, resize, row and cell IDs. The
`cui_base_data_table` convenience registers all semantics without drawing; it
links only core and table base. `cui_data_table` performs that separation and
paints the fixed header and virtual rows using theme tokens. Sortable headers show SVG indicators for unsorted/ascending/descending states, with centered labels and a pointer cursor. The icons use the theme icon loader, so applications can replace their SVGs. A label callback
supplies borrowed accessible cell names. An optional render callback runs inside
each clipped cell and can draw arbitrary content; the application must govern
interactive children and disabled behavior consistently.

Up/Down skip disabled rows, Left/Right skip disabled columns, and Home/End move to
the first/last enabled row in row mode, or the first/last enabled column in the current row in cell/column mode. Escape clears controlled selection and range anchors while retaining the keyboard cursor; disabled/loading tables ignore it. PageUp/PageDown move a viewport of physical rows and skip disabled destinations. Navigation does not wrap unless requested. Multiple
events in one frame operate in queue order. Roving cell Tab focus follows the
cursor; the header cursor is a separate Tab stop, with Left/Right/Home/End navigation skipping disabled columns. Headers support Enter or pointer
sort activation, and Ctrl+Left/Right moves movable columns without crossing an
immovable column. Primary pointer dragging past four pixels reorders at header midpoints on drop; it respects pinned regions and immovable columns, suppresses sort activation, and cancels on Escape/cancel or release outside the header. Resize grips accept pointer dragging and Left/Right in eight
pixel increments. Secondary clicks return a contextual row/column request without changing selection; the application composes and controls the menu. Widths clamp to configured bounds; secondary button gestures
do not resize. Manual selection moves the cursor without changing selection.
Disabled state prevents reducer mutation.

Assistive technology can focus an enabled mounted header or cell to reveal it
without changing selection. It can activate a cell, a row header, a sortable
column header or a column header eligible for column selection. DataTable uses
the requested stable ID and preserves focus on an existing target. Applications
still own the row order. [Targeted actions and callback order](TABLE_EVENTS.md#targeted-accessibility-actions)
The Linux adapter announces the active heading and direction when the published
sort changes. [Native sort announcements](NATIVE_ACCESSIBILITY.md#datatable-sort-announcements)

Enabled movable column headers opt into touch drag priority: a primary touch
starting on the header reorders rather than handing off to ancestor scrolling.
Nonmovable headers and body content retain pan behavior. Touch drop admission
uses that UP event's coordinates and the prior clipped/modal-eligible semantic
region, so a later mouse sample in the same batch cannot change its result.
Mouse routing and callback timing remain unchanged. See [indexed pointer-region
admission](EVENT_HOVER.md) for the Core query contract and occlusion rules.

The body uses fixed row heights, fractional scroll offsets, bounded row and column overscan and
real ancestor clipping. The header remains fixed vertically and shares horizontal
scroll with the body. Width-aware horizontal column virtualization includes partial edge columns. An optional pinned row-number header selects whole rows and navigates enabled rows. Its result requests ROW selection mode; the caller applies that request to the controlled options. Row headers continue working when all data columns are disabled. Result fields report actual visible row/column windows (without overscan), changes to those windows, and an opt-in load-more request near the end. Load requests fire once per threshold entry or changed row count; applications append rows and rebind. They are suppressed while disabled. Both grid and body expose scroll extents for core wheel routing and boundary bubbling. Wheel scrolling can move the cursor offscreen without
forcing it back into view; keyboard navigation reveals the cursor again. Grid,
row, column-header and grid-cell semantics include hierarchy, selection, row and
column indices, and total grid counts. Indices are one based data indices and
exclude the header. IDs are stable keyed hashes; applications must avoid hash/ID
collisions with other controls as required by the core.

DataTable uses the same default as Scrollable: one ordinary wheel tick moves
48 logical pixels. Touch panning and host events with `scroll_precise = true`
move by their supplied logical pixel deltas, including fractional values.
Hosts that supplied pixel deltas to DataTable before this fix should set
`scroll_precise`. Wheel events over headers can scroll horizontally. The body
can scroll on both axes. DataTable consumes a delta that moves either axis and
offers later refused deltas at the edge to a scrollable ancestor.

Keep a model bound across frames and rebind when the dataset changes. The
private-X11 inbox check shows how a custom cell can use `cui_hovered` with a
stable row ID, while composition stays within the virtual viewport. See the
[reproducible workload and timings](PERFORMANCE.md#native-datatable-inbox).

### Fit a retained DataTable to a responsive pane

Set the viewport width to `-1`. A definite-width retained Column supplies its
inner width. A definite Row can allocate the room beside a sibling such as a
summary Column. The DataTable uses its share in the same frame, including when
navigation stacks above it. Column widths stay fixed to their current values.
Excess columns scroll horizontally and any pinned prefix stays at the start
of the viewport.

To fill the space between a toolbar and a status bar, create both as Rows
in the same definite Column as the table. Use `-1` on both axes for the
table. The height allocation includes the headings and any summary footer.

```c
cui_bridge_set_visual_size(app, toolbar, -1, 40);
cui_bridge_set_visual_size(app, table, -1, -1);
cui_bridge_set_visual_size(app, statusbar, -1, 30);
```

In a definite Row, the growing table takes its parent's inner height. In a
definite Column, it shares the space left after insets, gaps and measurable
fixed siblings. A positive height such as `192` sizes the scrolling body.
The headings and summary add to that height. Zero or an unresolved fill
uses a 240-pixel body.

For an inbox with a reply composer, mount the DataTable before an
[auto-growing Textarea](TEXTAREA.md#reflow-a-retained-textarea) in the same
definite Column. Make the DataTable the only height-filling child. As the
composer gains or loses rows, the table updates its visible body, scrollbar
range and load requests in that frame. The heading rows and summary stay
outside the scrolling body. A table with an enabled vertical scrollbar and
rows reserves a narrow gutter even while all rows fit, so the columns stay
the same width as the scrollbar appears or disappears. An explicitly
hidden scrollbar leaves the width available to the columns.

For an inbox with a reading pane, put a filling Row before the composer
and make the table and a TextView children of that Row. The table can keep
its default 480-pixel width while the TextView takes the rest. Both use the
height available on the edit frame.

```c
cui_bridge_set_visual_size(app, inbox, -1, -1);    /* Row */
cui_bridge_set_visual_size(app, threads, 0, -1);   /* DataTable */
cui_bridge_set_visual_size(app, reading, -1, -1);  /* TextView */
```

Use a [stacking pane group](RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit)
if the window can become too narrow for the default-width table.

Keyed selection stays applied. Existing offsets are clamped to the new
scroll limits. A keyed refresh reuses the most recently laid-out viewport
when it restores the visible row. A definite zero width or an allocation
with less than one logical pixel for the scrolling body omits the grid and
ends active drags. The next visible frame restores the grid with its held
selection and offsets, within the current scroll limits. A parent that has
yet to resolve its width uses the 480-pixel default.

The [Indexed inbox](../bindings/bridge/examples/data_table_window.c) fills
both axes and fetches the visible rows as the window changes height. The
[C inbox](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c) uses
width fill with `--pin` to keep Subject visible on horizontal resize.
This layout is currently documented for retained C. Immediate C sets its
viewport explicitly, and higher-level language builders have separate size
validation.

### Share typography with a DataTable

Set typography on the surrounding Row or Column. Built-in DataTable text
uses the scoped size, face, weight, tracking and line height. Table colors
still signal selection, disabled rows and loading. The labels are clipped
to their cells.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_inbox(cui_bridge_app *app, cui_bridge_node inbox_pane,
                               uint32_t condensed_family) {
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 18,
        .line_height = 28,
        .family = condensed_family,
        .weight = CUI_BRIDGE_FONT_WEIGHT_MEDIUM,
    };
    return cui_bridge_set_text_defaults_v2(app, inbox_pane, &type);
}
```

Pass a family registered for that weight on your native app, or pass `0`
for the default family. Attach the DataTable under `inbox_pane`. With an
active typography scope, retained body rows, headers and the automatic
summary grow to fit the line and cell insets. The default minimum is 32
logical pixels. An explicitly sized body and summary keep their heights.
A growing table uses the remaining allocation for its body. While type
changes, the top visible logical row remains anchored within the new scroll
limits. A later keyed refresh uses the updated row height.

For immediate Styled C, set `cui_set_text_defaults_v2` on a containing box.
Keep choosing the dimensions in `cui_table_options` and
`cui_data_table_parts_v1`. Custom paint callbacks continue to supply their
own text. The C examples use the same
[registered face and scope](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)
API.

### Set the retained DataTable row size

Apply the shared size scale with `cui_bridge_set_design_size`. The
[Indexed inbox example](../bindings/bridge/examples/data_table_window.c)
uses `CUI_BRIDGE_SIZE_SM` to fit more messages in its viewport.

```c
cui_bridge_status status = cui_bridge_set_design_size(app, inbox, CUI_BRIDGE_SIZE_SM);
```

The token sets the minimum height of body rows and headings, including
numbered and grouped headings, and the default size of built-in text. An
explicit scoped font size takes precedence. Large line heights or authored
column insets can increase the row height. An automatic summary row uses
the resolved height. An explicitly sized summary and a fixed body viewport
keep their dimensions. Controls mounted in cells use their own sizes,
subject to the available cell space.

Switch sizes between steps. Selection and sort state survive. The top
logical row stays anchored within the new scroll limits, including when a
sparse table has yet to load it. The table can request a new visible range
from its source as the number of visible rows changes. Use
`CUI_BRIDGE_SIZE_INHERIT` to restore the usual geometry and label sizing.

Immediate C callers supply `row_height` and `header_height` in
`cui_table_options` and may resolve token metrics with `cui_design_measure`.
The retained C example and headless tests exercise the shared setter.

### Show a bounded window of remote rows

Use `cui_table_bind_window_v1` when you know the size of an ordered result
set and can fetch ranges by position. The model's capacity bounds resident
descriptors and key lookup. Its logical count, up to 100,000 rows, controls
scrolling and the accessible grid size.

The following immediate C example allocates room for 128 rows. It can show
results around position 50,000 as soon as the application delivers that
window. The row label supplies the default paint and accessible name for
the single column.

```c
#include <cui/cui_table.h>

typedef struct {
    cui_table_model *model;
    cui_table_column column;
    cui_table_state state;
} remote_inbox;

bool remote_inbox_init(remote_inbox *inbox) {
    *inbox = (remote_inbox){.model = cui_table_create(128),
                           .column = {.key = 1, .label = {"Subject", 7}, .width = 280},
                           .state = {.scroll_y = 50000 * 32.0f}};
    return inbox->model != NULL;
}

cui_table_error remote_inbox_apply(remote_inbox *inbox, cui_context *ui,
                                   const cui_table_row *rows, size_t count) {
    const cui_table_row_window_v1 data = {
        .rows = rows, .logical_count = 100000, .first = 50000, .count = count};
    cui_table_error result = cui_table_bind_window_v1(inbox->model, data, &inbox->column, 1);
    if (result == CUI_TABLE_OK)
        cui_invalidate(ui);
    return result;
}

cui_table_result remote_inbox_submit(remote_inbox *inbox, cui_context *ui,
                                     const cui_theme *theme) {
    cui_table_options options = cui_table_options_default();
    options.width = 320;
    options.height = 256;
    options.row_height = 32;
    options.accessible_name = cui_string("Remote inbox");
    return cui_data_table(ui, cui_id_from(ui, "remote-inbox"), theme, inbox->model,
                          &inbox->state, options, NULL, NULL, NULL);
}
```

In an app, pass the response's logical count and starting position to the
binder. Initially bind an empty window if the total is known. After each
submission, check the half-open `result.rows.begin` and `result.rows.end`
against the loaded range. Schedule missing ranges in the host, then apply
the response between frames. Keep row and column arrays and strings alive
until the next successful bind or destruction, and through their last draw
list use. Call `cui_table_destroy` to release the model. Rebinding keeps the
caller's scroll offset; a shorter result clamps during the next step.

Represent a missing item within the window with a zeroed `cui_table_row`.
Unloaded positions occupy the same vertical space as data rows and have no
interactive or accessible row targets. Labels and render callbacks receive
zero-based logical positions for loaded rows. Loaded rows keep their real
keys, and applied selection survives eviction. A Shift selection spanning
a hole or an evicted anchor leaves the applied selection intact. Near-end append
`load_more` is for dense binds. A keyed row anchor requires a loaded row;
retain the numeric scroll offset when the top position is unloaded.

#### Reach unloaded rows from the keyboard

Open **Indexed inbox** in the DataTable gallery. It simulates loading 16
rows at a time from 100,000 positions. Use **Jump to row 75,001** or focus a
loaded row and press Home or End. The gallery includes a copyable C excerpt
for binding the response and prioritizing the pending focus index.

From a body cell or row-number heading, plain Up, Down, PageUp and
PageDown seek across holes and window edges. Home and End jump to the
logical ends in Row mode and from a row-number heading. Cell and Column
modes keep horizontal Home and End. A movement
to an unloaded index scrolls it into view and leaves focus on the actual
grid. Read `cui_table_window_focus_index_v1` after submission and prioritize
that exact position when you fetch. The viewport's first visible row may
be earlier, particularly at the end of the result set.

Delivery transfers focus to the real cell or row-number heading on the
next submission. Existing selection stays applied and Enter or Space
pressed during the wait does not activate the arriving row. A new Enter
or Space uses the ordinary activation and event records. Navigation that
reaches a row already present uses ordinary selection policy. Escape
cancels the pending destination. Focus leaving the grid, a disabled
target, scrolling away, or changing the logical count can also cancel it.
For a new source with the same count, call
`cui_table_cancel_window_focus_v1` before rebinding.

Retained C has a [copied window and request API](BRIDGE_COMPONENTS.md#load-a-retained-datatable-row-window).
Language builders continue to use the dense snapshot and page-append APIs.

### Set padding on one DataTable column

After binding the model, set physical content insets on a column key. The
**Composed** DataTable gallery uses this on the Name column. The same override
applies to its leaf heading, body cells and custom header/cell renderers.

```c
#include <cui/cui_table.h>

bool style_name_column(cui_table_model *model, cui_id name_column) {
    const cui_border_edges padding = {.left = 16, .right = 8, .top = 2, .bottom = 6};
    return cui_table_set_column_padding(model, name_column, &padding);
}
```

Set padding between submissions and check the return value. The model copies the
edges and preserves them by key through moves and successful rebinds. A removed
key loses its override. Each edge accepts finite values from 0 to 4096 logical
pixels. An all-zero record makes the content flush. Pass NULL to restore the
default four-pixel inset. Query an override by current display index with
`cui_table_get_column_padding`.

The presenter fits larger insets within the resolved cell or heading. It reserves
space for the heading's sort indicator and resize grip where the column can fit
them. Padding leaves the row height, column width, hit box and virtual scroll
extent intact. Column groups, row headings and trailing cells have separate
layout. Retained C offers the same insets by source column. Language builder
wrappers remain open. [Retained C padding](BRIDGE_COMPONENTS.md#set-padding-on-a-retained-datatable-column)

### Compose a keyed DataTable body cell

Immediate C composes a visible cell using the `cui_table_cell_fn` supplied
to `cui_data_table`. Retained C supports a passive slot or a live Button,
Checkbox, Switch or Toggle at a keyed body address. The child keeps its own
focus and notifications through sorting and display-column reorder.
See the [retained inbox and Boolean controls](BRIDGE_COMPONENTS.md#put-a-boolean-control-in-a-keyed-datatable-cell).
Use the [keyed NumberInput factory](BRIDGE_COMPONENTS.md#edit-a-number-in-a-keyed-datatable-cell)
for a fitted editor with step buttons and ordinary scalar Change notices.
Its draft follows the stable address and it suspends if the whole editor
cannot fit in the visible pane.
Use a live Row to combine several controls. [Menu and DropdownButton](BRIDGE_COMPONENTS.md#put-a-command-menu-in-a-keyed-datatable-cell)
dispatch commands for that keyed address and close when scrolling or sorting
moves the cell.

### Keep the visible row during a live update

Capture the first visible row before mutating or replacing the current borrowed
rows. After a successful bind, restore the scroll position before the next
submission. Use the corresponding table options at each step so both helpers
account for the body viewport and any scrollbar gutters.
If the styled table inherits scrollbar settings from its theme, set
`options.scrollbar_style` to that style before calculating offsets, and set
`options.scrollbars` when the effective style shows or auto-hides the bars.

```c
/* Between frames. next_rows and columns stay live while bound. */
cui_table_row_anchor anchor =
    cui_table_capture_row_anchor(model, state.scroll_y, options);
if (cui_table_bind(model, next_rows, next_count, columns, column_count) == CUI_TABLE_OK) {
    state.scroll_y = cui_table_restore_row_anchor(model, anchor, options);
}
```

The offset follows the same key and preserves the scrolled distance within its
row. If the key disappeared, restoration uses the former index, or the final
row when the list is now shorter. If the row is shorter than the saved offset,
it aligns to the row's top. The viewport can clamp at either edge. An empty
model or a zero-key anchor restores to the top.

These C helpers only calculate offsets and allocate nothing. Selection and the
keyboard cursor still follow their existing keyed contracts. Bind and scroll
policy remain application-controlled, so a deliberate change such as sorting can
choose a new scroll position. Supply valid replacement arrays to avoid changing
the current borrowed rows on a failed bind.

Choose **Live updates** in the DataTable gallery and scroll partway down.
**Receive a file** schedules one update two seconds later, giving you time to
focus a cell before the file arrives. The gallery prepends the file by default
and respects any active sort. The selected cell and visible row stay in place
while the model rebinds. Changing examples or disabling the preview cancels
the pending update. The example demonstrates the UI-thread rebind step using a
local timer.

Retained C bridge consumers can use the [keyed DataTable setter](BRIDGE_COMPONENTS.md#replace-datatable-rows-without-losing-the-viewport) to copy a bounded matrix and preserve the viewport on replacement. Use the [opt-in C setter](BRIDGE_COMPONENTS.md#retain-more-than-32-datatable-rows-in-c) for up to 10,000 rows per table within the app's storage budget.

### Request another page

Choose **Paged inbox** in the gallery. Start with 16 files and scroll near the
bottom to load the next 16. The preview keeps the loaded rows interactive and
shows progress below the table. It stops at 48 files. A local timer simulates
arrival, so the example works offline. Switching stories or disabling the
preview cancels a pending page.

Set `options.load_more` while the data source has more rows, with
`load_more_threshold` set to the count of rows remaining after the visible
window. Start the request from `result.load_more` or the typed C `on_load_more`
callback in `cui_data_table_events_v2`. The gallery uses the callback. Keep a
separate in-flight flag because the table can signal again after leaving and
re-entering the threshold. Reserve `options.loading` for a view that replaces
its rows with a loading placeholder. For incremental loads, draw the busy
status alongside the existing table. [C example](TABLE_EVENTS.md#observe-visible-ranges-and-paging-requests)

On the UI thread, check that the response belongs to the current dataset and
request before applying it. Capture and restore the row anchor around a
successful bind of the complete updated view, with the effective scrollbar
options. Keep the bound snapshot alive until it is replaced. Clear the in-flight
flag after completion or cancellation. To rearm after cancellation, submit with
`load_more` off while disabled, as the gallery does. With a failed bind the
gallery keeps its old rows and lets the user leave and re-enter the threshold
to retry. The copyable C example shows the request and completion steps.

Retained C, Python, JavaScript, TypeScript, Go and Rust applications can configure the
threshold and poll one copied near-end snapshot after a successful step. The
examples exercise final-page delivery. The C, Python, JavaScript, Go and Rust
examples also demonstrate logical cancellation and rejection of a late response.
[C paging](BRIDGE_COMPONENTS.md#load-another-datatable-page) ·
[Python paging](BINDING_BUILDERS.md#page-a-python-datatable) ·
[JavaScript and TypeScript paging](BINDING_BUILDERS.md#page-a-javascript-or-typescript-datatable) ·
[Go paging](GO_BUILDERS.md#page-a-go-datatable) ·
[Rust paging](RUST_BUILDERS.md#page-a-rust-datatable)

Custom leaf-header, group-header, row-header, whole-row and trailing-column render hooks use option userdata. Group headers accept up to sixteen levels of bounded spans. Every level must cover all data columns exactly, and no group may cross the fixed-column boundary; `cui_table_group_headers_valid` lets applications validate a configuration before rendering. Group cells expose column-header semantics at their first column; the callback receives the complete span. Whole-row callbacks run only for virtualized rows and can add row-level decoration or content before the cells. The optional trailing column uses a caller-selected width (12 logical pixels by default) and participates in horizontal scroll extent; its callback runs for each header level, the leaf header and visible rows. Loading replaces body rows with a busy status and suppresses input/load requests; empty and loading placeholders have optional render hooks and accessible default labels.

Set `scrollbars` to reserve scrollbar gutters only when an axis overflows. `bar_thickness` controls their logical thickness. The drawing-free reducer delegates keyboard, track and thumb behavior to the reusable Scroll base primitive, while the styled table paints the same scrollbar state. The grid and scrollbar semantics share the table as their scroll owner. Applications that build a custom renderer can use `cui_table_scroll_layout` to obtain the reduced viewport and scroll maxima.

Retained C and all five language builders can mount passive cell and column
heading content at stable addresses. Use the matrix for the accessible names and the slots for
custom paint. [Compose retained DataTable cells and headings](BRIDGE_COMPONENTS.md#compose-retained-datatable-cells-and-headings-in-c)

Tests cover four-theme static sections/spans/caption geometry, multi-level group geometry and semantics, virtual whole-row and trailing-column callbacks, row-header selection mode requests, drag reorder/cancellation, empty/loading/custom hooks, bounded row/column/cell ranges, toggles, capacity rejection, and transactional validation, keyed lookup in 10,000 rows, fractional
viewport arithmetic, clipped overscan, callback count and accessible labels,
fixed header geometry, pinned header/cell geometry and clipping/hit behavior, horizontal clipping/virtualization, load request deduplication, ordered keyboard events, disabled skipping, manual
selection, sorting, column reorder, keyboard/pointer resize, width clamps,
secondary gestures, wheel/focus interaction, scrollbar keyboard/thumb behavior and semantic hierarchy. The same
behavior tests run with a base-only core link; sanitizer validation instruments
both layout and reducer.

Remaining DataTable features include composed menus, cell Tab traversal, double-click events, language binding helpers for column padding, per-column default sort configuration, and variable row heights. Selection defaults to a single controlled keyed item in each dimension. An opt-in multiple-selection mode uses a caller-provided buffer of at most 4096 keyed items, with Ctrl/Meta toggles and Shift row/column/rectangular ranges. Disabled rows and columns are excluded from ranges. Capacity failures preserve the prior selection and keep the table rendered; callers may enlarge the buffer and retry. The anchor and buffer are controlled state, and callers must retain unique normalized keys in the buffer. Caller
sorting/filtering is supported but this module does not provide a comparator or
filter engine. Native accessibility adapters must map the portable grid roles.

### Add a fixed DataTable summary

Pass `cui_data_table_parts_v1` to group the column headings under semantic
rows and add a full-width summary below the body and its scrollbars. The
summary stays fixed while the virtual body scrolls. Give it a nonempty label
and a height in logical pixels. A zero height keeps the grouped semantics
and omits the footer. The gallery's **Summary footer** example shows both
the structure and a custom header background.

```c
#include <cui/cui_table.h>
#include <stdio.h>

cui_table_result draw_file_summary(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_table_model *model, cui_table_state *state,
                                    cui_table_options options) {
    char label[64];
    snprintf(label, sizeof label, "%zu files in this workspace", cui_table_rows(model));
    const cui_data_table_parts_v1 parts = {
        .custom_header_background = true,
        .header_background = theme->muted_background,
        .footer_height = 36,
        .footer_label = cui_string(label),
    };
    return cui_data_table_with_parts_v1(ui, id, theme, model, state, options,
                                        &parts, NULL, NULL, NULL);
}
```

Pass the same options to the viewport and anchoring helpers. The footer adds
height below the existing viewport. The Grid count includes the header rows,
model rows and optional footer. A numbered row-header lane counts as the
first column when enabled. Header spans and virtual rows use one-based
indices within the full Grid. Result indices, sort and typed events keep
their existing model-relative contract. Use
`cui_data_table_events_with_parts_v1` or
`cui_data_table_set_events_with_parts_v1` to observe those same interactions
synchronously. Existing presenters and a null parts pointer keep the original
counts and indexing.

Use `render_footer` with `options.render_userdata` for passive content in the
clipped summary. The label remains its accessible name. Callbacks and their
userdata are borrowed during submission. When the table is disabled or
loading the summary still renders with disabled semantics. The Core snapshot
and gallery accessibility tree carry the updated structure and spans.
Screen-reader handling of footer and grouped spans depends on the host adapter.

For a retained C DataTable, bind the columns and create a summary region before
stepping the app. Update the text when the totals change. The region uses the
table's row height and can own passive children, such as an Icon or Label.
The summary text is copied and limited to 128 UTF-8 bytes. Removing the region
restores legacy indexing.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_file_summary(cui_bridge_app *app, cui_bridge_node table,
                                    cui_bridge_node *summary) {
    const cui_bridge_data_table_region_v1 region = {
        .kind = CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1,
    };
    cui_bridge_status result = cui_bridge_data_table_region_content_create_v1(
        app, table, &region, sizeof region, "files-summary", summary);
    if (result != CUI_BRIDGE_OK)
        return result;
    return cui_bridge_set_text(app, *summary, "12 files loaded");
}
```

### Keep DataTable actions in the footer

After binding the columns, create a retained live footer with
`cui_bridge_data_table_footer_live_content_create_v1`. Pass a height in logical
pixels or zero for 48. The footer shares the existing summary address and
counts toward the 64-slot limit. It adds height below the body and both
scrollbars. Use its text as the accessible summary name and empty fallback.

```c
#include <cui/cui_bridge.h>

cui_bridge_status add_archive_action(cui_bridge_app *app, cui_bridge_node table,
                                      cui_bridge_node *archive) {
    if (!archive)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node footer, button;
    cui_bridge_status status = cui_bridge_data_table_footer_live_content_create_v1(
        app, table, 0, "selection-actions", &footer);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = cui_bridge_set_text(app, footer, "Selection actions");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "archive", &button);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(app, button, "Archive selected");
    if (status == CUI_BRIDGE_OK)
        *archive = button;
    else
        (void)cui_bridge_node_remove(app, footer);
    return status;
}
```

Poll the ordinary retained activation for the Button after each step and
perform the action using the table's current selection. The footer's controls
have their own handles, tab stops and notifications. Nested Rows and Columns
can combine Buttons, Checkbox, Switch, Toggle, Slider, Input, NumberInput,
Rating and passive content. Use the usual child setters. Loading or disabling
the table disables the controls and preserves their values. A completed
layout excludes fully clipped children from focus and accessibility.
Removing the footer also removes its descendants.

The [retained inbox](../bindings/bridge/examples/data_table_interactions.c)
shows a status label and an Archive selected button in the footer. From the
repository root, build and exercise the example with the private test display.
For an interactive native run, pass `--footer --native FONT_PATH` to the
resulting executable.

```sh
cmake --build build --target bridge_data_table_interactions_example
python scripts/test_local.py --build-dir build -- -R '^bridge_data_table_live_footer_example$'
```
