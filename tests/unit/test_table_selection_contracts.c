/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_table.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <string.h>
static unsigned label_calls, cell_calls, actions;
static cui_draw_list last_table_draw;
static cui_str label(void *user, size_t row, cui_id column) {
    (void)user;
    (void)column;
    label_calls++;
    return cui_string(row ? "Alpha" : "Zulu");
}
static void child(cui_context *ui, const cui_theme *theme, void *user, size_t row, cui_id column) {
    (void)user;
    cell_calls++;
    if (column == 11 && cui_button(ui, 900 + row, theme, cui_string("Inspect"), false))
        actions++;
}
static cui_table_result frame(cui_context *ui, cui_table_model *model, cui_table_state *state,
                              cui_table_options options, bool custom) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_table_result result =
        cui_data_table(ui, 20, &theme, model, state, options, label, custom ? child : NULL, NULL);
    last_table_draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void key(cui_context *ui, cui_key code) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = code}));
}
static void tap(cui_context *ui, cui_id id) {
    cui_rect r = cui_bounds(ui, id);
    assert(r.w > 0 && r.h > 0);
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = r.x + r.w * .5f, .y = r.y + r.h * .5f}));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = r.x + r.w * .5f, .y = r.y + r.h * .5f}));
}
static void selection_and_sort(void) {
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_table_model *model = cui_table_create(2);
    assert(model);
    cui_table_row rows[] = {{.key = 1, .label = {"Zulu", 4}}, {.key = 2, .label = {"Alpha", 5}}};
    cui_table_column columns[] = {{.key = 10, .label = {"Name", 4}, .width = 140, .sortable = true},
                                  {.key = 11,
                                   .label = {"Actions", 7},
                                   .width = 140,
                                   .sortable = true,
                                   .resizable = true,
                                   .nonselectable = true}};
    assert(cui_table_bind(model, rows, 2, columns, 2) == CUI_TABLE_OK);
    cui_table_options o = {.width = 280,
                           .height = 160,
                           .row_height = 48,
                           .header_height = 32,
                           .selection_mode = CUI_TABLE_SELECT_CELL,
                           .sort_cycle = CUI_TABLE_SORT_CYCLE_SOURCE,
                           .accessible_name = {"Files", 5}};
    cui_table_state s = {.row = 1, .column = 10};
    label_calls = 0;
    frame(ui, model, &s, o, false);
    assert(label_calls == 4);
    tap(ui, cui_table_cell_id(20, 2, 11));
    cui_table_result result = frame(ui, model, &s, o, false);
    assert(!result.selection_changed && s.row == 1 && s.column == 10);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_table_cell_id(20, 2, 11)) {
            assert(!sem[i].disabled && !sem[i].details.selected && sem[i].details.readonly);
            found = true;
        }
    assert(found && cui_focused(ui) == cui_table_cell_id(20, 2, 11));
    s.row = 1;
    s.column = 11;
    frame(ui, model, &s, o, false);
    assert(s.row == 1 && s.column == 11);
    columns[1].nonselectable = false;
    frame(ui, model, &s, o, false);
    sem = cui_semantics(ui, &n);
    found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_table_cell_id(20, 1, 11)) {
            assert(sem[i].details.selected && !sem[i].details.readonly);
            found = true;
        }
    assert(found);
    columns[1].nonselectable = true;
    s.row = 1;
    s.column = 10;

    cui_focus(ui, cui_table_header_id(20, 11));
    const cui_table_sort expected[] = {CUI_TABLE_SORT_DESCENDING, CUI_TABLE_SORT_ASCENDING,
                                       CUI_TABLE_SORT_DEFAULT};
    for (unsigned cycle = 0; cycle < 3; cycle++) {
        key(ui, CUI_KEY_ENTER);
        result = frame(ui, model, &s, o, false);
        assert(result.sort_changed && s.sort_column == 11 && s.sort == expected[cycle]);
        assert(rows[0].key == 1 && rows[1].key == 2);
        assert(!frame(ui, model, &s, o, false).sort_changed); /* No repeated host request. */
    }
    cui_focus(ui, cui_table_resize_id(20, 11));
    key(ui, CUI_KEY_RIGHT);
    assert(frame(ui, model, &s, o, false).columns_changed && columns[1].width == 148);
    o.sort_cycle = CUI_TABLE_SORT_CYCLE_LEGACY;
    cui_focus(ui, cui_table_header_id(20, 10));
    key(ui, CUI_KEY_ENTER);
    assert(frame(ui, model, &s, o, false).sort_changed && s.sort == CUI_TABLE_SORT_ASCENDING);
    o.selection_mode = CUI_TABLE_SELECT_COLUMN;
    s.row = 0;
    s.column = 10;
    cui_focus(ui, cui_table_header_id(20, 11));
    key(ui, CUI_KEY_ENTER);
    assert(!frame(ui, model, &s, o, false).selection_changed && s.column == 10);
    o.selection_mode = CUI_TABLE_SELECT_ROW;
    s.row = 1;
    s.column = 0;
    o.row_selection_disabled = true;
    frame(ui, model, &s, o, true);
    cell_calls = 0;
    tap(ui, 901);
    result = frame(ui, model, &s, o, true);
    assert(actions == 1 && cell_calls == 4 && !result.selection_changed && s.row == 1);
    cui_focus(ui, 901);
    key(ui, CUI_KEY_ENTER);
    frame(ui, model, &s, o, true);
    assert(actions == 2);
    o.row_selection_disabled = false;
    frame(ui, model, &s, o, false);
    /* Nonselectable action columns still participate in whole-row highlighting. */
    sem = cui_semantics(ui, &n);
    found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_table_cell_id(20, 1, 11)) {
            assert(sem[i].details.selected && !sem[i].details.readonly);
            found = true;
        }
    assert(found);
    cui_rect highlighted = cui_bounds(ui, cui_table_cell_id(20, 1, 11));
    cui_theme theme = cui_theme_light();
    bool painted = false;
    for (size_t i = 0; i < last_table_draw.count; i++) {
        const cui_draw_command *command = &last_table_draw.commands[i];
        if (command->type == CUI_DRAW_RECT && command->bounds.x == highlighted.x &&
            command->bounds.y == highlighted.y && command->bounds.w == highlighted.w &&
            !memcmp(&command->color, &theme.primary, sizeof theme.primary))
            painted = true;
    }
    assert(painted);
    cui_table_row reordered[] = {rows[1], rows[0]};
    assert(cui_table_bind(model, reordered, 2, columns, 2) == CUI_TABLE_OK);
    frame(ui, model, &s, o, false);
    assert(s.row == 1);
    assert(cui_bounds(ui, cui_table_cell_id(20, 1, 10)).y == 80);
    o.sort_cycle = (cui_table_sort_cycle)99;
    assert(frame(ui, model, &s, o, false).error == CUI_TABLE_INVALID);
    cui_table_destroy(model);
    cui_destroy(ui);
}
static void selection_mode_policies(void) {
    cui_context *ui = cui_create((cui_config){0});
    cui_table_model *model = cui_table_create(2);
    cui_table_row rows[] = {{.key = 1}, {.key = 2}};
    cui_table_column columns[] = {{.key = 10, .width = 100, .sortable = true},
                                  {.key = 11, .width = 100, .nonselectable = true},
                                  {.key = 12, .width = 100}};
    assert(ui && model && cui_table_bind(model, rows, 2, columns, 3) == CUI_TABLE_OK);
    cui_table_options o = {.width = 300,
                           .height = 160,
                           .row_height = 32,
                           .header_height = 32,
                           .selection_mode = CUI_TABLE_SELECT_CELL,
                           .cell_selection_disabled = true};
    cui_table_state state = {.row = 1, .column = 10};
    frame(ui, model, &state, o, false);
    tap(ui, cui_table_cell_id(20, 2, 12));
    assert(!frame(ui, model, &state, o, false).selection_changed && state.row == 1 &&
           state.column == 10);
    o.selection_mode = CUI_TABLE_SELECT_COLUMN;
    o.column_selection_disabled = true;
    cui_focus(ui, cui_table_header_id(20, 10));
    key(ui, CUI_KEY_ENTER);
    assert(frame(ui, model, &state, o, false).sort_changed && state.row == 1 && state.column == 10);
    o.cell_selection_disabled = o.column_selection_disabled = false;
    o.selection_mode = CUI_TABLE_SELECT_CELL;
    o.multiple_selection = true;
    cui_table_selection selected[4];
    state = (cui_table_state){.selection = selected, .selection_capacity = 4};
    frame(ui, model, &state, o, false);
    tap(ui, cui_table_cell_id(20, 1, 10));
    assert(frame(ui, model, &state, o, false).selection_changed && state.selection_count == 1);
    cui_rect target = cui_bounds(ui, cui_table_cell_id(20, 2, 12));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = target.x + 20,
                                           .y = target.y + 12,
                                           .modifiers = CUI_MOD_SHIFT}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = target.x + 20,
                                           .y = target.y + 12,
                                           .modifiers = CUI_MOD_SHIFT}));
    cui_table_result result = frame(ui, model, &state, o, false);
    assert(result.error == CUI_TABLE_OK && result.selection_changed && state.selection_count == 4);
    for (size_t i = 0; i < state.selection_count; i++)
        assert(selected[i].column != 11);
    cui_table_destroy(model);
    cui_destroy(ui);
}
static void span_semantic(cui_context *ui, cui_id id, unsigned span, bool omitted) {
    cui_interact(ui, id, CUI_ROLE_CELL, cui_string("Cell"), false, false, 0);
    cui_set_semantic_details(ui, id, (cui_semantic_details){.column_index = 1});
    assert(cui_set_semantic_column_span_v1(ui, id, span));
    cui_begin_box(ui, id, (cui_box){.width = 90, .height = 24, .layout_only = omitted});
    cui_end_box(ui);
}

