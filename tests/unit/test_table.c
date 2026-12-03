/* SPDX-License-Identifier: MIT */
#include "cui/cui_table.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static void defaults(void) {
    cui_table_model *m = cui_table_create(1);
    cui_table_row row = {.key = 1};
    cui_table_column col = cui_table_column_default(10, cui_string("Value"));
    cui_table_options options = cui_table_options_default();
    assert(col.width == 100 && col.minimum == 20 && col.resizable && col.movable && !col.sortable &&
           !col.disabled && col.align == CUI_TABLE_ALIGN_LEFT);
    assert(options.bordered && options.scrollbars && !options.striped &&
           options.selection_mode == CUI_TABLE_SELECT_ROW);
    assert(cui_table_bind(m, &row, 1, &col, 1) == CUI_TABLE_OK);
    assert(cui_table_resize(m, 10, 1) && col.width == 20);
    cui_table_destroy(m);
}
static void column_padding_configuration(void) {
    const cui_id amount = UINT64_C(9007199254740993);
    cui_table_model *m = cui_table_create(2);
    cui_table_row rows[] = {{.key = 1}, {.key = 2}};
    cui_table_column cols[] = {
        {.key = amount, .width = 100, .movable = true},
        {.key = 20, .width = 80, .movable = true},
    };
    cui_border_edges insets = {.left = 8, .right = 16, .top = 2, .bottom = 10};
    cui_border_edges out = {.left = 77};
    assert(m && !cui_table_set_column_padding(m, amount, &insets));
    assert(cui_table_bind(m, rows, 2, cols, 2) == CUI_TABLE_OK);
    assert(!cui_table_get_column_padding(m, 0, &out) && out.left == 77);
    assert(!cui_table_set_column_padding(m, 200, &insets));
    assert(cui_table_set_column_padding(m, amount, &insets));
    insets.left = 111;
    assert(!cui_table_set_column_padding(m, amount, &(cui_border_edges){.left = NAN}));
    assert(!cui_table_set_column_padding(m, amount, &(cui_border_edges){.right = INFINITY}));
    assert(!cui_table_set_column_padding(m, amount, &(cui_border_edges){.top = -1}));
    assert(!cui_table_set_column_padding(m, amount, &(cui_border_edges){.bottom = 4097}));
    assert(cui_table_get_column_padding(m, 0, &out) && out.left == 8 && out.right == 16 &&
           out.top == 2 && out.bottom == 10);
    assert(cui_table_set_column_padding(m, 20, &(cui_border_edges){0}));
    assert(cui_table_move_column(m, amount, 1));
    assert(cui_table_get_column_padding(m, 0, &out) && out.left == 0 && out.right == 0);
    assert(cui_table_get_column_padding(m, 1, &out) && out.left == 8);

    /* A rebind may use a fresh column array and reorder or remove keys. */
    cui_table_column reordered[] = {cols[1], cols[0]};
    const cui_table_row duplicate[] = {rows[0], rows[0]};
    assert(cui_table_bind(m, duplicate, 2, reordered, 2) == CUI_TABLE_DUPLICATE_KEY);
    assert(cui_table_get_column_padding(m, 1, &out) && out.left == 8);
    assert(cui_table_bind(m, rows, 2, reordered, 2) == CUI_TABLE_OK);
    assert(cui_table_get_column_padding(m, 0, &out) && out.left == 8);
    assert(cui_table_get_column_padding(m, 1, &out) && out.left == 0);
    assert(cui_table_bind(m, rows, 2, reordered + 1, 1) == CUI_TABLE_OK);
    assert(cui_table_bind(m, rows, 2, reordered, 2) == CUI_TABLE_OK);
    assert(!cui_table_get_column_padding(m, 0, &out));
    assert(cui_table_get_column_padding(m, 1, &out) && out.right == 0);
    assert(cui_table_set_column_padding(m, 20, NULL));
    assert(!cui_table_get_column_padding(m, 1, &out) && out.right == 0);
    cui_table_destroy(m);
}
static void models(void) {
    assert(!cui_table_create(SIZE_MAX));
    cui_table_model *m = cui_table_create(10000);
    assert(m);
    cui_table_row *rows = calloc(10000, sizeof(*rows));
    assert(rows);
    for (size_t i = 0; i < 10000; i++)
        rows[i] = (cui_table_row){.key = i + 1, .label = {"Value", 5}};
    cui_table_column cols[] = {
        {.key = 10,
         .label = {"Name", 4},
         .width = 120,
         .minimum = 40,
         .maximum = 200,
         .resizable = true,
         .movable = true},
        {.key = 20, .label = {"Value", 5}, .width = 100, .movable = true, .sortable = true}};
    assert(cui_table_bind(m, rows, 10000, cols, 2) == CUI_TABLE_OK);
    size_t ix;
    assert(cui_table_row_index(m, 9999, &ix) && ix == 9998);
    cui_table_view v = cui_table_viewport(m, 160005, 240, 32, 2);
    assert(v.begin == 4998 && v.end == 5010 && v.before == 159936 && v.scroll == 160005);
    v = cui_table_viewport(m, NAN, INFINITY, NAN, SIZE_MAX);
    assert(v.begin == 0 && v.end == 10000 && v.scroll == 0);
    assert(cui_table_resize(m, 10, 999) && cols[0].width == 200);
    assert(cui_table_resize(m, 10, -99) && cols[0].width == 40);
    assert(!cui_table_resize(m, 10, NAN));
    assert(cui_table_move_column(m, 10, 1) && cols[1].key == 10);
    cols[0].movable = false;
    assert(!cui_table_move_column(m, 10, 0));
    cui_table_row duplicate[] = {{.key = 1}, {.key = 1}};
    assert(cui_table_bind(m, duplicate, 2, cols, 2) == CUI_TABLE_DUPLICATE_KEY);
    assert(cui_table_rows(m) == 10000 && cui_table_row_index(m, 9999, &ix));
    cols[0].width = NAN;
    assert(cui_table_bind(m, rows, 2, cols, 2) == CUI_TABLE_INVALID);
    cols[0].width = 100;
    cui_table_destroy(m);
    free(rows);
}
static void row_anchors(void) {
    cui_table_model *m = cui_table_create(6);
    cui_table_column column = {.key = 7, .width = 140};
    cui_table_row rows[] = {{.key = 1}, {.key = 2}, {.key = 3}, {.key = 4}, {.key = 5}, {.key = 6}};
    cui_table_options o = {.width = 100, .height = 80, .row_height = 32, .scrollbars = true};
    assert(m && cui_table_bind(m, rows + 1, 5, &column, 1) == CUI_TABLE_OK);
    cui_table_row_anchor anchor = cui_table_capture_row_anchor(m, 64.25f, o);
    assert(anchor.key == 4 && anchor.fallback_index == 2 && anchor.within == .25f);
    assert(cui_table_restore_row_anchor(m, anchor, o) == 64.25f);

    assert(cui_table_bind(m, rows, 6, &column, 1) == CUI_TABLE_OK);
    assert(cui_table_restore_row_anchor(m, anchor, o) == 96.25f);
    cui_table_row duplicate[] = {{.key = 4}, {.key = 4}};
    assert(cui_table_bind(m, duplicate, 2, &column, 1) == CUI_TABLE_DUPLICATE_KEY);
    assert(cui_table_restore_row_anchor(m, anchor, o) == 96.25f);

    cui_table_row replacement[] = {{.key = 1}, {.key = 2}, {.key = 3}, {.key = 5}, {.key = 6}};
    assert(cui_table_bind(m, replacement, 5, &column, 1) == CUI_TABLE_OK);
    float restored = cui_table_restore_row_anchor(m, anchor, o);
    assert(restored == 64.25f && cui_table_capture_row_anchor(m, restored, o).key == 3);
    cui_table_row_anchor tail = {.key = 6, .fallback_index = 4, .within = 10};
    assert(cui_table_restore_row_anchor(m, tail, o) == 90); /* 10px horizontal gutter. */
    o.scrollbars = false;
    assert(cui_table_restore_row_anchor(m, tail, o) == 80);
    o.height = 20;
    o.row_height = 16;
    cui_table_row_anchor shrunk = {.key = 2, .within = 20};
    assert(cui_table_restore_row_anchor(m, shrunk, o) == 16);
    shrunk.within = NAN;
    assert(cui_table_restore_row_anchor(m, shrunk, o) == 16);
    assert(cui_table_capture_row_anchor(m, NAN, o).key == 1);
    assert(cui_table_restore_row_anchor(m, (cui_table_row_anchor){0}, o) == 0);

    cui_table_view giant_view = cui_table_viewport(m, 30, FLT_MAX, FLT_MIN, 0);
    assert(giant_view.begin == 0 && giant_view.end == 5 && giant_view.scroll == 0);
    assert(cui_table_bind(m, NULL, 0, &column, 1) == CUI_TABLE_OK);
    assert(cui_table_restore_row_anchor(m, anchor, o) == 0);
    assert(!cui_table_capture_row_anchor(m, 10, o).key);
    cui_table_destroy(m);
}
static void columns_and_loading(void) {
    cui_table_model *m = cui_table_create(20);
    cui_table_row rows[20];
    cui_table_column cols[100];
    for (size_t r = 0; r < 20; r++)
        rows[r] = (cui_table_row){.key = r + 1};
    for (size_t c = 0; c < 100; c++)
        cols[c] = (cui_table_column){.key = c + 1, .width = 100};
    assert(cui_table_bind(m, rows, 10, cols, 100) == CUI_TABLE_OK);
    cui_table_view v = cui_table_column_viewport(m, 4505, 200, 1);
    assert(v.begin == 44 && v.end == 49 && v.before == 4400 && v.after == 5100 &&
           v.total == 10000 && v.scroll == 4505);
    v = cui_table_column_viewport(m, INFINITY, NAN, SIZE_MAX);
    assert(v.begin == 0 && v.end == 100);
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    cui_table_state state = {0};
    cui_table_options o = {
        .width = 200, .height = 64, .row_height = 32, .load_more = true, .load_more_threshold = 1};
    assert(cui_begin_frame(ui, 700, 500, .016f));
    cui_table_result result = cui_table_reduce(ui, 10, m, &state, o);
    assert(result.visible_rows_changed && result.visible_columns_changed && !result.load_more &&
           result.rows.end == 2);
    cui_end_frame(ui);
    state.scroll_y = 256;
    assert(cui_begin_frame(ui, 700, 500, .016f));
    result = cui_table_reduce(ui, 10, m, &state, o);
    assert(result.load_more && result.visible_rows_changed && result.rows.begin == 8);
    cui_end_frame(ui);
    assert(cui_begin_frame(ui, 700, 500, .016f));
    result = cui_table_reduce(ui, 10, m, &state, o);
    assert(!result.load_more && !result.visible_rows_changed);
    cui_end_frame(ui);
    cui_table_row_anchor before_append = cui_table_capture_row_anchor(m, state.scroll_y, o);
    assert(cui_table_bind(m, rows, 12, cols, 100) == CUI_TABLE_OK);
    state.scroll_y = cui_table_restore_row_anchor(m, before_append, o);
    assert(cui_begin_frame(ui, 700, 500, .016f));
    result = cui_table_reduce(ui, 10, m, &state, o);
    assert(!result.load_more && !result.visible_rows_changed && result.rows.begin == 8);
    cui_end_frame(ui);
    state.scroll_y = 320;
    assert(cui_begin_frame(ui, 700, 500, .016f));
    result = cui_table_reduce(ui, 10, m, &state, o);
    assert(result.load_more);
    cui_end_frame(ui);
    o.selection_mode = (cui_table_selection_mode)99;
    assert(cui_begin_frame(ui, 700, 500, .016f));
    assert(cui_table_reduce(ui, 10, m, &state, o).error == CUI_TABLE_INVALID);
    cui_end_frame(ui);
    o.selection_mode = CUI_TABLE_SELECT_ROW;
    state.sort = (cui_table_sort)99;
    assert(cui_begin_frame(ui, 700, 500, .016f));
    assert(cui_table_reduce(ui, 10, m, &state, o).error == CUI_TABLE_INVALID);
    cui_end_frame(ui);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void spans(void) {
    float widths[] = {80, 120, 40}, out = 17;
    assert(cui_table_span_width(widths, 3, 0, 2, &out) && out == 200);
    out = 17;
    assert(!cui_table_span_width(widths, 3, SIZE_MAX, 2, &out) && out == 17);
    assert(!cui_table_span_width(widths, 3, 2, SIZE_MAX, &out) && out == 17);
    widths[1] = NAN;
    assert(!cui_table_span_width(widths, 3, 0, 2, &out) && out == 17);
    widths[1] = INFINITY;
    assert(!cui_table_span_width(widths, 3, 0, 2, &out));
}
static size_t rendered;
static cui_str label(void *data, size_t row, cui_id column) {
    (void)data;
    (void)row;
    (void)column;
    return cui_string("Accessible value");
}
#ifndef CUI_TABLE_BASE_ONLY
static void sort_header_graphics(void) {
    cui_context *ui = cui_create((cui_config){.width = 300, .height = 200});
    cui_table_model *model = cui_table_create(1);
    cui_table_row row = {.key = 1};
    cui_table_column column = {.key = 20, .label = {"Name", 4}, .width = 150, .sortable = true};
    cui_table_state state = {.sort_column = 20};
    cui_theme theme = cui_theme_light();
    assert(ui && model && cui_table_bind(model, &row, 1, &column, 1) == CUI_TABLE_OK);
    for (unsigned sort = 0; sort < 3; sort++) {
        state.sort = (cui_table_sort)sort;
        assert(cui_begin_frame(ui, 300, 200, .016f));
        assert(cui_data_table(ui, 10, &theme, model, &state,
                              (cui_table_options){.width = 200, .height = 160, .header_height = 32},
                              label, NULL, NULL)
                   .error == CUI_TABLE_OK);
        cui_draw_list draw = cui_end_frame(ui);
        cui_rect header = cui_bounds(ui, cui_table_header_id(10, 20));
        unsigned images = 0;
        assert(header.h == 32);
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *c = &draw.commands[i];
            assert(c->type != CUI_DRAW_TEXT || c->text.length != 1 ||
                   (c->text.data[0] != '^' && c->text.data[0] != 'v'));
            if (c->type == CUI_DRAW_IMAGE) {
                images++;
                assert(cui_bitmap_valid(c->bitmap.bitmap));
                assert(c->bounds.x >= header.x && c->bounds.x + c->bounds.w <= header.x + header.w);
                assert(fabsf(c->bounds.y + c->bounds.h / 2 - header.y - header.h / 2) < .5f);
            }
        }
        assert(images == 1);
        size_t count;
        const cui_semantic *semantics = cui_semantics(ui, &count);
        bool clickable = false;
        for (size_t i = 0; i < count; i++)
            if (semantics[i].id == cui_table_header_id(10, 20)) {
                clickable = true;
                assert(semantics[i].details.cursor == CUI_CURSOR_POINTER);
            }
        assert(clickable && cui_last_error(ui) == CUI_OK);
    }
    cui_table_destroy(model);
    cui_destroy(ui);
}

static void cell(cui_context *ui, const cui_theme *t, void *data, size_t row, cui_id column) {
    rendered++;
    cui_text(ui, label(data, row, column), t->font_size, t->text);
}
#endif
static cui_table_result scene(cui_context *ui, cui_table_model *m, cui_table_state *s,
                              cui_table_options o) {
    assert(cui_begin_frame(ui, 700, 500, .016f));
#ifdef CUI_TABLE_BASE_ONLY
    cui_table_result result = cui_base_data_table(ui, 10, m, s, o);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; i++) {
        cui_begin_box(ui, sem[i].id, (cui_box){.width = 100, .height = 20});
        cui_end_box(ui);
    }
    assert(cui_end_frame(ui).count == 0);
#else
    cui_theme t = cui_theme_dark();
    cui_table_result result = cui_data_table(ui, 10, &t, m, s, o, label, cell, NULL);
    assert(cui_end_frame(ui).count > 0);
#endif
    assert(result.error == CUI_TABLE_OK && cui_last_error(ui) == CUI_OK);
    return result;
}
static void key(cui_context *ui, cui_key k, unsigned mods) {
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = k, .modifiers = mods}));
}
static void sparse_row_window(void) {
    const size_t total = CUI_TABLE_WINDOW_ROW_LIMIT_V1, first = 62001;
    cui_table_model *model = cui_table_create(4);
    cui_context *ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256});
    assert(ui && model);
    cui_table_row rows[] = {
        {.key = 91, .label = {"First", 5}}, {0}, {.key = 92}, {.key = 93, .disabled = true}};
    cui_table_column column = {.key = 10, .width = 148};
    cui_table_row_window_v1 window = {
        .rows = rows, .logical_count = total, .first = first, .count = 4};
    assert(cui_table_bind_window_v1(model, window, &column, 1) == CUI_TABLE_OK);
    size_t index = 0;
    assert(cui_table_rows(model) == total && cui_table_row_index(model, 92, &index) &&
           index == first + 2);
    cui_table_row result_row = {.key = 800};
    assert(!cui_table_get_row(model, first - 1, &result_row) && result_row.key == 800);
    assert(!cui_table_get_row(model, first + 1, &result_row) && result_row.key == 800);
    assert(cui_table_get_row(model, first + 2, &result_row) && result_row.key == 92);
    cui_table_row replacement[] = {{.key = 15}, {.key = 15}};
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){replacement, total, 0, 2},
                                    &column, 1) == CUI_TABLE_DUPLICATE_KEY);
    replacement[1] = (cui_table_row){.disabled = true};
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){replacement, total, 0, 2},
                                    &column, 1) == CUI_TABLE_INVALID);
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){rows, total, total, 1},
                                    &column, 1) == CUI_TABLE_INVALID);
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){rows, total, first, 5},
                                    &column, 1) == CUI_TABLE_CAPACITY);
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){NULL, total + 1, 0, 0},
                                    &column, 1) == CUI_TABLE_CAPACITY);
    assert(cui_table_rows(model) == total && cui_table_row_index(model, 91, &index) &&
           index == first && !cui_table_row_index(model, 15, &index));

    cui_table_selection items[4];
    cui_table_state state = {
        .scroll_y = (float)(first - 1) * 32, .selection = items, .selection_capacity = 4};
    cui_table_options o = {.width = 220,
                           .height = 160,
                           .row_height = 32,
                           .row_header = true,
                           .multiple_selection = true,
                           .selection_mode = CUI_TABLE_SELECT_CELL,
                           .load_more = true,
                           .load_more_threshold = total};
    const cui_id first_cell = cui_table_cell_id(10, 91, 10),
                 other_cell = cui_table_cell_id(10, 92, 10);
    rendered = 0;
    cui_table_result frame = scene(ui, model, &state, o);
    assert(frame.rows.begin == first - 1 && frame.rows.end == first + 4 &&
           frame.rows.total == (float)total * 32 && !frame.load_more && state.cursor_row == 91);
    assert(!cui_table_capture_row_anchor(model, state.scroll_y, o).key);
    assert(cui_table_capture_row_anchor(model, state.scroll_y + 32, o).key == 91);
    size_t semantic_count;
    const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
    size_t cells = 0;
    for (size_t i = 0; i < semantic_count; ++i) {
        if (semantics[i].id == 10)
            assert(semantics[i].details.row_count == total);
        if (semantics[i].role == CUI_ROLE_GRIDCELL) {
            ++cells;
            size_t logical_index = semantics[i].id == first_cell ? first : first + 2;
            if (semantics[i].disabled)
                logical_index = first + 3;
            assert(semantics[i].details.row_index == logical_index + 1);
        }
    }
    assert(cells == 3);