static void static_column_spans(void) {
    const cui_theme theme = cui_theme_light();
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    assert(cui_begin_frame(ui, 320, 240, 0));
    assert(cui_begin_focus_scope(ui, 50, false));
    span_semantic(ui, 20, 2, false);
    cui_end_focus_scope(ui);
    span_semantic(ui, 21, 5, true);
    cui_table_cell_options cell = {.width = 140,
                                   .height = 24,
                                   .header = true,
                                   .name = cui_string("Merged"),
                                   .column_index = 2};
    assert(!cui_table_begin_cell_spanning_v1(ui, 22, &theme, cell, 0));
    cell.column_index = INT_MAX;
    assert(!cui_table_begin_cell_spanning_v1(ui, 22, &theme, cell, 2));
    cell.column_index = 0;
    assert(!cui_table_begin_cell_spanning_v1(ui, 22, &theme, cell, 2));
    cell.column_index = 2;
    assert(cui_table_begin_cell_spanning_v1(ui, 22, &theme, cell, 3));
    cui_table_end(ui);
    assert(cui_semantic_column_span_v1(ui, 0) == 0);
    assert(cui_dismiss_focus_scope(ui, 50, 0));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    assert(count == 1 && semantics[0].id == 22 && semantics[0].bounds.w == 140);
    assert(semantics[0].role == CUI_ROLE_COLUMNHEADER && semantics[0].details.column_index == 2);
    assert(cui_semantic_column_span_v1(ui, 0) == 3 && cui_semantic_column_span_v1(ui, 1) == 0);

    assert(cui_begin_frame(ui, 320, 240, 0));
    assert(cui_table_begin_cell_ex(ui, 22, &theme, cell));
    assert(cui_set_semantic_column_span_v1(ui, 22, 2));
    assert(cui_set_semantic_column_span_v1(ui, 22, 1));
    assert(!cui_set_semantic_column_span_v1(ui, 99, 2));
    cui_table_end(ui);
    span_semantic(ui, 23, 2, false);
    assert(cui_set_semantic_role(ui, 23, CUI_ROLE_LABEL));
    assert(!cui_set_semantic_column_span_v1(ui, 23, 2));
    cui_end_frame(ui);
    assert(cui_semantic_column_span_v1(ui, 0) == 0 && cui_semantic_column_span_v1(ui, 1) == 0);
    assert(cui_begin_frame(ui, 320, 240, 0));
    assert(cui_table_begin_cell_ex(ui, 22, &theme, cell));
    cui_table_end(ui);
    cui_end_frame(ui);
    assert(cui_semantic_column_span_v1(ui, 0) == 0);
    cui_destroy(ui);

    ui = cui_create((cui_config){.max_elements = 32, .resource_bytes = 1});
    assert(ui && cui_begin_frame(ui, 320, 240, 0));
    assert(cui_table_begin_cell_ex(ui, 22, &theme, cell)); /* Legacy path needs no span storage. */
    cui_table_end(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_begin_frame(ui, 320, 240, 0));
    assert(cui_table_begin_cell_spanning_v1(ui, 22, &theme, cell, 2));
    cui_table_end(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY && cui_semantic_column_span_v1(ui, 0) == 0);
    cui_destroy(ui);
}

static void metadata_and_design(void) {
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    for (unsigned density = 0; density < 2; density++)
        for (int size = CUI_DESIGN_XS; size <= CUI_DESIGN_9XL; size++) {
            cui_theme t = cui_theme_light();
            t.font_size = 16 * (density ? .875f : 1);
            cui_design_metrics m;
            assert(cui_design_measure((cui_design_size)size, t.font_size / 16, &m));
            assert(cui_begin_frame(ui, 800, 500, .016f));
            assert(cui_table_begin_ex(ui, 1, &t,
                                      (cui_table_basic_options){.width = 700,
                                                                .accessible_name = {"Invoices", 8},
                                                                .row_count = 1,
                                                                .column_count = 1}));
            assert(cui_table_begin_row_checked(
                ui, 2, &t,
                (cui_table_row_options){.name = {"Invoice row", 11},
                                        .parent = 1,
                                        .row_index = 1,
                                        .design_size = (cui_design_size)size}));
            assert(cui_table_begin_cell_ex(
                ui, 3, &t,
                (cui_table_cell_options){.width = 700,
                                         .name = {"Paid", 4},
                                         .parent = 2,
                                         .row_index = 1,
                                         .column_index = 1,
                                         .design_size = (cui_design_size)size}));
            cui_text_with_line_height(ui, cui_string("Paid"), m.font_size, t.text, m.line_height);
            cui_table_end(ui);
            cui_table_end(ui);
            cui_table_end(ui);
            cui_draw_list draw = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            cui_rect bounds = cui_bounds(ui, 3);
            assert(bounds.h == m.control_height);
            bool text = false;
            for (size_t i = 0; i < draw.count; i++)
                if (draw.commands[i].type == CUI_DRAW_TEXT) {
                    cui_rect b = draw.commands[i].bounds;
                    assert(b.x >= bounds.x && b.y >= bounds.y &&
                           b.x + b.w <= bounds.x + bounds.w + .1f &&
                           b.y + b.h <= bounds.y + bounds.h + .1f);
                    text = true;
                }
            assert(text);
            size_t n;
            const cui_semantic *sem = cui_semantics(ui, &n);
            assert(n == 3);
            assert(sem[0].name.length == 8 && sem[0].details.row_count == 1 &&
                   sem[0].details.column_count == 1);
            assert(sem[1].details.parent == 1 && sem[1].details.row_index == 1);
            assert(sem[2].role == CUI_ROLE_CELL && sem[2].name.length == 4 &&
                   sem[2].details.parent == 2 && sem[2].details.column_index == 1);
        }
    cui_theme t = cui_theme_light();
    assert(cui_begin_frame(ui, 800, 500, .016f));
    assert(!cui_table_begin_ex(ui, 1, &t, (cui_table_basic_options){.width = NAN}));
    assert(!cui_table_begin_ex(ui, 1, &t, (cui_table_basic_options){.row_count = UINT_MAX}));
    assert(!cui_table_begin_row_checked(ui, 2, &t, (cui_table_row_options){.height = -1}));
    assert(!cui_table_begin_row_checked(ui, 2, &t, (cui_table_row_options){.row_index = UINT_MAX}));
    assert(!cui_table_begin_row_checked(
        ui, 2, &t, (cui_table_row_options){.design_size = (cui_design_size)99}));
    assert(!cui_table_begin_row_checked(ui, 2, &t, (cui_table_row_options){.parent = 2}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.parent = 2}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.width = -1}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.height = INFINITY}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.padding = -1}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t,
                                    (cui_table_cell_options){.design_size = (cui_design_size)99}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t,
                                    (cui_table_cell_options){.align = (cui_table_align)99}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.column_index = UINT_MAX}));
    assert(!cui_table_begin_cell_ex(ui, 2, &t, (cui_table_cell_options){.name = {NULL, 1}}));
    assert(cui_table_begin_cell_ex(ui, 3, &t,
                                   (cui_table_cell_options){.width = 100,
                                                            .height = 40,
                                                            .padding = 0,
                                                            .custom_padding = true,
                                                            .header = true,
                                                            .name = {"Header", 6}}));
    cui_table_end(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 1 && sem[0].role == CUI_ROLE_COLUMNHEADER && sem[0].details.readonly);
    float widths[] = {80, 120, 40}, span = 0;
    assert(cui_table_span_width(widths, 3, 0, 2, &span) && span == 200);
    cui_destroy(ui);
}