#ifndef CUI_TABLE_BASE_ONLY
    assert(rendered == 3 && cui_bounds(ui, first_cell).y == 64 &&
           cui_bounds(ui, other_cell).y == 128);
#endif
    assert(cui_queue_accessibility_action(ui, first_cell, CUI_ACCESSIBILITY_ACTIVATE));
    frame = scene(ui, model, &state, o);
    assert(frame.activated_row == 91 && frame.activated_column == 10 && frame.selection_changed);
    assert(state.selection_count == 1 && state.row == 91 && items[0].row == 91);
    cui_focus(ui, first_cell);
    key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
    frame = scene(ui, model, &state, o);
    assert(state.cursor_row == 92 && cui_focused(ui) == other_cell);
    assert(!frame.selection_changed && state.selection_count == 1 && items[0].row == 91);

    assert(cui_queue_accessibility_action(ui, other_cell, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){NULL, total, 0, 0}, &column,
                                    1) == CUI_TABLE_OK);
    rendered = 0;
    frame = scene(ui, model, &state, o);
    assert(!frame.activated_row && !frame.selection_changed && state.row == 91 &&
           !state.cursor_row && !cui_focused(ui) && rendered == 0);
    assert(frame.rows.begin == first - 1 && !frame.load_more);
#ifndef CUI_TABLE_BASE_ONLY
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 30, .y = 120, .dy = -1}));
    frame = scene(ui, model, &state, o);
    assert(state.scroll_y == (float)(first - 1) * 32 + 48 && frame.rows.begin == first &&
           cui_event_consumed(ui, 0));
#endif
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){rows + 2, total, first + 2, 1},
                                    &column, 1) == CUI_TABLE_OK);
    scene(ui, model, &state, o);
    cui_focus(ui, other_cell);
    key(ui, CUI_KEY_ENTER, CUI_MOD_SHIFT);
    frame = scene(ui, model, &state, o);
    assert(frame.activated_row == 92 && !frame.selection_changed && items[0].row == 91);
    assert(cui_table_bind_window_v1(model, window, &column, 1) == CUI_TABLE_OK);
    frame = scene(ui, model, &state, o);
    assert(!frame.selection_changed && cui_table_is_selected(&state, o, 91, 10));
    assert(cui_table_bind(model, rows, 1, &column, 1) == CUI_TABLE_OK);
    frame = scene(ui, model, &state, o);
    assert(cui_table_rows(model) == 1 && frame.rows.begin == 0 && frame.load_more);
    cui_destroy(ui);
    cui_table_destroy(model);
}
static void window_focus_at(cui_table_model *model, size_t expected) {
    size_t index = SIZE_MAX;
    assert(cui_table_window_focus_index_v1(model, &index) == (expected != SIZE_MAX));
    assert(index == expected);
}

static void sparse_keyboard_focus(void) {
    enum { total = 100000, first = 62001 };
    cui_table_model *model = cui_table_create(3);
    cui_context *ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256});
    assert(ui && model);
    cui_table_column col = {.key = 20, .width = 120};
    cui_table_row rows[] = {{.key = 41}, {0}, {.key = 43}};
    const cui_table_row_window_v1 window = {rows, total, first, 3};
    assert(cui_table_bind_window_v1(model, window, &col, 1) == CUI_TABLE_OK);
    const cui_id grid = 10;
    const cui_id start = cui_table_cell_id(grid, 41, 20);
    const cui_id destination = cui_table_cell_id(grid, 42, 20);
    cui_table_state state = {.row = 41, .scroll_y = (float)first * 32};
    cui_table_options o = {.width = 200, .height = 160, .row_height = 32, .row_header = true};
    scene(ui, model, &state, o);
    cui_focus(ui, start);
    key(ui, CUI_KEY_DOWN, 0);
    key(ui, CUI_KEY_ENTER, 0);
    cui_table_result result = scene(ui, model, &state, o);
    window_focus_at(model, first + 1);
    assert(cui_focused(ui) == grid);
    assert(result.rows.begin == first + 1);
    assert(!result.selection_changed && !result.activated_row && state.row == 41);
    key(ui, CUI_KEY_ENTER, 0);
    result = scene(ui, model, &state, o);
    assert(cui_focused(ui) == grid && !result.activated_row);
    window_focus_at(model, first + 1);

    rows[1] = (cui_table_row){.key = 42};
    assert(cui_table_bind_window_v1(model, window, &col, 1) == CUI_TABLE_OK);
    key(ui, CUI_KEY_ENTER, 0);
    result = scene(ui, model, &state, o);
    assert(cui_focused(ui) == destination && state.cursor_row == 42 && state.row == 41);
    assert(!result.selection_changed && !result.activated_row);
    window_focus_at(model, SIZE_MAX);
    key(ui, CUI_KEY_ENTER, 0);
    result = scene(ui, model, &state, o);
    assert(result.activated_row == 42 && result.selection_changed && state.row == 42);
    key(ui, CUI_KEY_DOWN, 0);
    result = scene(ui, model, &state, o);
    assert(result.selection_changed && state.row == 43);

    key(ui, CUI_KEY_END, 0);
    result = scene(ui, model, &state, o);
    assert(result.rows.end == total && cui_focused(ui) == grid && state.row == 43);
    window_focus_at(model, total - 1);
    key(ui, CUI_KEY_HOME, 0);
    result = scene(ui, model, &state, o);
    assert(result.rows.begin == 0 && !result.selection_changed && state.row == 43);
    window_focus_at(model, 0);
    key(ui, CUI_KEY_ESCAPE, 0);
    result = scene(ui, model, &state, o);
    assert(!result.selection_changed && state.row == 43);
    window_focus_at(model, SIZE_MAX);

    key(ui, CUI_KEY_DOWN, 0);
    scene(ui, model, &state, o);
    window_focus_at(model, 0);
    cui_table_row disabled = {.key = 77, .disabled = true};
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){&disabled, total, 0, 1}, &col,
                                    1) == CUI_TABLE_OK);
    result = scene(ui, model, &state, o);
    assert(!result.selection_changed && !result.activated_row && cui_focused(ui) == grid);
    window_focus_at(model, SIZE_MAX);
    key(ui, CUI_KEY_DOWN, 0);
    scene(ui, model, &state, o);
    window_focus_at(model, 1);
    cui_focus(ui, 0);
    scene(ui, model, &state, o);
    window_focus_at(model, SIZE_MAX);
    key(ui, CUI_KEY_TAB, 0);
    scene(ui, model, &state, o);
    assert(cui_focused(ui) == grid);
    key(ui, CUI_KEY_END, 0);
    scene(ui, model, &state, o);
    window_focus_at(model, total - 1);
    cui_table_cancel_window_focus_v1(model);
    window_focus_at(model, SIZE_MAX);

    assert(cui_table_bind_window_v1(model, window, &col, 1) == CUI_TABLE_OK);
    state.scroll_y = (float)first * 32;
    scene(ui, model, &state, o);
    cui_focus(ui, cui_table_row_header_id(grid, 41));
    key(ui, CUI_KEY_PAGEDOWN, 0);
    scene(ui, model, &state, o);
    const size_t page_index = first + 5;
    window_focus_at(model, page_index);
    const cui_table_row page = {.key = 45};
    assert(cui_table_bind_window_v1(model, (cui_table_row_window_v1){&page, total, page_index, 1},
                                    &col, 1) == CUI_TABLE_OK);
    result = scene(ui, model, &state, o);
    assert(cui_focused(ui) == cui_table_row_header_id(grid, 45) && !result.selection_changed &&
           !result.selection_mode_requested && state.row == 43);
    key(ui, CUI_KEY_ENTER, 0);
    result = scene(ui, model, &state, o);
    assert(result.activated_row == 45 && result.selection_changed &&
           result.selection_mode_requested && state.row == 45);
    cui_destroy(ui);
    cui_table_destroy(model);
}

static void events(void) {
    cui_table_model *m = cui_table_create(10);
    cui_table_row rows[] = {{1, {"One", 3}, false},
                            {2, {"Two", 3}, true},
                            {3, {"Three", 5}, false},
                            {4, {"Four", 4}, false}};
    cui_table_column cols[] = {
        {.key = 10,
         .label = {"Name", 4},
         .width = 120,
         .resizable = true,
         .movable = true,
         .sortable = true},
        {.key = 20, .label = {"Disabled", 8}, .width = 100, .disabled = true, .movable = true},
        {.key = 30, .label = {"Value", 5}, .width = 100, .movable = true, .sortable = true}};
    assert(cui_table_bind(m, rows, 4, cols, 3) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 360, .height = 160, .selection_mode = CUI_TABLE_SELECT_CELL};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    assert(state.cursor_row == 1 && state.cursor_column == 10);
    cui_focus(ui, cui_table_cell_id(10, 1, 10));
    key(ui, CUI_KEY_DOWN, 0);
    key(ui, CUI_KEY_DOWN, 0);
    key(ui, CUI_KEY_RIGHT, 0);
    assert(scene(ui, m, &state, o).selection_changed && state.row == 4 && state.column == 30);
    key(ui, CUI_KEY_HOME, 0);
    scene(ui, m, &state, o);
    assert(state.row == 4 && state.column == 10);
    key(ui, CUI_KEY_END, 0);
    scene(ui, m, &state, o);
    assert(state.row == 4 && state.column == 30);
    key(ui, CUI_KEY_ESCAPE, 0);
    assert(scene(ui, m, &state, o).selection_changed);
    assert(!state.row && !state.column && state.cursor_row == 4 && state.cursor_column == 30);
    key(ui, CUI_KEY_ESCAPE, 0);
    assert(!scene(ui, m, &state, o).selection_changed);
    key(ui, CUI_KEY_ENTER, 0);
    scene(ui, m, &state, o);
    key(ui, CUI_KEY_PAGEDOWN, 0);
    scene(ui, m, &state, o);
    assert(state.row == 4);
    key(ui, CUI_KEY_PAGEUP, 0);
    scene(ui, m, &state, o);
    assert(state.row == 1);
    o.manual_selection = true;
    key(ui, CUI_KEY_DOWN, 0);
    scene(ui, m, &state, o);
    assert(state.cursor_row == 3 && state.row == 1);
    o.manual_selection = false;
    o.disabled = true;
    key(ui, CUI_KEY_END, 0);
    key(ui, CUI_KEY_ESCAPE, 0);
    scene(ui, m, &state, o);
    assert(state.cursor_row == 3 && state.row == 1);
    o.disabled = false;
    cui_focus(ui, cui_table_header_id(10, 10));
    key(ui, CUI_KEY_ENTER, 0);
    assert(scene(ui, m, &state, o).sort_changed && state.sort == CUI_TABLE_SORT_ASCENDING);
    key(ui, CUI_KEY_ENTER, 0);
    scene(ui, m, &state, o);
    assert(state.sort == CUI_TABLE_SORT_DESCENDING);
    key(ui, CUI_KEY_ENTER, 0);
    scene(ui, m, &state, o);
    assert(state.sort == CUI_TABLE_SORT_DEFAULT);
    cols[2].sortable = true;
    key(ui, CUI_KEY_RIGHT, 0);
    key(ui, CUI_KEY_ENTER, 0);
    assert(scene(ui, m, &state, o).sort_changed && state.header_cursor == 30 &&
           state.sort_column == 30);
    cui_focus(ui, cui_table_header_id(10, 10));
    key(ui, CUI_KEY_RIGHT, CUI_MOD_CTRL);
    assert(scene(ui, m, &state, o).columns_changed && cols[1].key == 10);
    cui_focus(ui, cui_table_resize_id(10, 10));
    key(ui, CUI_KEY_RIGHT, 0);
    assert(scene(ui, m, &state, o).columns_changed && cols[1].width == 128);
    cui_rect target = cui_bounds(ui, cui_table_cell_id(10, 1, 10));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = target.x + 8,
                                           .y = target.y + 8,
                                           .pointer_button = CUI_POINTER_SECONDARY}));
    cui_table_result request = scene(ui, m, &state, o);
    assert(request.context_requested && request.context_row == 1 && request.context_column == 10 &&
           !request.selection_changed);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_table_cell_id(10, 3, 10)) {
            found = true;
            assert(sem[i].role == CUI_ROLE_GRIDCELL && sem[i].details.row_index == 3 &&
                   sem[i].details.column_index == 2 &&
                   sem[i].details.parent == cui_table_row_id(10, 3));
        }
    assert(found);
    cui_destroy(ui);
    cui_table_destroy(m);
}
#ifndef CUI_TABLE_BASE_ONLY
static void custom_header(cui_context *ui, const cui_theme *t, void *data, cui_id column) {
    (void)column;
    ((size_t *)data)[0]++;
    cui_text(ui, cui_string("Custom head"), t->font_size, t->text);
}
static void custom_row_header(cui_context *ui, const cui_theme *t, void *data, size_t row) {
    (void)row;
    ((size_t *)data)[1]++;
    cui_text(ui, cui_string("R"), t->font_size, t->text);
}
static void custom_placeholder(cui_context *ui, const cui_theme *t, void *data) {
    ((size_t *)data)[2]++;
    cui_text(ui, cui_string("Custom status"), t->font_size, t->muted);
}
static void custom_group(cui_context *ui, const cui_theme *t, void *data, size_t level,
                         size_t group, cui_str label, size_t span, float width) {
    size_t *counts = data;
    assert(level < 2 && group < 3 && label.length && span && width > 0);
    counts[0]++;
    cui_text(ui, label, t->font_size, t->text);
}
static void custom_whole_row(cui_context *ui, const cui_theme *t, void *data, size_t row) {
    size_t *counts = data;
    assert(row < 4);
    counts[1]++;
    cui_text(ui, cui_string("row"), t->font_size, t->muted);
}
static void custom_trailing(cui_context *ui, const cui_theme *t, void *data, bool header,
                            size_t row) {
    size_t *counts = data;
    assert(header || row < 4);
    counts[2]++;
    cui_text(ui, cui_string("+"), t->font_size, t->muted);
}
#endif
static void placeholders(void) {
    cui_table_model *m = cui_table_create(2);
    cui_table_row row = {.key = 1};
    cui_table_column cols[] = {{.key = 10, .label = {"First", 5}, .width = 100, .sortable = true},
                               {.key = 20, .label = {"Second", 6}, .width = 100}};
    assert(cui_table_bind(m, NULL, 0, cols, 2) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 240, .height = 96, .row_header = true, .load_more = true};
    size_t counters[3] = {0};
#ifndef CUI_TABLE_BASE_ONLY
    o.render_header = custom_header;
    o.render_row_header = custom_row_header;
    o.render_empty = custom_placeholder;
    o.render_loading = custom_placeholder;
    o.render_userdata = counters;
#endif
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    rendered = 0;
    assert(scene(ui, m, &state, o).load_more);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool status = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].role == CUI_ROLE_STATUS)
            status = !sem[i].details.busy;
    assert(status);
#ifndef CUI_TABLE_BASE_ONLY
    assert(counters[0] == 2 && counters[2] == 1 && rendered == 0);
#endif
    assert(cui_table_bind(m, &row, 1, cols, 2) == CUI_TABLE_OK);
    o.loading = true;
    cui_focus(ui, cui_table_header_id(10, 10));
    key(ui, CUI_KEY_ENTER, 0);
    cui_table_result result = scene(ui, m, &state, o);
    assert(!result.sort_changed && !result.load_more);
    sem = cui_semantics(ui, &n);
    assert(sem[0].details.busy);
    for (size_t i = 0; i < n; i++)
        assert(sem[i].role != CUI_ROLE_GRIDCELL && sem[i].role != CUI_ROLE_ROW);
    o.loading = false;
    scene(ui, m, &state, o);
#ifndef CUI_TABLE_BASE_ONLY
    assert(counters[0] == 6 && counters[1] == 1 && counters[2] == 2 && rendered == 2);
#else
    (void)counters;
#endif
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void multiple_selection(void) {
    cui_table_model *m = cui_table_create(4);
    cui_table_row rows[] = {{.key = 1}, {.key = 2, .disabled = true}, {.key = 3}, {.key = 4}};
    cui_table_column cols[] = {{.key = 10, .width = 100}, {.key = 20, .width = 100}};
    assert(cui_table_bind(m, rows, 4, cols, 2) == CUI_TABLE_OK);
    cui_table_selection buffer[8] = {0};
    cui_table_state state = {.selection = buffer, .selection_capacity = 8};
    cui_table_options o = {.width = 200,
                           .height = 160,
                           .selection_mode = CUI_TABLE_SELECT_CELL,
                           .multiple_selection = true};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    cui_focus(ui, cui_table_cell_id(10, 1, 10));
    key(ui, CUI_KEY_ENTER, 0);
    scene(ui, m, &state, o);
    assert(state.selection_count == 1 && cui_table_is_selected(&state, o, 1, 10));
    key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_SHIFT);
    scene(ui, m, &state, o);
    assert(state.selection_count == 4 && cui_table_is_selected(&state, o, 3, 20) &&
           !cui_table_is_selected(&state, o, 2, 10));
    key(ui, CUI_KEY_ENTER, CUI_MOD_CTRL);
    scene(ui, m, &state, o);
    assert(state.selection_count == 3 && !cui_table_is_selected(&state, o, 3, 20));
    key(ui, CUI_KEY_ENTER, CUI_MOD_CTRL);
    scene(ui, m, &state, o);
    assert(state.selection_count == 4 && cui_table_is_selected(&state, o, 3, 20));
    state.selection_capacity = 4;
    key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
    assert(cui_begin_frame(ui, 700, 500, .016f));
    cui_table_result result;
#ifdef CUI_TABLE_BASE_ONLY
    result = cui_base_data_table(ui, 10, m, &state, o);
#else
    cui_theme t = cui_theme_dark();
    result = cui_data_table(ui, 10, &t, m, &state, o, label, cell, NULL);
#endif
    cui_end_frame(ui);
    assert(result.error == CUI_TABLE_OK); /* Anchor changed by Ctrl toggle: two cells. */
    assert(state.selection_count == 2 && cui_table_is_selected(&state, o, 4, 20));
    state.selection_capacity = 1;
    state.selection_count = 1;
    state.anchor_row = 1;
    state.anchor_column = 10;
    cui_focus(ui, cui_table_cell_id(10, 4, 20));
    key(ui, CUI_KEY_HOME, CUI_MOD_SHIFT);
    assert(cui_begin_frame(ui, 700, 500, .016f));
#ifdef CUI_TABLE_BASE_ONLY
    result = cui_base_data_table(ui, 10, m, &state, o);
#else
    result = cui_data_table(ui, 10, &t, m, &state, o, label, cell, NULL);