static void static_cell_style(void) {
    cui_context *ui = cui_create((cui_config){0});
    const cui_theme theme = cui_theme_light();
    cui_table_cell_options options = {
        .width = 120, .height = 32, .column_index = 1, .name = cui_string("Content")};
    cui_table_cell_style_v1 paint = {
        .fields = CUI_TABLE_CELL_STYLE_PADDING_V1 | CUI_TABLE_CELL_STYLE_BACKGROUND_V1 |
                  CUI_TABLE_CELL_STYLE_BORDER_V1 | CUI_TABLE_CELL_STYLE_CORNERS_V1,
        .padding = {18, 3, 0, 6},
        .border_widths = {3, 0, 0, 1},
        .background = {11, 49, 83, 255},
        .border = {203, 90, 57, 255},
        .corners = {8, 0, 3, 0}};
    assert(ui && cui_begin_frame(ui, 260, 220, 0));
    assert(cui_table_cell_style_valid_v1(&paint));
    cui_table_cell_style_v1 invalid = paint;
    invalid.padding.right = NAN;
    assert(!cui_table_begin_cell_styled_v1(ui, 20, &theme, options, 2, &invalid));
    invalid.fields |= UINT32_C(0x80000000);
    assert(!cui_table_cell_style_valid_v1(&invalid));
    assert(cui_table_begin_cell_styled_v1(ui, 20, &theme, options, 2, &paint));
    cui_text(ui, cui_string("Content"), theme.font_size, theme.text);
    cui_table_end(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_rect cell = cui_bounds(ui, 20);
    assert(cell.w == 120 && cell.h == 32 && cui_semantic_column_span_v1(ui, 0) == 2);
    bool background = false, border = false, text = false;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type == CUI_DRAW_RECT && d->color.r == paint.background.r) {
            assert(d->bounds.w == cell.w && d->bounds.h == cell.h && d->custom_corners);
            assert(d->corner_radii.top_left == 8 && d->corner_radii.top_right == 0);
            background = true;
        } else if (d->type == CUI_DRAW_BORDER && d->color.r == paint.border.r) {
            assert(d->border_edges.left == 3 && d->border_edges.right == 0);
            assert(d->border_edges.top == 0 && d->border_edges.bottom == 1);
            border = true;
        } else if (d->type == CUI_DRAW_TEXT) {
            assert(d->bounds.x == cell.x + 18);
            text = true;
        }
    }
    assert(background && border && text);
    cui_destroy(ui);
}

static void assert_cell_fill(cui_context *ui, cui_draw_list draw, cui_id cell, cui_color color) {
    cui_rect bounds = cui_bounds(ui, cell);
    assert(bounds.w > 0 && bounds.h > 0);
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *command = &draw.commands[i];
        if (command->type == CUI_DRAW_RECT && command->bounds.x == bounds.x &&
            command->bounds.y == bounds.y && command->bounds.w == bounds.w &&
            command->bounds.h == bounds.h) {
            cui_color actual = command->color;
            assert(actual.r == color.r && actual.g == color.g && actual.b == color.b &&
                   actual.a == color.a);
            return;
        }
    }
    assert(!"Table cell background is missing");
}

static void static_part_paint(void) {
    cui_context *ui = cui_create((cui_config){0});
    const cui_theme theme = cui_theme_light();
    assert(ui && cui_begin_frame(ui, 260, 220, 0));
    const cui_table_basic_options table = {.width = 120, .row_count = 2, .column_count = 1};
    const cui_table_row_options row = {.height = 32, .parent = 2, .row_index = 1};
    cui_table_part_style_v1 paint = {.fields = CUI_TABLE_CELL_STYLE_PADDING_V1};
    assert(!cui_table_begin_styled_v1(ui, 10, &theme, table, &paint));
    assert(!cui_table_begin_section_styled_v1(ui, 11, &theme, CUI_TABLE_SECTION_BODY, &paint));
    assert(!cui_table_begin_row_styled_v1(ui, 12, &theme, row, &paint));
    assert(!cui_table_caption_styled_v1(ui, 13, &theme, cui_string("Invalid"), &paint));
    assert(!cui_table_begin_section_styled_v1(ui, 14, &theme, (cui_table_section)99, NULL));
    assert(!cui_table_caption_styled_v1(ui, 15, &theme, (cui_str){.length = 1}, NULL));

    const cui_color colors[] = {
        {11, 49, 83, 255}, {12, 58, 89, 255}, {13, 67, 95, 255}, {14, 76, 99, 255}};
    paint = (cui_table_part_style_v1){.fields = CUI_TABLE_PART_STYLE_BACKGROUND_V1 |
                                                CUI_TABLE_PART_STYLE_BORDER_V1 |
                                                CUI_TABLE_PART_STYLE_CORNERS_V1,
                                      .background = colors[0],
                                      .border = {150, 40, 20, 255},
                                      .border_widths = {0, 1, 0, 2},
                                      .corners = {4, 0, 0, 0}};
    assert(cui_table_begin_styled_v1(ui, 1, &theme, table, &paint));
    paint.background = colors[1];
    assert(cui_table_begin_section_styled_v1(ui, 2, &theme, CUI_TABLE_SECTION_FOOTER, &paint));
    cui_set_semantic_details(ui, 2, (cui_semantic_details){.parent = 1});
    paint.background = colors[2];
    assert(cui_table_begin_row_styled_v1(ui, 3, &theme, row, &paint));
    assert(cui_table_begin_cell_ex(
        ui, 5, &theme,
        (cui_table_cell_options){
            .width = 120, .height = 32, .parent = 3, .row_index = 1, .column_index = 1}));
    cui_table_end(ui);
    cui_table_end(ui);
    cui_table_begin_row_ex(ui, 6, &theme,
                           (cui_table_row_options){.height = 16, .parent = 2, .row_index = 2});
    cui_table_begin_cell(ui, 7, 120, 16, CUI_TABLE_ALIGN_LEFT);
    cui_table_end(ui);
    cui_table_end(ui);
    cui_table_end(ui);
    paint.background = colors[3];
    assert(cui_table_caption_styled_v1(ui, 4, &theme, cui_string("Summary"), &paint));
    cui_table_end(ui);

    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    for (size_t i = 0; i < sizeof colors / sizeof colors[0]; ++i)
        assert_cell_fill(ui, draw, i + 1, colors[i]);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 7 && nodes[0].role == CUI_ROLE_TABLE && nodes[1].role == CUI_ROLE_ROWGROUP);
    assert(nodes[2].role == CUI_ROLE_ROW && nodes[2].details.parent == 2);
    assert(nodes[3].role == CUI_ROLE_CELL && nodes[6].role == CUI_ROLE_LABEL);
    size_t borders = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *command = &draw.commands[i];
        if (command->type != CUI_DRAW_BORDER || command->color.r != paint.border.r)
            continue;
        assert(command->border_edges.right == 1 && command->border_edges.bottom == 2);
        assert(command->border_edges.left == 0 && command->border_edges.top == 0);
        assert(command->custom_corners && command->corner_radii.top_left == 4);
        ++borders;
    }
    assert(borders == 4);
    cui_destroy(ui);
}