#endif
    cui_end_frame(ui);
    assert(result.error == CUI_TABLE_CAPACITY && state.selection_count == 1);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n > 0 && sem[0].details.multiselectable);
    state.selection_capacity = 8;
    state.selection_count = 0;
    state.anchor_row = state.anchor_column = 0;
    o.selection_mode = CUI_TABLE_SELECT_ROW;
    scene(ui, m, &state, o);
    cui_focus(ui, cui_table_cell_id(10, 1, 10));
    key(ui, CUI_KEY_ENTER, 0);
    key(ui, CUI_KEY_END, CUI_MOD_SHIFT);
    scene(ui, m, &state, o);
    assert(state.selection_count == 3 && cui_table_is_selected(&state, o, 4, 20));
    state.anchor_row = 999;
    cui_focus(ui, cui_table_cell_id(10, 4, 20));
    key(ui, CUI_KEY_HOME, CUI_MOD_SHIFT);
    scene(ui, m, &state, o);
    assert(state.selection_count == 1 && cui_table_is_selected(&state, o, 1, 10));

    state.selection_count = 0;
    state.anchor_row = state.anchor_column = 0;
    o.selection_mode = CUI_TABLE_SELECT_COLUMN;
    scene(ui, m, &state, o);
    cui_focus(ui, cui_table_header_id(10, 10));
    key(ui, CUI_KEY_ENTER, 0);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_SHIFT);
    scene(ui, m, &state, o);
    assert(state.selection_count == 2 && cui_table_is_selected(&state, o, 4, 10) &&
           cui_table_is_selected(&state, o, 1, 20));
    key(ui, CUI_KEY_ESCAPE, 0);
    assert(scene(ui, m, &state, o).selection_changed);
    assert(state.selection_count == 0 && !state.row && !state.column && !state.anchor_row &&
           !state.anchor_column);
    key(ui, CUI_KEY_ESCAPE, 0);
    assert(!scene(ui, m, &state, o).selection_changed);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void row_headers(void) {
    cui_table_model *m = cui_table_create(4);
    cui_table_row rows[] = {{.key = 1}, {.key = 2, .disabled = true}, {.key = 3}, {.key = 4}};
    cui_table_column cols[] = {{.key = 10, .width = 100, .disabled = true},
                               {.key = 20, .width = 100, .disabled = true}};
    assert(cui_table_bind(m, rows, 4, cols, 2) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 240,
                           .height = 160,
                           .row_height = 32,
                           .selection_mode = CUI_TABLE_SELECT_CELL,
                           .row_header = true};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    cui_focus(ui, cui_table_row_header_id(10, 1));
    key(ui, CUI_KEY_ENTER, 0);
    cui_table_result result = scene(ui, m, &state, o);
    assert(result.selection_mode_requested &&
           result.requested_selection_mode == CUI_TABLE_SELECT_ROW && state.row == 1 &&
           state.column == 0);
    o.selection_mode = result.requested_selection_mode;
    key(ui, CUI_KEY_DOWN, 0);
    key(ui, CUI_KEY_DOWN, 0);
    result = scene(ui, m, &state, o);
    assert(result.selection_changed && state.row == 4 &&
           cui_focused(ui) == cui_table_row_header_id(10, 4));
#ifndef CUI_TABLE_BASE_ONLY
    assert(cui_bounds(ui, cui_table_row_header_id(10, 1)).x == 0 &&
           cui_bounds(ui, cui_table_cell_id(10, 1, 10)).x == 40);
#endif
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    bool disabled = false;
    for (size_t i = 0; i < count; i++)
        if (sem[i].id == cui_table_row_header_id(10, 2))
            disabled = sem[i].disabled && sem[i].role == CUI_ROLE_ROWHEADER &&
                       sem[i].details.parent == cui_table_row_id(10, 2);
    assert(disabled);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void scrollbars(void) {
    cui_table_model *m = cui_table_create(100);
    cui_table_row rows[100];
    for (size_t r = 0; r < 100; r++)
        rows[r] = (cui_table_row){.key = r + 1};
    cui_table_column cols[] = {
        {.key = 10, .width = 100}, {.key = 20, .width = 100}, {.key = 30, .width = 100}};
    assert(cui_table_bind(m, rows, 100, cols, 3) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 200, .height = 100, .row_height = 32, .scrollbars = true};
    cui_scroll_geometry geometry = cui_table_scroll_layout(m, o);
    assert(geometry.viewport.width == 190 && geometry.viewport.height == 90 &&
           geometry.maximum_x == 110 && geometry.maximum_y == 3110);
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    cui_focus(ui, cui_scrollbar_id(10, true));
    key(ui, CUI_KEY_END, 0);
    scene(ui, m, &state, o);
    assert(state.scroll_y == 3110);
    key(ui, CUI_KEY_HOME, 0);
    scene(ui, m, &state, o);
    assert(state.scroll_y == 0);
    cui_focus(ui, cui_scrollbar_id(10, false));
    key(ui, CUI_KEY_END, 0);
    scene(ui, m, &state, o);
    assert(state.scroll_x == 110);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_scrollbar_id(10, true))
            found = sem[i].role == CUI_ROLE_SCROLLBAR && sem[i].details.maximum == 3110 &&
                    sem[i].details.controls == 10;
    assert(found);
#ifndef CUI_TABLE_BASE_ONLY
    cui_rect track = cui_bounds(ui, cui_scrollbar_id(10, true));
    assert(track.x == 190 && track.y == 32 && track.w == 10 && track.h == 90);
    float x = track.x + 5, y = track.y + 3;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y + 39}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y + 39}));
    scene(ui, m, &state, o);
    assert(fabsf(state.scroll_y - 1555) < .01f && !state.scrollbar.dragging_y);
#endif
    cui_destroy(ui);
    cui_table_destroy(m);
}
#ifndef CUI_TABLE_BASE_ONLY
static void padding_header_probe(cui_context *ui, const cui_theme *theme, void *user,
                                 cui_id column) {
    (void)theme;
    (void)user;
    cui_begin_box(ui, 100 + column, (cui_box){.width = 4, .height = 4});
    cui_end_box(ui);
}
static void padding_cell_probe(cui_context *ui, const cui_theme *theme, void *user, size_t row,
                               cui_id column) {
    (void)theme;
    (void)user;
    assert(row == 0);
    cui_begin_box(ui, 200 + column, (cui_box){.width = 4, .height = 4});
    cui_end_box(ui);
}
static cui_draw_list padding_frame(cui_context *ui, cui_table_model *m, cui_table_state *s) {
    assert(cui_begin_frame(ui, 300, 160, .016f));
    cui_theme theme = cui_theme_light();
    cui_table_options options = {.width = 280,
                                 .height = 64,
                                 .header_height = 32,
                                 .row_height = 32,
                                 .render_header = padding_header_probe};
    cui_table_result frame =
        cui_data_table(ui, 10, &theme, m, s, options, label, padding_cell_probe, NULL);
    assert(frame.error == CUI_TABLE_OK && frame.rows.begin == 0 && frame.rows.end == 1 &&
           frame.columns.begin == 0 && frame.columns.end == 2);
    cui_draw_list draw = cui_end_frame(ui);
    assert(draw.count && cui_last_error(ui) == CUI_OK);
    return draw;
}
static void column_padding_geometry(void) {
    cui_context *ui = cui_create((cui_config){.width = 300, .height = 160});
    cui_table_model *m = cui_table_create(1);
    cui_table_row row = {.key = 1};
    cui_table_column cols[] = {
        {.key = 10, .width = 80, .sortable = true, .resizable = true},
        {.key = 20, .width = 60, .align = CUI_TABLE_ALIGN_RIGHT},
    };
    cui_table_state state = {0};
    assert(ui && m && cui_table_bind(m, &row, 1, cols, 2) == CUI_TABLE_OK);
    padding_frame(ui, m, &state);
    const cui_id heading_id = cui_table_header_id(10, 10);
    const cui_id cell_id = cui_table_cell_id(10, 1, 10);
    const cui_id grip_id = cui_table_resize_id(10, 10);
    const cui_rect default_cell = cui_bounds(ui, cell_id);
    assert(cui_bounds(ui, 110).x == 4 && cui_bounds(ui, 210).x == 4);
    assert(cui_bounds(ui, 220).x == 132);
    assert(cui_table_set_column_padding(
        m, 10, &(cui_border_edges){.left = 12, .right = 6, .top = 2, .bottom = 10}));
    assert(cui_table_set_column_padding(m, 20, &(cui_border_edges){0}));
    cui_draw_list draw = padding_frame(ui, m, &state);
    cui_rect heading = cui_bounds(ui, heading_id), cell = cui_bounds(ui, cell_id);
    cui_rect grip = cui_bounds(ui, grip_id);
    assert(heading.w == 80 && heading.h == 32);
    assert(cell.x == default_cell.x && cell.y == default_cell.y && cell.w == default_cell.w &&
           cell.h == default_cell.h);
    assert(cui_bounds(ui, 110).x == heading.x + 12 && cui_bounds(ui, 110).y == heading.y + 10);
    assert(cui_bounds(ui, 210).x == cell.x + 12 && cui_bounds(ui, 210).y == cell.y + 10);
    assert(cui_bounds(ui, 120).x == 136 && cui_bounds(ui, 220).x == 136);
    assert(grip.x == heading.x + heading.w - 6 - 8 && grip.w == 8 && grip.h == 20);
    unsigned icons = 0;
    for (size_t i = 0; i < draw.count; i++) {
        if (draw.commands[i].type == CUI_DRAW_IMAGE) {
            cui_rect icon = draw.commands[i].bounds;
            assert(icon.x > cui_bounds(ui, 110).x && icon.x + icon.w <= grip.x);
            assert(icon.y >= heading.y && icon.y + icon.h <= heading.y + heading.h);
            ++icons;
        }
    }
    assert(icons == 1);

    cui_rect probe = cui_bounds(ui, 110);
    cui_event click = {.type = CUI_EVENT_POINTER_DOWN, .x = probe.x + 2, .y = probe.y + 2};
    assert(cui_queue_event(ui, click));
    click.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, click));
    padding_frame(ui, m, &state);
    assert(state.sort_column == 10 && state.sort == CUI_TABLE_SORT_ASCENDING);

    /* Large insets shrink to the available size while the column keeps its box. */
    assert(cui_table_resize(m, 10, 36));
    assert(cui_table_set_column_padding(
        m, 10, &(cui_border_edges){.left = 4096, .right = 4096, .top = 4096, .bottom = 4096}));
    padding_frame(ui, m, &state);
    heading = cui_bounds(ui, heading_id);
    cell = cui_bounds(ui, cell_id);
    grip = cui_bounds(ui, grip_id);
    assert(heading.w == 36 && cell.w == 36 && heading.h == 32 && cell.h == 32);
    assert(grip.w == 8 && grip.h >= 16 && grip.x + grip.w <= heading.x + heading.w);
    assert(cui_bounds(ui, 210).x > cell.x && cui_bounds(ui, 210).x < cell.x + cell.w);

    assert(cui_table_set_column_padding(m, 10, NULL));
    padding_frame(ui, m, &state);
    assert(cui_bounds(ui, 110).x == 4 && cui_bounds(ui, 210).x == 4);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void scoped_immediate_data_table(void) {
    cui_table_model *model = cui_table_create(1);
    cui_table_row rows[] = {{.key = 1, .label = {"Cell", 4}}};
    cui_table_column columns[] = {{.key = 10, .label = {"Heading", 7}, .width = 200}};
    assert(cui_table_bind(model, rows, 1, columns, 1) == CUI_TABLE_OK);
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 240});
    const cui_theme theme = cui_theme_dark();
    const cui_table_options options = {
        .width = 200, .height = 100, .row_height = 34, .header_height = 43};
    cui_table_state state = {0};
    assert(cui_begin_frame(ui, 400, 240, .016f));
    cui_begin_box(ui, 0, (cui_box){.width = 400, .height = 240});
    assert(cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){
                .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
                          CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_WEIGHT,
                .font_size = 21,
                .line_height = 42,
                .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_BOLD},
            }));
    assert(cui_data_table(ui, 10, &theme, model, &state, options, NULL, NULL, NULL).error ==
           CUI_TABLE_OK);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_bounds(ui, cui_table_header_id(10, 10)).h == 43);
    assert(cui_bounds(ui, cui_table_cell_id(10, 1, 10)).h == 34);
    size_t labels = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if (command->type == CUI_DRAW_TEXT) {
            assert(command->font_size == 21 && command->bounds.h == 42 &&
                   command->text_style.family == 7 &&
                   command->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
            ++labels;
        }
    }
    assert(labels == 2);
    cui_destroy(ui);
    cui_table_destroy(model);
}

static void composed_data_table(void) {
    cui_table_model *m = cui_table_create(4);
    cui_table_row rows[] = {{.key = 1}, {.key = 2}, {.key = 3}, {.key = 4}};
    cui_table_column cols[] = {{.key = 10, .label = {"A", 1}, .width = 80},
                               {.key = 20, .label = {"B", 1}, .width = 90},
                               {.key = 30, .label = {"C", 1}, .width = 100}};
    assert(cui_table_bind(m, rows, 4, cols, 3) == CUI_TABLE_OK);
    const cui_table_column_group level0[] = {{{"Identity", 8}, 1}, {{"Metrics", 7}, 2}};
    const cui_table_column_group level1[] = {
        {{"First", 5}, 1}, {{"Second", 6}, 1}, {{"Third", 5}, 1}};
    const cui_table_group_row groups[] = {{level0, 2}, {level1, 3}};
    size_t counts[3] = {0};
    cui_table_options o = {.width = 220,
                           .height = 64,
                           .row_height = 32,
                           .header_height = 24,
                           .group_headers = groups,
                           .group_header_count = 2,
                           .render_group_header = custom_group,
                           .render_row = custom_whole_row,
                           .render_trailing = custom_trailing,
                           .trailing_width = 18,
                           .render_userdata = counts};
    assert(cui_table_group_headers_valid(m, o));
    cui_table_state state = {.scroll_x = 68};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    assert(counts[0] == 5 && counts[1] == 2 && counts[2] == 5);
    assert(cui_bounds(ui, cui_table_group_header_id(10, 0, 1)).y == 0);
    assert(cui_bounds(ui, cui_table_header_id(10, 10)).y == 48);
    assert(cui_bounds(ui, cui_table_trailing_id(10, true, 0)).w == 18);
    assert(cui_bounds(ui, cui_table_trailing_id(10, false, 1)).w == 18);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool group_seen = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == cui_table_group_header_id(10, 0, 1))
            group_seen = sem[i].role == CUI_ROLE_COLUMNHEADER && sem[i].details.readonly &&
                         sem[i].details.column_index == 2;
    assert(group_seen);
    cui_table_column_group crossing[] = {{{"All", 3}, 3}};
    cui_table_group_row invalid[] = {{crossing, 1}};
    cols[0].fixed_left = true;
    assert(cui_table_bind(m, rows, 4, cols, 3) == CUI_TABLE_OK);
    o.group_headers = invalid;
    o.group_header_count = 1;
    assert(!cui_table_group_headers_valid(m, o));
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void static_tables(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t i = 0; i < 4; i++) {
        cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
        assert(ui);
        assert(cui_begin_frame(ui, 700, 500, .016f));
        float widths[] = {80, 120};
        cui_table_begin(ui, 1, &themes[i], 200);
        cui_table_begin_section(ui, 2, &themes[i], CUI_TABLE_SECTION_HEADER);
        cui_table_begin_row(ui, 3, &themes[i], 32, true);
        cui_table_begin_head_cell(ui, 4, 80, 32, CUI_TABLE_ALIGN_LEFT, cui_string("First"));
        cui_text(ui, cui_string("First"), themes[i].font_size, themes[i].text);
        cui_table_end(ui);
        cui_table_begin_head_cell(ui, 5, 120, 32, CUI_TABLE_ALIGN_RIGHT, cui_string("Second"));
        cui_text(ui, cui_string("Second"), themes[i].font_size, themes[i].text);
        cui_table_end(ui);
        cui_table_end(ui);
        cui_table_end(ui);
        cui_table_begin_section(ui, 6, &themes[i], CUI_TABLE_SECTION_BODY);
        cui_table_begin_row(ui, 7, &themes[i], 32, false);
        assert(cui_table_begin_cell_span(ui, 8, widths, 2, 0, 2, 32, CUI_TABLE_ALIGN_CENTER));
        cui_text(ui, cui_string("Spanning"), themes[i].font_size, themes[i].text);
        cui_table_end(ui);
        assert(!cui_table_begin_cell_span(ui, 9, widths, 2, 1, 2, 32, CUI_TABLE_ALIGN_LEFT));
        cui_table_end(ui);
        cui_table_end(ui);
        cui_table_begin_section(ui, 10, &themes[i], CUI_TABLE_SECTION_FOOTER);
        cui_table_begin_row(ui, 11, &themes[i], 32, false);
        cui_table_begin_cell(ui, 12, 200, 32, CUI_TABLE_ALIGN_RIGHT);
        cui_text(ui, cui_string("Total"), themes[i].font_size, themes[i].text);
        cui_table_end(ui);
        cui_table_end(ui);
        cui_table_end(ui);
        cui_table_caption(ui, 13, &themes[i], cui_string("Caption"));
        cui_table_end(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(list.count && cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 8).w == 200 && cui_bounds(ui, 8).y == 32 &&
               cui_bounds(ui, 13).y == 96);
        size_t n;
        const cui_semantic *sem = cui_semantics(ui, &n);
        /* Exercise static Table composition itself, independently of DataTable's reducer. */
        const cui_id ids[] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13};
        const cui_role roles[] = {CUI_ROLE_TABLE,        CUI_ROLE_ROWGROUP,     CUI_ROLE_ROW,
                                  CUI_ROLE_COLUMNHEADER, CUI_ROLE_COLUMNHEADER, CUI_ROLE_ROWGROUP,
                                  CUI_ROLE_ROW,          CUI_ROLE_CELL,         CUI_ROLE_ROWGROUP,
                                  CUI_ROLE_ROW,          CUI_ROLE_CELL,         CUI_ROLE_LABEL};
        for (size_t part = 0; part < sizeof ids / sizeof ids[0]; part++) {
            unsigned found = 0;
            for (size_t j = 0; j < n; j++) {
                if (sem[j].id != ids[part])
                    continue;
                ++found;
                assert(sem[j].role == roles[part] && sem[j].tab_index == -1);
                if (sem[j].id == 4 || sem[j].id == 5)
                    assert(sem[j].details.readonly);
                if (sem[j].id == 10)
                    assert(sem[j].name.length == sizeof("Table footer") - 1 &&
                           !memcmp(sem[j].name.data, "Table footer", sizeof("Table footer") - 1));
            }
            assert(found == 1);
        }
        assert(cui_bounds(ui, 12).y == 64 && cui_bounds(ui, 12).w == 200);
        bool header = false;
        for (size_t j = 0; j < list.count; j++)
            if (list.commands[j].type == CUI_DRAW_RECT && list.commands[j].bounds.y == 0 &&
                list.commands[j].color.r == themes[i].background.r &&
                list.commands[j].color.g == themes[i].background.g)
                header = true;
        assert(header);
        cui_destroy(ui);
    }
}
static void pointer_resize(void) {
    cui_table_model *m = cui_table_create(1);
    cui_table_row row = {1, {"One", 3}, false};
    cui_table_column col = {.key = 10,
                            .label = {"Name", 4},
                            .width = 120,
                            .minimum = 80,
                            .maximum = 150,
                            .resizable = true,
                            .sortable = true};
    assert(cui_table_bind(m, &row, 1, &col, 1) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 200, .height = 100};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    cui_rect grip = cui_bounds(ui, cui_table_resize_id(10, 10));
    float x = grip.x + 4, y = grip.y + 4;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x + 80, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x + 80, .y = y}));
    assert(scene(ui, m, &state, o).columns_changed && col.width == 150 && !state.resizing);
    scene(ui, m, &state, o);
    grip = cui_bounds(ui, cui_table_resize_id(10, 10));
    x = grip.x + 4;
    y = grip.y + 4;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = x,
                                           .y = y,
                                           .pointer_button = CUI_POINTER_SECONDARY}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x - 80, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = x - 80,
                                           .y = y,
                                           .pointer_button = CUI_POINTER_SECONDARY}));
    assert(!scene(ui, m, &state, o).columns_changed && col.width == 150);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void drag_columns(void) {
    cui_table_model *m = cui_table_create(1);
    cui_table_row row = {.key = 1};
    cui_table_column cols[] = {
        {.key = 10, .label = {"First", 5}, .width = 100, .movable = true, .sortable = true},
        {.key = 20, .label = {"Middle", 6}, .width = 100, .movable = true},
        {.key = 30, .label = {"Last", 4}, .width = 100, .movable = true}};
    assert(cui_table_bind(m, &row, 1, cols, 3) == CUI_TABLE_OK);
    cui_table_state state = {0};
    cui_table_options o = {.width = 300, .height = 64};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 40, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 280, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 280, .y = 16}));
    cui_table_result result = scene(ui, m, &state, o);
    assert(result.columns_changed && !result.sort_changed && cols[2].key == 10 && !state.dragging);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 40, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 280, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
    assert(!scene(ui, m, &state, o).columns_changed && !state.dragging);
    cols[0].fixed_left = true;
    assert(cui_table_bind(m, &row, 1, cols, 3) == CUI_TABLE_OK);
    scene(ui, m, &state, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 40, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 280, .y = 16}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 280, .y = 16}));
    assert(!scene(ui, m, &state, o).columns_changed && cols[0].key == 20);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void pinned_geometry(void) {
    cui_table_model *m = cui_table_create(1);
    cui_table_row row = {.key = 1, .label = {"Row", 3}};
    cui_table_column cols[] = {
        {.key = 10, .label = {"Pinned", 6}, .width = 100, .fixed_left = true, .movable = true},
        {.key = 20, .label = {"Scroll", 6}, .width = 100, .movable = true},
        {.key = 30, .label = {"Last", 4}, .width = 100, .movable = true}};
    assert(cui_table_bind(m, &row, 1, cols, 3) == CUI_TABLE_OK);
    assert(cui_table_fixed_columns(m) == 1 && cui_table_fixed_width(m) == 100);
    assert(!cui_table_move_column(m, 10, 1) && !cui_table_move_column(m, 20, 0));
    cui_table_state state = {.scroll_x = 50};
    cui_table_options o = {
        .width = 250, .height = 64, .row_height = 32, .selection_mode = CUI_TABLE_SELECT_CELL};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    scene(ui, m, &state, o);
    assert(cui_bounds(ui, cui_table_cell_id(10, 1, 10)).x == 0);
    assert(cui_bounds(ui, cui_table_cell_id(10, 1, 20)).x == 50);
    assert(cui_bounds(ui, cui_table_header_id(10, 10)).x == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 75, .y = 40}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 75, .y = 40}));
    cui_table_result result = scene(ui, m, &state, o);
    assert(result.activated_column == 10 && state.column == 10);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 125, .y = 40}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 125, .y = 40}));
    result = scene(ui, m, &state, o);
    assert(result.activated_column == 20 && state.column == 20);
    state.scroll_x = 0;
    scene(ui, m, &state, o);
    cui_focus(ui, cui_table_cell_id(10, 1, 10));
    key(ui, CUI_KEY_RIGHT, 0);
    key(ui, CUI_KEY_RIGHT, 0);
    scene(ui, m, &state, o);
    assert(state.cursor_column == 30 && state.scroll_x == 50 &&
           cui_bounds(ui, cui_table_cell_id(10, 1, 10)).x == 0);
    cols[0].fixed_left = false;
    cols[1].fixed_left = true;
    assert(cui_table_bind(m, &row, 1, cols, 3) == CUI_TABLE_INVALID);
    cols[0].fixed_left = true;
    cols[1].fixed_left = false;
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void horizontal_virtualization(void) {
    cui_table_model *m = cui_table_create(3);
    cui_table_row rows[] = {{.key = 1}, {.key = 2}, {.key = 3}};
    cui_table_column cols[100];
    for (size_t c = 0; c < 100; c++)
        cols[c] = (cui_table_column){.key = c + 1, .width = 100, .label = {"Column", 6}};
    assert(cui_table_bind(m, rows, 3, cols, 100) == CUI_TABLE_OK);
    cui_table_state state = {
        .scroll_x = 4505, .sort_column = 91, .sort = CUI_TABLE_SORT_DESCENDING};
    cui_table_options o = {.width = 200, .height = 96, .row_height = 32, .column_overscan = 1};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    rendered = 0;
    scene(ui, m, &state, o);
    assert(rendered == 15);
    cui_rect rect = cui_bounds(ui, cui_table_cell_id(10, 1, 46));
    assert(rect.x == -5);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    assert(count == 25);
    assert(sem[0].details.scrollable && sem[0].details.column_count == 100 &&
           sem[0].details.scroll_max_x == 9800);
    assert(sem[0].role == CUI_ROLE_GRID && sem[0].value == CUI_TABLE_SORT_DESCENDING);
    const cui_id sorted = cui_table_header_id(10, 91);
    for (size_t i = 1; i < count; ++i)
        assert(sem[i].id != sorted && (sem[i].role != CUI_ROLE_COLUMNHEADER || !sem[i].value));
    cui_focus(ui, cui_table_cell_id(10, 1, 46));
    key(ui, CUI_KEY_RIGHT, 0);
    key(ui, CUI_KEY_RIGHT, 0);
    scene(ui, m, &state, o);
    assert(state.cursor_column == 48 && state.scroll_x == 4600);
    cui_focus(ui, 0);
    state.scroll_x = 8900;
    scene(ui, m, &state, o);
    sem = cui_semantics(ui, &count);
    assert(sem[0].value == CUI_TABLE_SORT_DESCENDING);
    bool found_sorted = false;
    for (size_t i = 1; i < count; ++i)
        if (sem[i].id == sorted) {
            assert(sem[i].role == CUI_ROLE_COLUMNHEADER &&
                   sem[i].value == CUI_TABLE_SORT_DESCENDING);
            found_sorted = true;
        }
    assert(found_sorted);
    state.sort_column = 105;
    scene(ui, m, &state, o);
    sem = cui_semantics(ui, &count);
    assert(sem[0].value == CUI_TABLE_SORT_DEFAULT);
    cui_destroy(ui);
    cui_table_destroy(m);
}
static void virtual_scene(void) {
    cui_table_model *m = cui_table_create(10000);
    cui_table_row *rows = calloc(10000, sizeof(*rows));
    assert(rows);
    for (size_t i = 0; i < 10000; i++)
        rows[i] = (cui_table_row){.key = i + 1, .label = {"Value", 5}};
    cui_table_column cols[] = {{.key = 10, .label = {"Header", 6}, .width = 100},
                               {.key = 20, .label = {"Other", 5}, .width = 100}};
    assert(cui_table_bind(m, rows, 10000, cols, 2) == CUI_TABLE_OK);
    cui_table_state s = {.scroll_y = 160005};
    cui_table_options o = {.width = 200, .height = 240, .row_height = 32, .overscan = 2};
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    rendered = 0;
    scene(ui, m, &s, o);
    assert(rendered == 24);
    cui_rect first = cui_bounds(ui, cui_table_cell_id(10, 5001, 10));
    assert(fabsf(first.y - 27) < .01f);
    cui_focus(ui, cui_table_cell_id(10, 5001, 10));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 10, .y = 100}));
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 10, .y = 100, .dy = -100, .scroll_precise = true}));
    scene(ui, m, &s, o);
    assert(s.scroll_y == 160105);
    s.scroll_y = 160005;
    scene(ui, m, &s, o);
    cui_rect header = cui_bounds(ui, cui_table_header_id(10, 10));
    assert(header.y == 0);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 40);
    bool label_seen = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].role == CUI_ROLE_GRIDCELL) {
            assert(sem[i].name.length == 16);
            label_seen = true;
        }
    assert(label_seen);
    cui_rect clipped = cui_bounds(ui, cui_table_cell_id(10, 4999, 10));
    assert(clipped.y < 0);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = clipped.x + 8, .y = clipped.y + 8}));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = clipped.x + 8, .y = clipped.y + 8}));
    assert(!scene(ui, m, &s, o).selection_changed);
    cui_destroy(ui);
    cui_table_destroy(m);
    free(rows);
}
#endif
#ifndef CUI_TABLE_BASE_ONLY
static void custom_row_backgrounds(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark()};
    cui_color colors[] = {{24, 72, 120, 255}, {40, 44, 52, 255}, {54, 60, 70, 255}};
    for (size_t theme = 0; theme < 2; theme++) {
        cui_begin_frame(ui, 400, 200, .016f);
        cui_table_begin(ui, 1, &themes[theme], 360);
        for (unsigned row = 0; row < 5; row++) {
            cui_table_begin_row_ex(
                ui, 10 + row, &themes[theme],
                (cui_table_row_options){.height = 30,
                                        .header = row == 0,
                                        .custom_background = true,
                                        .background = colors[row == 0 ? 0 : 1 + (row % 2)]});
            cui_table_begin_cell(ui, 100 + row, 360, 30, CUI_TABLE_ALIGN_LEFT);
            cui_text(ui, cui_string(row == 0 ? "Header" : "Body"), 16, themes[theme].text);
            cui_table_end(ui);
            cui_table_end(ui);
        }
        cui_table_end(ui);
        cui_draw_list draw = cui_end_frame(ui);
        unsigned rows = 0;
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type == CUI_DRAW_RECT && fabsf(cmd->bounds.h - 30) < .01f &&
                fabsf(cmd->bounds.w - 360) < .01f) {
                assert(rows < 5);
                const cui_color expected = colors[rows == 0 ? 0 : 1 + (rows % 2)];
                assert(!memcmp(&cmd->color, &expected, sizeof(expected)));
                rows++;
            }
        }
        assert(rows == 5 && cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
}
static void nested_wheel_frame(cui_context *ui, cui_table_model *model, cui_table_state *state,
                               cui_table_options options, cui_scroll_state *parent) {
    cui_theme theme = cui_theme_light();
    cui_scroll_options scroll = {.width = 350,
                                 .height = 250,
                                 .content_height = 600,
                                 .vertical = true,
                                 .hide_scrollbars = true};
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_scrollable_begin(ui, 99, &theme, parent, scroll));
    assert(cui_data_table(ui, 10, &theme, model, state, options, NULL, NULL, NULL).error ==
           CUI_TABLE_OK);
    cui_scrollable_end_ex(ui, 99, &theme, parent, scroll);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void accessibility_reveals_mounted_cells(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 1024});
    cui_table_model *model = cui_table_create(10);
    assert(ui && model);
    cui_table_row rows[10];
    for (size_t r = 0; r < 10; ++r)
        rows[r] = (cui_table_row){.key = r + 1, .label = CUI_STR("Document")};
    cui_table_column columns[] = {
        {.key = 101, .label = CUI_STR("Name"), .width = 60, .fixed_left = true},
        {.key = 102, .label = CUI_STR("Size"), .width = 60},
        {.key = 103, .label = CUI_STR("Owner"), .width = 60},
        {.key = 104, .label = CUI_STR("Status"), .width = 60},
    };
    assert(cui_table_bind(model, rows, 10, columns, 4) == CUI_TABLE_OK);
    cui_table_options options = {.width = 190,
                                 .height = 90,
                                 .row_height = 30,
                                 .overscan = 2,
                                 .column_overscan = 2,
                                 .row_header = true,
                                 .row_header_width = 30,
                                 .selection_mode = CUI_TABLE_SELECT_CELL};
    cui_table_state state = {.row = 2, .column = 102};
    cui_id cell = cui_table_cell_id(10, 4, 103);
    cui_id row_header = cui_table_row_header_id(10, 4);
    cui_id pinned = cui_table_header_id(10, 101);
    cui_id header = cui_table_header_id(10, 104);
    (void)scene(ui, model, &state, options);
    cui_focus(ui, pinned);
    cui_rect bounds = cui_bounds(ui, cell);
    cui_rect body = cui_bounds(ui, cui_table_body_id(10));
    assert(bounds.x + bounds.w > body.x + body.w && bounds.y >= body.y + body.h);
    assert(!cui_accessibility_action_supported(ui, cui_table_cell_id(10, 10, 103),
                                               CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(!cui_accessibility_action_supported(ui, pinned, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_queue_accessibility_action(ui, cell, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    cui_table_result result = scene(ui, model, &state, options);
    assert(state.scroll_x == 0 && state.scroll_y == 0 && !result.selection_changed);
    assert(cui_event_target(ui, 0) == cell && cui_event_consumed(ui, 0) &&
           !cui_event_activation(ui, 0) && cui_get_redraw_schedule(ui).immediate);
    result = scene(ui, model, &state, options);
    assert(state.scroll_x == 20 && state.scroll_y == 30);
    assert(result.visible_rows_changed && !result.selection_changed && !result.sort_changed);
    bounds = cui_bounds(ui, cell);
    assert(bounds.x + bounds.w == body.x + body.w && bounds.y + bounds.h == body.y + body.h);
    assert(cui_focused(ui) == pinned && state.row == 2 && state.column == 102);
    const float pin_x = cui_bounds(ui, pinned).x;

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, row_header,
                                                       CUI_ACCESSIBILITY_SCROLL_TOP_LEFT));
    (void)scene(ui, model, &state, options);
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 20 && state.scroll_y == 90);
    assert(cui_bounds(ui, row_header).y == body.y);

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, header,
                                                       CUI_ACCESSIBILITY_SCROLL_RIGHT_EDGE));
    (void)scene(ui, model, &state, options);
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 80 && state.scroll_y == 90 && cui_bounds(ui, pinned).x == pin_x);
    assert(cui_focused(ui) == pinned && state.row == 2 && state.column == 102);

    const cui_table_column_group headings[] = {
        {CUI_STR("Original"), 1}, {CUI_STR("Details"), 1}, {CUI_STR("Workflow"), 2}};
    const cui_table_group_row groups[] = {{headings, 3}};
    options.group_headers = groups;
    options.group_header_count = 1;
    (void)scene(ui, model, &state, options);
    cui_id group = cui_table_group_header_id(10, 0, 2);
    assert(
        cui_queue_accessibility_scroll_into_view_v1(ui, group, CUI_ACCESSIBILITY_SCROLL_LEFT_EDGE));
    (void)scene(ui, model, &state, options);
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 60 && state.scroll_y == 90 && cui_bounds(ui, pinned).x == pin_x);

    assert(
        cui_queue_accessibility_scroll_into_view_v1(ui, cell, CUI_ACCESSIBILITY_SCROLL_TOP_LEFT));
    (void)scene(ui, model, &state, options);
    state.scroll_x = 33;
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 33 && state.scroll_y == 90);

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, cell,
                                                       CUI_ACCESSIBILITY_SCROLL_BOTTOM_RIGHT));
    options.loading = true;
    (void)scene(ui, model, &state, options);
    assert(!cui_event_target(ui, 0) && cui_event_consumed(ui, 0));
    assert(!cui_accessibility_action_supported(ui, cell, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    options.loading = false;
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 33 && state.scroll_y == 90);

    cui_table_destroy(model);
    cui_destroy(ui);
}