static void striped_cell_fill(void) {
    cui_context *ui = cui_create((cui_config){0});
    cui_table_model *model = cui_table_create(2);
    cui_table_row rows[] = {{.key = 1, .label = CUI_STR("One")},
                            {.key = 2, .label = CUI_STR("Two")}};
    cui_table_column column = {.key = 10, .label = CUI_STR("Name"), .width = 150};
    assert(ui && model && cui_table_bind(model, rows, 2, &column, 1) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options options = {
        .width = 220, .height = 120, .striped = true, .selection_mode = CUI_TABLE_SELECT_CELL};
    cui_theme theme = cui_theme_light();
    theme.background = theme.surface; /* The default gallery presets have this palette. */
    theme.muted_background = (cui_color){130, 140, 150, 255};
    const cui_id table = 20;
    const cui_id first = cui_table_cell_id(table, 1, 10);
    const cui_id second = cui_table_cell_id(table, 2, 10);
    for (unsigned scene = 0; scene < 4; ++scene) {
        state.row = scene == 1 ? 2 : 0;
        state.column = scene == 1 ? 10 : 0;
        options.striped = scene != 2;
        if (scene == 3)
            theme.background = (cui_color){100, 110, 120, 255};
        cui_color second_fill = (cui_color[]){theme.muted_background, theme.primary, theme.surface,
                                              theme.background}[scene];
        assert(cui_begin_frame(ui, 260, 220, 0));
        cui_table_result result =
            cui_data_table(ui, table, &theme, model, &state, options, NULL, NULL, NULL);
        cui_draw_list draw = cui_end_frame(ui);
        assert(result.error == CUI_TABLE_OK && cui_last_error(ui) == CUI_OK);
        assert_cell_fill(ui, draw, first, theme.surface);
        assert_cell_fill(ui, draw, second, second_fill);
    }
    cui_table_destroy(model);
    cui_destroy(ui);
}

static void proportional_grid(void) {
    const cui_table_grid_column_v1 columns[] = {{80, 0}, {100, 1}, {60, 2}};
    float widths[3] = {-1, -1, -1}, extent = -1;
    assert(cui_table_resolve_grid_v1(500, columns, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(extent == 500 && widths[0] == 80 && widths[1] == 140 && widths[2] == 280);
    assert(cui_table_resolve_grid_v1(270, columns, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(extent == 270 && widths[0] == 80 && widths[1] == 100 && widths[2] == 90);
    assert(cui_table_resolve_grid_v1(180, columns, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(extent == 180 && widths[0] == 60 && widths[1] == 75 && widths[2] == 45);
    assert(cui_table_resolve_grid_v1(180, columns, 3, CUI_TABLE_GRID_OVERFLOW_V1, widths, &extent));
    assert(extent == 240 && widths[0] == 80 && widths[1] == 100 && widths[2] == 60);
    const cui_table_grid_column_v1 fixed[] = {{80, 0}, {60, 0}, {30, 0}};
    assert(cui_table_resolve_grid_v1(180, fixed, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(extent == 180 && widths[0] == 80 && widths[1] == 60 && widths[2] == 30);
    const cui_table_grid_column_v1 elastic[] = {{80.25f, 1}, {20, 1e-25f}, {30, 3}};
    assert(cui_table_resolve_grid_v1(300.5f, elastic, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(extent == 300.5f && widths[0] == 80.25f && widths[1] == 20 && widths[2] == 200.25f);

    const cui_table_grid_column_v1 invalid[] = {{80, 0}, {NAN, 2}, {60, 2}};
    assert(!cui_table_resolve_grid_v1(180, invalid, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(!cui_table_resolve_grid_v1(0, columns, 3, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(!cui_table_resolve_grid_v1(180, columns, 0, CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(!cui_table_resolve_grid_v1(180, columns, CUI_TABLE_GRID_MAX_COLUMNS_V1 + 1,
                                      CUI_TABLE_GRID_FIT_V1, widths, &extent));
    assert(
        !cui_table_resolve_grid_v1(180, columns, 3, (cui_table_grid_policy_v1)99, widths, &extent));
    assert(extent == 300.5f && widths[0] == 80.25f && widths[1] == 20 && widths[2] == 200.25f);

    cui_table_grid_column_v1 large[CUI_TABLE_GRID_MAX_COLUMNS_V1];
    float resolved[CUI_TABLE_GRID_MAX_COLUMNS_V1] = {0};
    for (size_t i = 0; i < CUI_TABLE_GRID_MAX_COLUMNS_V1; ++i)
        large[i] = (cui_table_grid_column_v1){.minimum = 4096, .grow = (float)i};
    assert(!cui_table_resolve_grid_v1(500, large, CUI_TABLE_GRID_MAX_COLUMNS_V1,
                                      CUI_TABLE_GRID_OVERFLOW_V1, resolved, &extent));
    assert(!resolved[0] && extent == 300.5f);
    assert(cui_table_resolve_grid_v1(1, large, CUI_TABLE_GRID_MAX_COLUMNS_V1, CUI_TABLE_GRID_FIT_V1,
                                     resolved, &extent));
    float span;
    assert(cui_table_span_width(resolved, CUI_TABLE_GRID_MAX_COLUMNS_V1, 0,
                                CUI_TABLE_GRID_MAX_COLUMNS_V1, &span));
    assert(span == 1 && extent == 1);
}

int main(void) {
    selection_and_sort();
    metadata_and_design();
    static_column_spans();
    static_cell_style();
    static_part_paint();
    proportional_grid();
    selection_mode_policies();
    striped_cell_fill();
    return 0;
}