static void wheel_units(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    cui_table_model *model = cui_table_create(40);
    assert(ui && model);
    cui_table_row rows[40];
    for (size_t r = 0; r < 40; ++r)
        rows[r] = (cui_table_row){.key = r + 1, .label = cui_string("Inbox message")};
    cui_table_column columns[] = {{.key = 101, .label = cui_string("Sender"), .width = 140},
                                  {.key = 102, .label = cui_string("Subject"), .width = 260}};
    assert(cui_table_bind(model, rows, 40, columns, 2) == CUI_TABLE_OK);
    cui_table_options options = {.width = 240, .height = 128, .row_height = 32};
    cui_table_state state = {0};
    (void)scene(ui, model, &state, options);
    cui_event scroll = {.type = CUI_EVENT_SCROLL, .x = 12, .y = 85, .dy = -1};
    assert(cui_queue_event(ui, scroll));
    cui_table_result result = scene(ui, model, &state, options);
    assert(state.scroll_y == 48 && state.scroll_x == 0);
    assert(result.rows.begin == 1 && cui_event_consumed(ui, 0));

    scroll.scroll_precise = true;
    scroll.dx = -6.5f;
    scroll.dy = -3.25f;
    assert(cui_queue_event(ui, scroll));
    (void)scene(ui, model, &state, options);
    assert(state.scroll_y == 51.25f && state.scroll_x == 6.5f && cui_event_consumed(ui, 0));

    scroll = (cui_event){.type = CUI_EVENT_SCROLL, .x = 12, .y = 16, .dx = -2, .dy = -1};
    assert(cui_queue_event(ui, scroll));
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 102.5f && state.scroll_y == 51.25f && cui_event_consumed(ui, 0));

    options.disabled = true;
    assert(cui_queue_event(ui, scroll));
    (void)scene(ui, model, &state, options);
    assert(state.scroll_x == 102.5f && state.scroll_y == 51.25f && !cui_event_consumed(ui, 0));

    options.disabled = false;
    cui_scroll_state parent = {0};
    const float limit = 40 * options.row_height - options.height;
    state.scroll_y = limit - 20;
    nested_wheel_frame(ui, model, &state, options, &parent);
    scroll = (cui_event){.type = CUI_EVENT_SCROLL, .x = 12, .y = 85, .dy = -1};
    assert(cui_queue_event(ui, scroll) && cui_queue_event(ui, scroll));
    nested_wheel_frame(ui, model, &state, options, &parent);
    assert(state.scroll_y == limit && parent.y == 48);
    assert(cui_event_target(ui, 0) == cui_table_body_id(10) && cui_event_consumed(ui, 0));
    assert(cui_event_target(ui, 1) == 99 && cui_event_consumed(ui, 1));

    cui_table_destroy(model);
    cui_destroy(ui);
}
#endif
int main(void) {
#ifndef CUI_TABLE_BASE_ONLY
    custom_row_backgrounds();
#endif
    defaults();
    column_padding_configuration();
    models();
    row_anchors();
    sparse_row_window();
    sparse_keyboard_focus();
    spans();
    columns_and_loading();
    events();
    multiple_selection();
    placeholders();
    row_headers();
    scrollbars();
#ifndef CUI_TABLE_BASE_ONLY
    column_padding_geometry();
    composed_data_table();
    scoped_immediate_data_table();
    sort_header_graphics();
    static_tables();
    virtual_scene();
    accessibility_reveals_mounted_cells();
    wheel_units();
    pointer_resize();
    horizontal_virtualization();
    pinned_geometry();
    drag_columns();
#else
    (void)rendered;
    (void)label;
#endif
    return 0;
}
