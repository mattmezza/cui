/* SPDX-License-Identifier: MIT */
#include "cui/cui_multiline_events.h"
#include "cui/cui_scroll.h"
#include "cui/cui_textarea.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static cui_draw_list drawing;
static cui_textarea_result frame_in_panel(cui_context *ui, cui_edit *edit,
                                          cui_textarea_state *state, cui_textarea_options options,
                                          float panel_width) {
    cui_theme theme = cui_theme_light();
    theme.caret = (cui_color){17, 91, 203, 255};
    assert(cui_begin_frame(ui, panel_width > 0 ? 600 : 400, 300, .016f));
    if (panel_width > 0)
        cui_begin_box(ui, 20,
                      (cui_box){.width = panel_width,
                                .fixed_width = true,
                                .custom_padding = true,
                                .padding_edges = {.left = 7, .right = 13}});
    cui_textarea_result result =
        cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, state, options);
    if (panel_width > 0)
        cui_end_box(ui);
    drawing = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static cui_textarea_result frame(cui_context *ui, cui_edit *edit, cui_textarea_state *state,
                                 cui_textarea_options options) {
    return frame_in_panel(ui, edit, state, options, 0);
}
static cui_edit *editor(char *buffer, size_t capacity) {
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = buffer,
                                                       .capacity = capacity,
                                                       .multiline = true,
                                                       .history_bytes = 8192,
                                                       .max_history_steps = 32});
    assert(edit);
    return edit;
}
static void key(cui_context *ui, cui_key key, unsigned modifiers) {
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key, .modifiers = modifiers}));
}
static void text(cui_context *ui, const char *string) {
    cui_event event = {.type = CUI_EVENT_TEXT};
    assert(strlen(string) < sizeof(event.text));
    memcpy(event.text, string, strlen(string) + 1);
    assert(cui_queue_event(ui, event));
}
static void test_host_text_range_replacement(void) {
    cui_context *ui = cui_create((cui_config){0});
    char buffer[64] = "A\r\n👩‍💻\nZ";
    const size_t end = strlen(buffer) - 1;
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    cui_textarea_options options = {.width = 170, .rows = 2};
    assert(ui && cui_set_text_input_value_capacity_v1(ui, sizeof buffer));
    assert(cui_textarea_state_init(&state, lines, 16));
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    frame(ui, edit, &state, options);
    cui_text_input_state owner;
    assert(cui_get_text_input_config(ui, &owner) && owner.owner == 10);
    assert(!cui_queue_accessibility_text_replace_range_v1(ui, owner.generation, 10, 2, end,
                                                          (cui_str){0}));
    assert(cui_queue_accessibility_text_replace_range_v1(ui, owner.generation, 10, 1, end,
                                                         cui_string("\né\n")));
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "A\né\nZ"));
    cui_text_input_value_v1 value;
    assert(cui_get_text_input_value_v1(ui, &value) && value.anchor == 5 && value.cursor == 5);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "A\r\n👩‍💻\nZ"));
    assert(cui_edit_replace_range(edit, 0, strlen(buffer), cui_string("A\n\xcc\x81Z")) ==
           CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    assert(cui_queue_accessibility_text_replace_range_v1(ui, owner.generation, 10, 1, 2,
                                                         (cui_str){0}));
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "A\xcc\x81Z"));
    assert(cui_get_text_input_value_v1(ui, &value) && value.anchor == 3 && value.cursor == 3);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "A\n\xcc\x81Z"));
    key(ui, CUI_KEY_Y, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "A\xcc\x81Z"));
    assert(cui_get_text_input_value_v1(ui, &value) && value.anchor == 3 && value.cursor == 3);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_host_text_selection(void) {
    cui_context *ui = cui_create((cui_config){0});
    char buffer[128] = "A\n👩‍💻\nNotes\n";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    cui_textarea_options options = {.width = 170, .rows = 1};
    assert(ui && cui_set_text_input_value_capacity_v1(ui, sizeof buffer));
    assert(cui_textarea_state_init(&state, lines, 16));
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 0, 0) == CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    cui_text_input_state owner;
    assert(cui_get_text_input_config(ui, &owner) && owner.owner == 10);
    /* Endpoints inside an emoji cluster are unusable even at UTF-8 scalar edges. */
    assert(!cui_queue_text_input_selection_v1(ui, owner.generation, 10, 6, 2));
    assert(cui_queue_text_input_selection_v1(ui, owner.generation, 10, 2, 16));
    cui_textarea_result moved = frame(ui, edit, &state, options);
    assert(moved.selection_changed && !moved.changed && state.scroll_y > 0);
    cui_text_input_value_v1 value;
    assert(cui_get_text_input_value_v1(ui, &value) && value.anchor == 2 && value.cursor == 16);
    assert(cui_edit_select(edit, 0, 1) == CUI_EDIT_OK);
    text(ui, "Z");
    assert(cui_queue_text_input_selection_v1(ui, owner.generation, 10, 0, 13));
    assert(frame(ui, edit, &state, options).changed);
    assert(buffer[0] == 'Z' && cui_get_text_input_value_v1(ui, &value));
    assert(value.anchor == 1 && value.cursor == 1);
    options.readonly = true;
    assert(cui_queue_text_input_selection_v1(ui, owner.generation, 10, 0, 13));
    assert(!frame(ui, edit, &state, options).selection_changed);
    assert(!cui_get_text_input_value_v1(ui, &value));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_public_visual_lines(void) {
    cui_context *ui = cui_create((cui_config){0});
    char buffer[128] = "Alpha beta gamma delta epsilon zeta eta theta.\r\nEnd\n";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    cui_textarea_options options = {.width = -1, .rows = 4};
    assert(ui && cui_textarea_state_init(&state, lines, 32));
    frame_in_panel(ui, edit, &state, options, 144);
    cui_focus(ui, 10);
    frame_in_panel(ui, edit, &state, options, 144);
    const size_t *starts = NULL;
    size_t count = 0;
    assert(!cui_get_text_input_line_starts_v1(ui, &starts, &count) && !starts && !count);
    assert(cui_set_text_input_value_capacity_v1(ui, sizeof buffer));
    const size_t second_line = (size_t)(strstr(buffer, "End") - buffer);
    frame_in_panel(ui, edit, &state, options, 144);
    assert(cui_get_text_input_line_starts_v1(ui, &starts, &count));
    assert(count == state.count && count > 3 && starts[1] < second_line);
    for (size_t i = 0; i < count; ++i)
        assert(starts[i] == state.lines[i].start);
    frame_in_panel(ui, edit, &state, options, 500);
    assert(cui_get_text_input_line_starts_v1(ui, &starts, &count));
    assert(count == 3 && starts[0] == 0 && starts[1] == second_line && starts[2] == strlen(buffer));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START}));
    frame_in_panel(ui, edit, &state, options, 144);
    cui_text_input_value_v1 value;
    assert(cui_get_text_input_value_v1(ui, &value) && value.value.length == strlen(buffer));
    assert(!cui_get_text_input_line_starts_v1(ui, &starts, &count));
    assert(cui_set_text_input_value_capacity_v1(ui, 0));
    assert(!cui_get_text_input_line_starts_v1(ui, &starts, &count));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_metrics_and_layout(void) {
    cui_textarea_metrics metrics;
    assert(cui_textarea_measure(cui_textarea_default(), 16, &metrics));
    assert(metrics.font_size == 14 && metrics.line_height == 20 && metrics.padding_x == 10 &&
           metrics.padding_y == 8);
    assert(
        cui_textarea_measure((cui_textarea_options){.size = CUI_TEXTAREA_CUSTOM, .custom_size = 24},
                             16, &metrics) &&
        metrics.font_size == 21);
    assert(
        !cui_textarea_measure((cui_textarea_options){.size = CUI_TEXTAREA_CUSTOM}, 16, &metrics));
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[128] = "ab\n\ncd\n";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    assert(frame(ui, edit, &state, (cui_textarea_options){.width = 180}).error == CUI_TEXTAREA_OK);
    assert(state.count == 4 && lines[0].start == 0 && lines[0].end == 2 && lines[0].next == 3);
    assert(lines[1].start == 3 && lines[1].end == 3 && lines[3].start == 7 && lines[3].end == 7);
    assert(cui_bounds(ui, 10).h == 38 && state.viewport.h == 20 && state.maximum_y == 60);
    cui_edit_select(edit, 0, cui_edit_get_text(edit).length);
    cui_edit_insert(edit, cui_string("abcdef"));
    assert(frame(ui, edit, &state,
                 (cui_textarea_options){.width = 47.2f, .auto_grow = true, .max_rows = 2})
               .error == CUI_TEXTAREA_OK);
    assert(state.count == 2 && lines[0].end == 3 && lines[1].start == 3 &&
           cui_bounds(ui, 10).h == 58);
    assert(cui_textarea_hit_test(ui, edit, &state, state.viewport.x + 100, state.viewport.y + 1) ==
               3 &&
           state.upstream_affinity);
    cui_edit_select(edit, 3, 3);
    cui_focus(ui, 10);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    /* A controlled cursor change resets affinity to the downstream row. */
    assert(state.caret_line == 1 && !state.upstream_affinity);
    key(ui, CUI_KEY_LEFT, 0);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 3 && state.caret_line == 0 &&
           state.upstream_affinity);
    key(ui, CUI_KEY_RIGHT, 0);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 3 && state.caret_line == 1);
    key(ui, CUI_KEY_LEFT, CUI_MOD_ALT);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 0);
    key(ui, CUI_KEY_END, 0);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 3 && state.upstream_affinity);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_ALT | CUI_MOD_SHIFT);
    frame(ui, edit, &state, (cui_textarea_options){.width = 47.2f, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 6 && cui_edit_get_state(edit).anchor == 3);

    cui_edit_select(edit, 1, 1);
    cui_textarea_options readonly = {.width = 47.2f, .rows = 2, .readonly = true};
    frame(ui, edit, &state, readonly);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_META | CUI_MOD_SHIFT);
    cui_textarea_result result = frame(ui, edit, &state, readonly);
    assert(!result.changed && result.selection_changed && state.upstream_affinity &&
           state.caret_line == 0 && state.cursor == 3 && state.anchor == 1);
    key(ui, CUI_KEY_LEFT, CUI_MOD_META);
    frame(ui, edit, &state, readonly);
    assert(state.cursor == 0 && state.anchor == 0 && state.caret_line == 0);
    key(ui, CUI_KEY_DOWN, CUI_MOD_META | CUI_MOD_SHIFT);
    frame(ui, edit, &state, readonly);
    assert(state.cursor == 6 && state.anchor == 0 && state.caret_line == 1);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_editing_navigation_scroll(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[128] = "abcdef\nx\nabcdef\nlast";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options options = {.width = 180, .rows = 2};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    cui_edit_select(edit, 5, 5);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_DOWN, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 8);
    key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 14 && cui_edit_get_state(edit).anchor == 8 &&
           state.scroll_y == 20);
    key(ui, CUI_KEY_UP, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 0 && state.scroll_y == 0);
    key(ui, CUI_KEY_DOWN, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == strlen(buffer) && state.scroll_y == 40);
    key(ui, CUI_KEY_LEFT, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == (size_t)(strstr(buffer, "last") - buffer));
    key(ui, CUI_KEY_END, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == strlen(buffer) && state.scroll_y == 40);
    key(ui, CUI_KEY_ENTER, 0);
    text(ui, "new");
    cui_textarea_result result = frame(ui, edit, &state, options);
    assert(result.changed && strstr(buffer, "last\nnew") && state.count == 5 &&
           state.scroll_y == 60);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(strstr(buffer, "last\n") && !strstr(buffer, "new"));
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(!strstr(buffer, "last\n"));
    key(ui, CUI_KEY_Y, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(strstr(buffer, "last\n"));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 1,
                                           .y = state.viewport.y + 1,
                                           .dy = 2}));
    assert(frame(ui, edit, &state, options).scrolled);
    assert(state.scroll_y < state.maximum_y);
    float before_precise = state.scroll_y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 1,
                                           .y = state.viewport.y + 1,
                                           .dy = -3.5f,
                                           .scroll_precise = true}));
    assert(frame(ui, edit, &state, options).scrolled);
    assert(state.scroll_y == before_precise + 3.5f);
    cui_edit_select(edit, 0, 0);
    cui_edit_insert(edit, cui_string("controlled\n"));
    result = frame(ui, edit, &state, options);
    assert(!result.changed && state.count == 6 &&
           state.revision == cui_edit_get_state(edit).revision);
    const float pan_start = state.scroll_y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 77,
                                           .x = state.viewport.x + 5,
                                           .y = state.viewport.y + 20}));
    result = frame(ui, edit, &state, options);
    assert(!state.dragging && !result.selection_changed && state.scroll_y == pan_start);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 77,
                                           .x = state.viewport.x + 5,
                                           .y = state.viewport.y + 5}));
    result = frame(ui, edit, &state, options);
    assert(!state.dragging && !result.selection_changed && state.scroll_y == pan_start + 15);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 77,
                                           .x = state.viewport.x + 5,
                                           .y = state.viewport.y + 5}));
    result = frame(ui, edit, &state, options);
    assert(!state.dragging && !result.selection_changed && state.scroll_y == pan_start + 15);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
typedef struct {
    char bytes[128];
    unsigned writes;
} clipboard;
static bool copy(void *user, cui_str string) {
    clipboard *host = user;
    assert(string.length < sizeof(host->bytes));
    memcpy(host->bytes, string.data, string.length);
    host->bytes[string.length] = 0;
    host->writes++;
    return true;
}
static cui_str paste(void *user) {
    return cui_string(((clipboard *)user)->bytes);
}
static void test_pointer_readonly_disabled(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[128] = "abcd\nefgh";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    clipboard host = {0};
    cui_platform platform = {.user = &host,
                             .capabilities = CUI_PLATFORM_CLIPBOARD,
                             .clipboard_set = copy,
                             .clipboard_get = paste};
    cui_textarea_options options = {
        .width = 180, .rows = 2, .readonly = true, .required = true, .clipboard = &platform};
    frame(ui, edit, &state, options);
    float x = state.viewport.x, y = state.viewport.y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 8.4f,
                                           .y = y + 1}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 25.2f,
                                           .y = y + 21}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 25.2f,
                                           .y = y + 21}));
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).anchor == 1 && cui_edit_get_state(edit).cursor == 8 &&
           cui_focused(ui) == 10 && !state.dragging);
    key(ui, CUI_KEY_C, CUI_MOD_CTRL);
    text(ui, "ignored");
    frame(ui, edit, &state, options);
    assert(host.writes == 1 && !strcmp(host.bytes, "bcd\nefg") && !strcmp(buffer, "abcd\nefgh"));
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 1 && sem[0].role == CUI_ROLE_TEXTBOX && sem[0].details.multiline &&
           sem[0].details.readonly && sem[0].details.required);
    bool highlight = false, caret = false;
    for (size_t i = 0; i < drawing.count; i++) {
        cui_draw_command command = drawing.commands[i];
        highlight |=
            command.type == CUI_DRAW_RECT && command.bounds.h == 20 && command.bounds.w > 1;
        caret |= command.type == CUI_DRAW_RECT && command.bounds.w == 1 && command.bounds.h == 20 &&
                 command.color.r == 17 && command.color.g == 91 && command.color.b == 203;
    }
    assert(highlight && !caret);
    options.disabled = true;
    key(ui, CUI_KEY_A, CUI_MOD_CTRL);
    key(ui, CUI_KEY_BACKSPACE, 0);
    text(ui, "ignored");
    frame(ui, edit, &state, options);
    assert(!strcmp(buffer, "abcd\nefgh") && cui_edit_get_state(edit).cursor == 8);
    sem = cui_semantics(ui, &n);
    assert(sem[0].disabled && !sem[0].focused);
    options.disabled = options.readonly = false;
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    strcpy(host.bytes, "one\ntwo");
    key(ui, CUI_KEY_V, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && !strcmp(buffer, "aone\ntwoh"));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_capacity_utf8_and_styles(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[64] = "\xc3\xa9\xf0\x9f\x98\x80\n";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[4];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 4));
    assert(frame(ui, edit, &state, (cui_textarea_options){.width = 30, .rows = 2}).error ==
           CUI_TEXTAREA_OK);
    assert(state.count == 3 && lines[0].end == 2 && lines[1].end == 6 && lines[2].start == 7);
    cui_focus(ui, 10);
    cui_edit_select(edit, 0, 0);
    key(ui, CUI_KEY_RIGHT, 0);
    frame(ui, edit, &state, (cui_textarea_options){.width = 30, .rows = 2});
    assert(cui_edit_get_state(edit).cursor == 2);
    state.capacity = 1;
    assert(frame(ui, edit, &state, (cui_textarea_options){.width = 30}).error ==
               CUI_TEXTAREA_CAPACITY &&
           !state.count);
    state.capacity = 4;
    cui_textarea_options options = {.width = 180,
                                    .no_wrap = true,
                                    .no_appearance = true,
                                    .no_border = true,
                                    .no_tab_stop = true,
                                    .custom_role = true,
                                    .role = CUI_ROLE_GROUP};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 1 && sem[0].role == CUI_ROLE_GROUP && sem[0].tab_index == -1);
    assert(frame(ui, edit, &state, (cui_textarea_options){.height = NAN}).error ==
           CUI_TEXTAREA_INVALID);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_submit_and_horizontal(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[64] = "abcdefghij";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_options options = {.width = 60, .no_wrap = true, .submit_on_enter = true};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    key(ui, CUI_KEY_END, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(state.scroll_x > 0 && state.scroll_x == state.maximum_x);
    key(ui, CUI_KEY_ENTER, CUI_MOD_CTRL);
    cui_textarea_result result = frame(ui, edit, &state, options);
    assert(result.pressed_enter && result.enter_secondary && !result.changed);
    assert(strcmp(buffer, "abcdefghij") == 0);
    key(ui, CUI_KEY_ENTER, CUI_MOD_SHIFT);
    result = frame(ui, edit, &state, options);
    assert(result.pressed_enter && result.enter_shift && result.changed && state.count == 2);
    assert(strcmp(buffer, "abcdefghij\n") == 0);
    options.readonly = true;
    key(ui, CUI_KEY_ENTER, 0);
    assert(!frame(ui, edit, &state, options).pressed_enter);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static cui_textarea_result focus_frame(cui_context *ui, cui_edit *edit, cui_textarea_state *state,
                                       cui_textarea_options options) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_textarea_result result =
        cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, state, options);
    cui_interact(ui, 11, CUI_ROLE_BUTTON, cui_string("Next"), false, false, 0);
    cui_begin_box(ui, 11, (cui_box){.width = 60, .height = 24});
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void test_tab_indent_and_focus(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[64] = "a\nb";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_options options = {.width = 180, .rows = 2};
    focus_frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 0, 3) == CUI_EDIT_OK);
    key(ui, CUI_KEY_TAB, 0);
    cui_textarea_result result = focus_frame(ui, edit, &state, options);
    assert(result.changed && !result.edit_error && cui_focused(ui) == 10 &&
           strcmp(buffer, "  a\n  b") == 0);
    assert(cui_edit_get_state(edit).anchor == 2 && cui_edit_get_state(edit).cursor == 7);
    key(ui, CUI_KEY_TAB, CUI_MOD_SHIFT);
    result = focus_frame(ui, edit, &state, options);
    assert(result.changed && cui_focused(ui) == 10 && strcmp(buffer, "a\nb") == 0);
    assert(cui_edit_get_state(edit).anchor == 0 && cui_edit_get_state(edit).cursor == 3);
    assert(cui_edit_select(edit, 1, 1) == CUI_EDIT_OK);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB, .repeat = true}));
    result = focus_frame(ui, edit, &state, options);
    assert(result.changed && cui_focused(ui) == 10 && strcmp(buffer, "a  \nb") == 0);
    options.no_indent = true;
    focus_frame(ui, edit, &state, options);
    key(ui, CUI_KEY_TAB, 0);
    result = focus_frame(ui, edit, &state, options);
    assert(!result.changed && cui_focused(ui) == 11 && strcmp(buffer, "a  \nb") == 0);
    options.no_indent = false;
    options.readonly = true;
    focus_frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    key(ui, CUI_KEY_TAB, 0);
    result = focus_frame(ui, edit, &state, options);
    assert(!result.changed && cui_focused(ui) == 11);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_composition_navigation(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[64] = "ab\ncd";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_options options = {.width = 180, .rows = 3};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 4, 4) == CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    const cui_key keys[] = {CUI_KEY_UP,    CUI_KEY_DOWN,      CUI_KEY_HOME, CUI_KEY_END,
                            CUI_KEY_ENTER, CUI_KEY_BACKSPACE, CUI_KEY_TAB};
    for (unsigned flag = 0; flag < 2; flag++) {
        cui_edit_state before = cui_edit_get_state(edit);
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++)
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                   .key = keys[i],
                                                   .ime_composing = flag == 0,
                                                   .prefer_character_input = flag == 1}));
        cui_textarea_result result = frame(ui, edit, &state, options);
        cui_edit_state after = cui_edit_get_state(edit);
        assert(result.error == CUI_TEXTAREA_OK && after.cursor == before.cursor &&
               after.anchor == before.anchor && after.revision == before.revision &&
               !strcmp(buffer, "ab\ncd") && cui_focused(ui) == 10);
    }
    text(ui, "é");
    frame(ui, edit, &state, options);
    assert(!strcmp(buffer, "ab\ncéd"));
    key(ui, CUI_KEY_UP, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor < 3);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void assert_visible_line(cui_textarea_state *state, const char *line) {
    bool found = false;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *command = &drawing.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == strlen(line) &&
            memcmp(command->text.data, line, command->text.length) == 0) {
            found = true;
            assert(command->bounds.y >= state->viewport.y - .1f);
            assert(command->bounds.y + command->bounds.h <=
                   state->viewport.y + state->viewport.h + 1);
        }
    }
    assert(found);
}
static void test_repeated_down_visible_rows(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[256] =
        "Row 01\nRow 02\nRow 03\nRow 04\nRow 05\nRow 06\nRow 07\nRow 08\nRow 09\nRow 10";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options options = {.width = 180, .rows = 2};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    cui_edit_select(edit, 0, 0);
    for (unsigned press = 0; press < 20; ++press) {
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        if (press >= 9) {
            assert(state.caret_line == 9 && state.scroll_y == state.maximum_y);
            assert_visible_line(&state, "Row 10");
        }
    }
    key(ui, CUI_KEY_HOME, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(state.scroll_y == 0);
    assert_visible_line(&state, "Row 01");
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static cui_size exact_width(void *user, cui_str text, float size) {
    (void)user;
    (void)size;
    return (cui_size){(float)text.length * 10, 20};
}
static void test_resolved_viewport_width(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_set_reduced_motion(ui, true);
    assert(cui_edit_select(edit, 0, 20) == CUI_EDIT_OK);
    for (size_t mode = 0; mode < 2; ++mode) {
        const cui_textarea_options options = {.width = -1, .auto_grow = true, .no_wrap = mode != 0};
        const float panel_widths[] = {430, 162, 372.5f, 162, 162};
        for (size_t i = 0; i < sizeof panel_widths / sizeof panel_widths[0]; ++i) {
            float panel_width = panel_widths[i];
            assert(frame_in_panel(ui, edit, &state, options, panel_width).error == CUI_TEXTAREA_OK);
            cui_rect outer = cui_bounds(ui, 10);
            assert(outer.x == 7 && outer.w == panel_width - 20);
            assert(state.viewport.w == outer.w - 22);
            assert(state.viewport.x == outer.x + 11);
            assert(state.wrap_width == state.viewport.w);
            size_t rows = !options.no_wrap && panel_width == 162 ? 2 : 1;
            assert(state.count == rows && outer.h == rows * 20 + 18);
            assert(lines[rows - 1].end == 20);
            if (cui_focused(ui) == 10) {
                cui_rect ime;
                assert(cui_text_input_rect(ui, &ime));
                assert(ime.y == state.viewport.y + (rows - 1) * 20);
                assert(ime.x >= state.viewport.x &&
                       ime.x + ime.w <= state.viewport.x + state.viewport.w);
            }
            assert(cui_needs_redraw(ui) == (i + 1 < sizeof panel_widths / sizeof panel_widths[0]));
            if (i == 0)
                cui_focus(ui, 10);
        }
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_flexible_row_rewrap(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    const float siblings[] = {40, 40, 140, 140};
    const float expected_wrap[] = {258, 232, 232, 132};
    for (size_t i = 0; i < sizeof siblings / sizeof siblings[0]; ++i) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 20, (cui_box){.row = true, .width = 300, .fixed_width = true, .gap = 6});
        assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                            (cui_textarea_options){.width = -1, .rows = 3})
                   .error == CUI_TEXTAREA_OK);
        cui_begin_box(ui, 30, (cui_box){.width = siblings[i], .fixed_width = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(state.viewport.w == 300 - 6 - siblings[i] - 22);
        assert(state.wrap_width == expected_wrap[i]);
        assert(state.count == (i == 3 ? 2 : 1));
        assert(cui_needs_redraw(ui) == (i % 2 == 0));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_flexible_row_keeps_submitted_text(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "submitted";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));

    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 20, (cui_box){.row = true, .width = 300, .fixed_width = true, .gap = 6});
    assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                        (cui_textarea_options){.width = -1, .rows = 3})
               .error == CUI_TEXTAREA_OK);
    /* Other application code can edit the model during the same submission.
     * The completed frame keeps the text captured by the Textarea call. */
    assert(cui_edit_select(edit, 0, 9) == CUI_EDIT_OK);
    assert(cui_edit_insert(edit, cui_string("new value")) == CUI_EDIT_OK);
    cui_begin_box(ui, 30, (cui_box){.width = 170, .fixed_width = true});
    cui_end_box(ui);
    cui_end_box(ui);
    drawing = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && state.viewport.w == 102);
    assert_visible_line(&state, "submitted");
    assert(!strcmp(buffer, "new value"));
    assert(frame(ui, edit, &state, (cui_textarea_options){.width = 124, .rows = 3}).error ==
           CUI_TEXTAREA_OK);
    assert_visible_line(&state, "new value");
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
typedef struct {
    cui_context *ui;
    size_t calls;
} reflow_observer;

static void observe_reflow(void *user, const cui_component_text_event *event) {
    reflow_observer *observer = user;
    assert(cui_frame_is_submitting(observer->ui));
    assert(event->event.kind == CUI_COMPONENT_EVENT_CHANGE && event->event.target == 10);
    assert(event->after.revision != event->before.revision);
    ++observer->calls;
}

static const cui_scrollbar_style reflow_hidden = {.visibility = CUI_SCROLLBAR_HIDDEN};
static void begin_reflow_row_at_height(cui_context *ui, float height) {
    assert(cui_begin_frame(ui, 400, height, .016f));
    cui_begin_box(ui, 21, (cui_box){.width = 300, .fixed_width = true, .gap = 4});
    cui_begin_box(ui, 20, (cui_box){.row = true, .width = 300, .fixed_width = true, .gap = 6});
}
static void begin_reflow_row(cui_context *ui) {
    begin_reflow_row_at_height(ui, 300);
}
static void end_reflow_row(cui_context *ui, float sibling_width) {
    cui_begin_box(ui, 30, (cui_box){.width = sibling_width, .fixed_width = true});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_begin_box(ui, 31, (cui_box){.width = 100, .height = 12});
    cui_end_box(ui);
    cui_end_box(ui);
    drawing = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void test_opt_in_reflow(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    const cui_textarea_options options = {
        .width = -1, .auto_grow = true, .scrollbar_style = &reflow_hidden};
    cui_set_reduced_motion(ui, true);
    assert(cui_set_text_input_value_capacity_v1(ui, sizeof buffer));

    const float siblings[] = {140, 40, 140};
    for (size_t i = 0; i < sizeof siblings / sizeof siblings[0]; ++i) {
        const size_t expected_rows = i == 1 ? 1 : 2;
        const float expected_width = 300 - 6 - siblings[i] - 22;
        if (i == 1) {
            cui_focus(ui, 10);
            assert(cui_edit_select(edit, 0, 20) == CUI_EDIT_OK);
        }
        begin_reflow_row(ui);
        assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                      (cui_component_text_handler){0})
                   .control.error == CUI_TEXTAREA_OK);
        end_reflow_row(ui, siblings[i]);
        assert(state.wrap_width == expected_width && state.viewport.w == expected_width);
        assert(state.count == expected_rows && state.viewport.h == expected_rows * 20);
        cui_rect outer = cui_bounds(ui, 10);
        assert(outer.h == expected_rows * 20 + 18);
        assert(cui_bounds(ui, 31).y == outer.y + outer.h + 4);
        assert_visible_line(&state, expected_rows == 1 ? "01234567890123456789" : "0123456789012");
        size_t painted = 0, selections = 0, carets = 0;
        for (size_t j = 0; j < drawing.count; ++j) {
            const cui_draw_command *cmd = &drawing.commands[j];
            if (cmd->type == CUI_DRAW_TEXT) {
                assert(painted < state.count);
                assert(cmd->bounds.x == state.viewport.x &&
                       cmd->bounds.y == state.viewport.y + painted * 20);
                assert(cmd->text.length == lines[painted].end - lines[painted].start);
                assert(memcmp(cmd->text.data, buffer + lines[painted].start, cmd->text.length) ==
                       0);
                assert(cmd->text_source.paragraph.length == 20);
                ++painted;
            }
            if (cmd->type == CUI_DRAW_RECT &&
                !memcmp(&cmd->color, &theme.selection, sizeof(cui_color)))
                ++selections;
            if (cmd->type == CUI_DRAW_RECT && !memcmp(&cmd->color, &theme.caret, sizeof(cui_color)))
                ++carets;
        }
        assert(painted == expected_rows);
        if (i > 0) {
            const size_t *starts;
            size_t count;
            assert(cui_get_text_input_line_starts_v1(ui, &starts, &count));
            assert(count == expected_rows);
            for (size_t row = 0; row < count; ++row)
                assert(starts[row] == lines[row].start);
            cui_rect ime;
            assert(cui_text_input_rect(ui, &ime));
            assert(ime.y == state.viewport.y + (expected_rows - 1) * 20);
            assert(ime.x >= state.viewport.x && ime.x + 1 <= state.viewport.x + state.viewport.w);
            assert(selections == expected_rows && carets == 1);
        }
    }

    /* Read a click using the second row of the last painted frame, then
     * publish the resulting edit at the new single-row width. */
    cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                         .x = state.viewport.x + 1,
                         .y = state.viewport.y + 21,
                         .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    text(ui, "X");
    reflow_observer observer = {.ui = ui};
    begin_reflow_row(ui);
    cui_multiline_event_result change =
        cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                               (cui_component_text_handler){observe_reflow, &observer});
    assert(change.control.error == CUI_TEXTAREA_OK && change.control.changed);
    assert(change.change_count == 1 && observer.calls == 1);
    assert(!strcmp(buffer, "0123456789012X3456789"));
    assert(cui_edit_select(edit, 0, 21) == CUI_EDIT_OK);
    assert(cui_edit_insert(edit, cui_string("later edit")) == CUI_EDIT_OK);
    end_reflow_row(ui, 40);
    assert(state.count == 1 && observer.calls == 1);
    assert_visible_line(&state, "0123456789012X3456789");
    assert(!strcmp(buffer, "later edit"));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_annotated_sibling_reflow(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    cui_theme theme = cui_theme_light();
    char buffer[96] = "Lead @Mary Jane end\nHIDDEN ONE\nHIDDEN TWO\nTail";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_fold fold = {0, 3, true};
    cui_edit_token_span token = {
        5, 15, {cui_string("mary"), cui_string("@Mary Jane"), cui_string("Mary")}};
    assert(cui_textarea_set_folds(&state, edit, &fold, 1));
    assert(cui_edit_set_tokens(edit, &token, 1) == CUI_EDIT_OK);
    cui_textarea_options options = {
        .width = -1, .auto_grow = true, .scrollbar_style = &reflow_hidden};

    const float siblings[] = {40, 210, 210};
    const size_t expected_rows[] = {2, 4, 2};
    for (size_t pass = 0; pass < 3; ++pass) {
        options.no_wrap = pass == 2;
        begin_reflow_row(ui);
        assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                      (cui_component_text_handler){0})
                   .control.error == CUI_TEXTAREA_OK);
        if (pass == 1) {
            /* After submission the caller may replace the annotations. The
               current frame still uses the bounds and folds it submitted. */
            assert(cui_edit_set_tokens(edit, NULL, 0) == CUI_EDIT_OK);
            token.end = 0;
            fold.collapsed = false;
        }
        end_reflow_row(ui, siblings[pass]);
        assert(state.wrap_width == 300 - 6 - siblings[pass] - 22);
        assert(state.viewport.w == state.wrap_width && state.count == expected_rows[pass]);
        const cui_rect box = cui_bounds(ui, 10);
        assert(box.h == expected_rows[pass] * 20 + 18);
        assert(cui_bounds(ui, 31).y == box.y + box.h + 4);
        assert(lines[state.count - 1].logical_line == 3);
        bool whole_token = false;
        size_t painted = 0;
        for (size_t i = 0; i < drawing.count; ++i) {
            const cui_draw_command *cmd = &drawing.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert(painted < state.count);
            const cui_textarea_line line = lines[painted++];
            assert(line.logical_line == 0 || line.logical_line == 3);
            assert((line.start <= 5 || line.start >= 15) && (line.end <= 5 || line.end >= 15));
            assert(cmd->text.length == line.end - line.start);
            assert(memcmp(cmd->text.data, buffer + line.start, cmd->text.length) == 0);
            whole_token |= cmd->text.length == 10 && memcmp(cmd->text.data, "@Mary Jane", 10) == 0;
        }
        assert(painted == state.count && whole_token == (pass == 1));
        assert((state.maximum_x > 0) == options.no_wrap);
        if (pass == 1) {
            token.end = 15;
            fold.collapsed = true;
            assert(cui_edit_set_tokens(edit, &token, 1) == CUI_EDIT_OK);
        }
    }

    /* Preedit uses the ordinary unfolded display and keeps live annotations. */
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 0, 0) == CUI_EDIT_OK);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_UPDATE,
                                           .text = "X",
                                           .composition_cursor = 1,
                                           .composition_anchor = 1}));
    options.no_wrap = false;
    reflow_observer observer = {.ui = ui};
    begin_reflow_row(ui);
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){observe_reflow, &observer})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 40);
    assert(state.count == 4 && state.layout_composing && observer.calls == 0);
    assert(lines[1].logical_line == 1 && lines[2].logical_line == 2);
    assert(state.fold_count == 1 && fold.collapsed && cui_edit_get_content(edit).token_count == 1);
    assert_visible_line(&state, "XLead @Mary Jane end");
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_CANCEL}));
    begin_reflow_row(ui);
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){observe_reflow, &observer})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 210);
    assert(!state.layout_composing && state.count == 4 && observer.calls == 0);
    assert(lines[1].start == 5 && lines[1].end == 15 && lines[3].logical_line == 3);

    /* Delete the complete atom while resizing. A changed document naturally
       detaches annotations and the ordinary change handler runs once. */
    assert(cui_edit_select(edit, 5, 5) == CUI_EDIT_OK);
    key(ui, CUI_KEY_DELETE, 0);
    begin_reflow_row(ui);
    const cui_multiline_event_result change =
        cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                               (cui_component_text_handler){observe_reflow, &observer});
    assert(change.control.error == CUI_TEXTAREA_OK && change.control.changed);
    assert(change.change_count == 1 && observer.calls == 1);
    assert(!strcmp(buffer, "Lead  end\nHIDDEN ONE\nHIDDEN TWO\nTail"));
    end_reflow_row(ui, 40);
    assert(state.fold_count == 0 && cui_edit_get_content(edit).token_count == 0);
    assert(state.count == 4 && observer.calls == 1);
    assert(lines[1].logical_line == 1 && lines[2].logical_line == 2);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_reflow_scroll_and_preedit(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    const cui_textarea_options options = {
        .width = -1, .rows = 1, .scrollbar_style = &reflow_hidden};

    begin_reflow_row(ui);
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){0})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 140);
    assert(state.count == 2 && state.maximum_y == 20 && state.scroll_y == 0);
    assert(cui_bounds(ui, 10).h == 38);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 4,
                                           .y = state.viewport.y + 4,
                                           .dy = -24,
                                           .scroll_precise = true}));
    begin_reflow_row(ui);
    (void)cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                 (cui_component_text_handler){0});
    end_reflow_row(ui, 140);
    assert(state.maximum_y == 20 && state.scroll_y == 20);
    size_t nodes = 0;
    const cui_semantic *semantics = cui_semantics(ui, &nodes);
    assert(nodes == 1 && semantics[0].details.scroll_y == 20 &&
           semantics[0].details.scroll_max_y == 20);

    /* A preedit extends the laid-out display text but leaves the document
     * and aggregate callback untouched. Keep its caret in the clipped row. */
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 20, 20) == CUI_EDIT_OK);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START}));
    cui_event preedit = {
        .type = CUI_EVENT_COMPOSITION_UPDATE, .composition_cursor = 4, .composition_anchor = 4};
    memcpy(preedit.text, "IME!", 5);
    assert(cui_queue_event(ui, preedit));
    reflow_observer observer = {.ui = ui};
    begin_reflow_row(ui);
    cui_multiline_event_result result =
        cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                               (cui_component_text_handler){observe_reflow, &observer});
    assert(result.control.error == CUI_TEXTAREA_OK && !result.control.changed);
    end_reflow_row(ui, 160);
    assert(observer.calls == 0 && !strcmp(buffer, "01234567890123456789"));
    assert(state.count == 3 && state.cursor == 24 && state.scroll_y == 40);
    size_t visible = 0;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *cmd = &drawing.commands[i];
        if (cmd->type == CUI_DRAW_TEXT) {
            assert(cmd->text.length == 2 && memcmp(cmd->text.data, "E!", 2) == 0);
            ++visible;
        }
    }
    assert(visible == 1);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime) && ime.y == state.viewport.y);
    assert(ime.x == state.viewport.x + 20);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_tall_reflow_viewport(void) {
    enum { LOGICAL_ROWS = 40, ROW_BYTES = 21 };
    char buffer[LOGICAL_ROWS * ROW_BYTES];
    for (size_t row = 0; row < LOGICAL_ROWS; ++row)
        memcpy(buffer + row * ROW_BYTES, "01234567890123456789\n", ROW_BYTES);
    buffer[sizeof buffer - 1] = 0;
    cui_context *ui = cui_create((cui_config){.measure = exact_width, .max_commands = 128});
    assert(ui);
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_theme theme = cui_theme_light();
    cui_textarea_line lines[96];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 96));
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 8};
    const cui_textarea_options options = {
        .width = -1, .auto_grow = true, .max_rows = 50, .scrollbar_style = &scrollbar};
    cui_set_reduced_motion(ui, true);

    const float siblings[] = {40, 140, 40};
    for (size_t i = 0; i < sizeof siblings / sizeof *siblings; ++i) {
        const size_t visible_rows = i == 1 ? 50 : LOGICAL_ROWS;
        if (i == 1) {
            cui_focus(ui, 10);
            assert(cui_edit_select(edit, 0, sizeof buffer - 1) == CUI_EDIT_OK);
        }
        begin_reflow_row_at_height(ui, 1200);
        cui_multiline_event_result result =
            cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                   (cui_component_text_handler){0});
        assert(result.control.error == CUI_TEXTAREA_OK && !result.control.changed);
        end_reflow_row(ui, siblings[i]);

        const float width = 300 - 6 - siblings[i] - 22, height = visible_rows * 20;
        assert(state.viewport.w == width && state.wrap_width == width);
        assert(state.count == (i == 1 ? LOGICAL_ROWS * 2 : LOGICAL_ROWS));
        assert(state.viewport.h == height && cui_bounds(ui, 10).h == height + 18);
        assert(cui_bounds(ui, 31).y == height + 18 + 4);
        const float maximum = i == 1 ? 600 : 0;
        assert(state.maximum_y == maximum && state.scroll_y == maximum);

        size_t text_count = 0, selection_count = 0;
        for (size_t j = 0; j < drawing.count; ++j) {
            const cui_draw_command *cmd = &drawing.commands[j];
            if (cmd->type == CUI_DRAW_TEXT)
                ++text_count;
            if (cmd->type == CUI_DRAW_RECT &&
                !memcmp(&cmd->color, &theme.selection, sizeof(cui_color)))
                ++selection_count;
        }
        assert(text_count == visible_rows);
        assert(selection_count == (i ? visible_rows : 0));
        size_t semantic_count;
        const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
        assert(semantic_count == (i == 1 ? 2 : 1));
        assert(semantics[0].details.scroll_max_y == maximum);
        if (i) {
            cui_rect ime;
            assert(cui_text_input_rect(ui, &ime));
            assert(ime.y == state.viewport.y + height - 20);
        }
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static cui_textarea_result submit_unwrapped(cui_context *ui, const cui_theme *theme, cui_edit *edit,
                                            cui_textarea_state *state,
                                            const cui_scrollbar_style *scrollbar) {
    begin_reflow_row(ui);
    return cui_textarea_reflow_v1(
               ui, 10, theme, cui_string("Notes"), edit, state,
               (cui_textarea_options){
                   .width = -1, .rows = 1, .no_wrap = true, .scrollbar_style = scrollbar},
               (cui_component_text_handler){0})
        .control;
}

static void test_unwrapped_sibling_reflow(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789\nSecond row\nLast row";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[8];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 8));
    cui_set_reduced_motion(ui, true);
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 6};
    const cui_id horizontal = cui_scrollbar_id(10, false), vertical = cui_scrollbar_id(10, true);

    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 40);
    assert(state.count == 3 && state.viewport.w == 232 && state.maximum_x == 0);
    assert(cui_bounds(ui, horizontal).w == 0 && cui_bounds(ui, vertical).h == 20);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 20, 20) == CUI_EDIT_OK);
    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 140);
    assert(state.count == 3 && state.viewport.w == 132 && state.wrap_width == 132);
    assert(state.maximum_x == 69 && state.scroll_x == 69 && state.maximum_y == 40);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime));
    assert(ime.x + ime.w == state.viewport.x + state.viewport.w && ime.y == state.viewport.y);
    const cui_rect track = cui_bounds(ui, horizontal);
    const cui_rect vertical_track = cui_bounds(ui, vertical);
    assert(track.x == state.viewport.x && track.y + track.h == state.viewport.y + 20);
    assert(track.w == 126 && track.h == 6 && track.x + track.w == vertical_track.x);
    assert(vertical_track.w == 6 && vertical_track.h == 14);

    size_t n;
    const cui_semantic *semantics = cui_semantics(ui, &n);
    assert(n == 3 && semantics[0].details.scroll_x == 69 &&
           semantics[0].details.scroll_max_x == 69);
    assert(semantics[1].id == horizontal &&
           semantics[1].details.orientation == CUI_ORIENTATION_HORIZONTAL);
    assert(semantics[1].value == 69 && semantics[1].details.maximum == 69);

    /* Drag against the last displayed track while the new sibling narrows
     * the viewport. The new scrollbar reports the clamped old-range input. */
    const cui_rect thumb = cui_scrollbar_thumb_ex(track, 69, 132, 201, false, 0);
    cui_event event = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = thumb.x + thumb.w * .5f,
                       .y = track.y + 3,
                       .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, event));
    event.type = CUI_EVENT_POINTER_MOVE;
    event.x -= (track.w - thumb.w) * .5f;
    assert(cui_queue_event(ui, event));
    event.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, event));
    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).scrolled);
    end_reflow_row(ui, 160);
    assert(state.maximum_x == 89 && fabsf(state.scroll_x - 34.5f) < .01f);
    assert(cui_bounds(ui, horizontal).w == 106);
    assert_visible_line(&state, "01234567890123456789");
    for (size_t i = 0; i < drawing.count; ++i)
        if (drawing.commands[i].type == CUI_DRAW_TEXT)
            assert(drawing.commands[i].bounds.x == state.viewport.x - state.scroll_x);

    assert(cui_focused(ui) == horizontal);
    key(ui, CUI_KEY_END, 0);
    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).scrolled);
    end_reflow_row(ui, 160);
    assert(state.scroll_x == state.maximum_x && state.scroll_x == 89);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 5,
                                           .y = state.viewport.y + 5,
                                           .dy = -40,
                                           .scroll_precise = true}));
    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).scrolled);
    assert(cui_edit_replace_range(edit, 32, 40, cui_string("New text")) == CUI_EDIT_OK);
    end_reflow_row(ui, 40);
    assert(state.scroll_x == 0 && state.maximum_x == 0 && state.scroll_y == 40);
    assert(cui_bounds(ui, horizontal).w == 0 && cui_bounds(ui, vertical).h == 20);
    assert_visible_line(&state, "Last row");
    semantics = cui_semantics(ui, &n);
    assert(n == 2 && semantics[0].details.scroll_max_x == 0 && semantics[1].id == vertical);
    assert(!strcmp(buffer, "01234567890123456789\nSecond row\nNew text"));

    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 20, 20) == CUI_EDIT_OK);
    begin_reflow_row(ui);
    assert(cui_textarea_reflow_v1(
               ui, 10, &theme, cui_string("Notes"), edit, &state,
               (cui_textarea_options){.width = -1, .rows = 4, .scrollbar_style = &scrollbar},
               (cui_component_text_handler){0})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 140);
    assert(state.count == 4 && state.scroll_y == 0 && state.scroll_x == 0);
    assert(cui_text_input_rect(ui, &ime) && ime.y == state.viewport.y + 20);
    assert(submit_unwrapped(ui, &theme, edit, &state, &scrollbar).error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 140);
    assert(state.count == 3 && state.scroll_y == 0 && state.scroll_x == 69);
    assert(cui_text_input_rect(ui, &ime) && ime.x + ime.w == state.viewport.x + state.viewport.w);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_UPDATE,
                                           .text = "IME!",
                                           .composition_anchor = 4,
                                           .composition_cursor = 4}));
    const cui_textarea_result preedit = submit_unwrapped(ui, &theme, edit, &state, &scrollbar);
    assert(!preedit.changed && preedit.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 160);
    assert(state.count == 3 && state.maximum_x == 129 && state.scroll_x == 129);
    assert(state.cursor == 24 && !strcmp(buffer, "01234567890123456789\nSecond row\nNew text"));
    assert(cui_text_input_rect(ui, &ime) && ime.x + ime.w == state.viewport.x + state.viewport.w);
    assert_visible_line(&state, "01234567890123456789IME!");
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_reflow_exhausts_rows_at_resolved_width(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[2];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 2));
    const cui_textarea_options options = {
        .width = -1, .rows = 1, .scrollbar_style = &reflow_hidden};

    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 20, (cui_box){.row = true, .width = 300, .fixed_width = true});
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){0})
               .control.error == CUI_TEXTAREA_OK);
    cui_begin_box(ui, 30, (cui_box){.width = 240, .fixed_width = true});
    cui_end_box(ui);
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0);
    assert(cui_last_error(ui) == CUI_ERROR_LAYOUT && state.error == CUI_TEXTAREA_CAPACITY);
    assert(!state.initialized && !strcmp(buffer, "01234567890123456789"));

    cui_clear_error(ui);
    begin_reflow_row(ui);
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){0})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 40);
    assert(state.initialized && state.count == 1 && state.maximum_y == 0);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_capped_grow_column_rewrap(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_set_reduced_motion(ui, true);
    assert(cui_edit_select(edit, 20, 20) == CUI_EDIT_OK);

    const float widths[] = {380, 380, 162, 162, 360};
    const float caps[] = {250, 180, 250, 250, 250};
    const float viewports[] = {220, 150, 210, 210, 220};
    const float wraps[] = {220, 150, 150, 210, 220};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 20, (cui_box){.width = widths[i], .padding = 5});
        cui_begin_box(ui, 21, (cui_box){.width = -1, .max_width = caps[i], .padding = 4});
        assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                            (cui_textarea_options){.width = -1, .auto_grow = true})
                   .error == CUI_TEXTAREA_OK);
        /* The later sibling can determine the pane width if the cap is above
         * the available width. The field must then use the tracked fallback. */
        cui_begin_box(ui, 22, (cui_box){.width = 232, .height = 12});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(state.viewport.w == viewports[i] && state.wrap_width == wraps[i]);
        size_t rows = wraps[i] < 200 ? 2 : 1;
        assert(state.count == rows && cui_bounds(ui, 10).h == rows * 20 + 18);
        if (i == 0) {
            cui_focus(ui, 10);
        } else {
            cui_rect ime;
            assert(cui_text_input_rect(ui, &ime));
            assert(ime.y == state.viewport.y + (rows - 1) * 20);
        }
        if (i == 2)
            assert(cui_needs_redraw(ui));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_grow_clipped_ancestor_rewrap(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));

    const float widths[] = {340, 220, 320};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        assert(cui_begin_frame(ui, widths[i], 300, .016f));
        cui_begin_box(ui, 20, (cui_box){.width = 1, .width_percent = true, .padding = 5});
        cui_begin_box(ui, 21, (cui_box){.width = -1, .clip = true, .padding = 4});
        cui_begin_box(ui, 22, (cui_box){.width = .75f, .width_percent = true});
        assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                            (cui_textarea_options){.width = -1, .auto_grow = true})
                   .error == CUI_TEXTAREA_OK);
        cui_end_box(ui);
        cui_begin_box(ui, 23, (cui_box){.width = 360, .height = 12});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 21).w == widths[i] - 10);
        assert(state.viewport.w == (widths[i] - 18) * .75f - 22);
        assert(state.wrap_width == state.viewport.w);
        size_t rows = i == 1 ? 2 : 1;
        assert(state.count == rows && cui_bounds(ui, 10).h == rows * 20 + 18);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_percentage_column_rewrap(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    const cui_theme theme = cui_theme_light();
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_set_reduced_motion(ui, true);
    assert(cui_edit_select(edit, 0, 20) == CUI_EDIT_OK);
    const float widths[] = {688, 416, 672, 416, 416};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        float viewport = widths[i];
        assert(cui_begin_frame(ui, viewport, 300, .016f));
        cui_begin_box(ui, 20,
                      (cui_box){.width = 1, .width_percent = true, .padding = 8, .row = true});
        cui_begin_box(ui, 21,
                      (cui_box){.width = .75f,
                                .width_percent = true,
                                .custom_padding = true,
                                .padding_edges = {.left = 7, .right = 13},
                                .gap = 4});
        cui_begin_box(ui, 22, (cui_box){.width = .5f, .width_percent = true, .padding = 4});
        assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                            (cui_textarea_options){.width = -1, .auto_grow = true})
                   .error == CUI_TEXTAREA_OK);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_begin_box(ui, 23, (cui_box){.width = .25f, .width_percent = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect field = cui_bounds(ui, 10);
        assert(field.w == ((viewport - 16) * .75f - 20) * .5f - 8);
        assert(cui_bounds(ui, 23).w == (viewport - 16) * .25f);
        size_t rows = viewport == 416 ? 2 : 1;
        assert(state.viewport.w == field.w - 22 && state.wrap_width == state.viewport.w);
        assert(state.count == rows && field.h == rows * 20 + 18);
        if (i == 0) {
            cui_focus(ui, 10);
        } else {
            cui_rect ime;
            assert(cui_text_input_rect(ui, &ime));
            assert(ime.y == state.viewport.y + (rows - 1) * 20);
            assert(ime.x >= state.viewport.x &&
                   ime.x + ime.w <= state.viewport.x + state.viewport.w);
        }
        assert(cui_needs_redraw(ui) == (i + 1 < sizeof widths / sizeof widths[0]));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_percentage_row_gap_follows_completed_layout(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    const cui_theme theme = cui_theme_light();
    assert(cui_textarea_state_init(&state, lines, 32));
    const float widths[] = {198, 198, 168, 168};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 20, (cui_box){.width = 440, .row = true, .gap = 60});
        cui_begin_box(ui, 21, (cui_box){.width = .5f, .width_percent = true});
        assert(cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state,
                            (cui_textarea_options){.width = -1, .rows = 3})
                   .error == CUI_TEXTAREA_OK);
        cui_end_box(ui);
        if (i >= 2) {
            cui_begin_box(ui, 22, (cui_box){.width = 40});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(state.viewport.w == widths[i]);
        assert(state.wrap_width == (i == 0 ? 258 : widths[i - 1]));
        assert(state.count == (i == 0 ? 1 : 2));
        assert(cui_needs_redraw(ui) == (i % 2 == 0));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_resize_uses_displayed_rows_for_pointer_input(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_set_reduced_motion(ui, true);
    cui_textarea_options options = {.width = -1, .auto_grow = true};
    assert(frame_in_panel(ui, edit, &state, options, 242).error == CUI_TEXTAREA_OK);
    assert(state.count == 1 && state.viewport.w == 200);
    cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                         .x = state.viewport.x + 110,
                         .y = state.viewport.y + 10,
                         .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, pointer));
    pointer.type = CUI_EVENT_POINTER_MOVE;
    pointer.x = state.viewport.x + 140;
    assert(cui_queue_event(ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    cui_textarea_result result = frame_in_panel(ui, edit, &state, options, 142);
    assert(result.error == CUI_TEXTAREA_OK && result.selection_changed && !result.changed);
    cui_edit_state selected = cui_edit_get_state(edit);
    assert(selected.anchor == 11 && selected.cursor == 14);
    assert(state.count == 2 && state.caret_line == 1 && state.wrap_width == 100);
    assert(cui_bounds(ui, 10).h == 58);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime));
    assert(ime.x == state.viewport.x + 40 && ime.y == state.viewport.y + 20);

    pointer.type = CUI_EVENT_POINTER_DOWN;
    pointer.x = state.viewport.x + 20;
    pointer.y = state.viewport.y + 30;
    assert(cui_queue_event(ui, pointer));
    assert(frame_in_panel(ui, edit, &state, options, 142).error == CUI_TEXTAREA_OK);
    assert(state.dragging && cui_edit_get_state(edit).anchor == 12);
    pointer.type = CUI_EVENT_POINTER_MOVE;
    pointer.x = state.viewport.x + 50;
    assert(cui_queue_event(ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    assert(frame_in_panel(ui, edit, &state, options, 242).error == CUI_TEXTAREA_OK);
    selected = cui_edit_get_state(edit);
    assert(!state.dragging && selected.anchor == 12 && selected.cursor == 15);
    assert(state.count == 1 && cui_text_input_rect(ui, &ime));
    assert(ime.x == state.viewport.x + 150 && ime.y == state.viewport.y);

    assert(frame_in_panel(ui, edit, &state, options, 142).error == CUI_TEXTAREA_OK);
    assert(state.count == 2);
    pointer.type = CUI_EVENT_POINTER_DOWN;
    pointer.pointer_type = CUI_POINTER_TOUCH;
    pointer.pointer_id = 4;
    pointer.x = state.viewport.x + 70;
    pointer.y = state.viewport.y + 30;
    assert(cui_queue_event(ui, pointer));
    assert(!frame_in_panel(ui, edit, &state, options, 142).selection_changed);
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    result = frame_in_panel(ui, edit, &state, options, 242);
    assert(result.error == CUI_TEXTAREA_OK && result.selection_changed && !result.changed);
    selected = cui_edit_get_state(edit);
    assert(!state.dragging && state.count == 1 && selected.anchor == 17 && selected.cursor == 17);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_default_width_rewrap(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    assert(frame(ui, edit, &state, (cui_textarea_options){.width = 62, .rows = 3}).error ==
           CUI_TEXTAREA_OK);
    assert(state.count == 5 && state.viewport.w == 40);
    cui_focus(ui, 10);
    cui_set_reduced_motion(ui, true);
    assert(cui_edit_select(edit, 0, 20) == CUI_EDIT_OK);
    assert(frame(ui, edit, &state, (cui_textarea_options){.rows = 3}).error == CUI_TEXTAREA_OK);
    assert(cui_bounds(ui, 10).w == 280 && state.viewport.w == 258);
    assert(state.count == 1 && state.wrap_width == 258 && lines[0].end == 20);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime));
    assert(ime.x == state.viewport.x + 200 && ime.y == state.viewport.y);
    assert(cui_edit_get_state(edit).anchor == 0 && cui_edit_get_state(edit).cursor == 20);
    bool caret = false, selection = false;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *command = &drawing.commands[i];
        if (command->type != CUI_DRAW_RECT || command->bounds.h != 20)
            continue;
        if (command->color.r == 17 && command->color.g == 91 && command->color.b == 203) {
            assert(command->bounds.x == ime.x && command->bounds.y == ime.y &&
                   command->bounds.w == 1);
            caret = true;
        } else if (command->bounds.x == state.viewport.x && command->bounds.y == state.viewport.y &&
                   command->bounds.w == 200)
            selection = true;
    }
    assert(caret && selection);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_resize_keeps_visible_caret(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[64] = "01234567890123456789";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_options options = {.width = 182, .rows = 2, .no_wrap = true};
    assert(cui_edit_select(edit, 0, 0) == CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 20, 20) == CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    cui_rect caret;
    assert(cui_text_input_rect(ui, &caret));
    assert(caret.x + caret.w == state.viewport.x + state.viewport.w);
    options.width = 62;
    cui_textarea_result result = frame(ui, edit, &state, options);
    assert(result.error == CUI_TEXTAREA_OK && result.scrolled && !result.selection_changed);
    assert(cui_text_input_rect(ui, &caret));
    assert(caret.x + caret.w == state.viewport.x + state.viewport.w);

    /* Scrolling away wins even in a resize frame. Later resizing does not
     * jump to the caret when it was already outside the previous clip. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 1,
                                           .y = state.viewport.y + 1,
                                           .dx = 80,
                                           .scroll_precise = true}));
    options.width = 72;
    assert(frame(ui, edit, &state, options).scrolled);
    float scroll = state.scroll_x;
    assert(cui_text_input_rect(ui, &caret));
    assert(caret.x >= state.viewport.x + state.viewport.w);
    options.width = 82;
    assert(!frame(ui, edit, &state, options).scrolled && state.scroll_x == scroll);
    assert(cui_edit_get_state(edit).cursor == 20);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_wrap_edge_caret(void) {
    cui_context *ui = cui_create((cui_config){.measure = exact_width});
    char buffer[32] = "abcdefgh";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[8];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 8));
    cui_textarea_options options = {.width = 62, .rows = 2};
    frame(ui, edit, &state, options);
    assert(state.count == 2 && state.viewport.w == 40 && lines[0].end == 4);
    cui_focus(ui, 10);
    cui_set_reduced_motion(ui, true);
    assert(cui_edit_select(edit, 0, 0) == CUI_EDIT_OK);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_END, 0);
    frame(ui, edit, &state, options);
    assert(state.caret_line == 0 && state.upstream_affinity && state.cursor == 4);
    assert(state.scroll_x == 0);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime));
    assert(ime.x + ime.w == state.viewport.x + state.viewport.w && ime.y == state.viewport.y);
    bool painted = false;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *command = &drawing.commands[i];
        if (command->type == CUI_DRAW_RECT && command->color.r == 17 && command->color.g == 91 &&
            command->color.b == 203) {
            assert(command->bounds.x == ime.x && command->bounds.w == 1);
            painted = true;
        }
    }
    assert(painted);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
typedef struct {
    float width;
    unsigned calls;
    cui_text_style style;
} styled_probe;
static cui_size styled_measure(void *user, cui_str text, float size, cui_text_style style) {
    styled_probe *p = user;
    p->style = style;
    ++p->calls;
    float width = p->width * (style.family == 7 ? 2 : 1);
    return (cui_size){width * text.length, size};
}
static void test_complete_text_style(void) {
    styled_probe p = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &p});
    char buffer[128] = "abcdefgh";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options o = {.width = 62, .rows = 2};
    assert(frame(ui, edit, &state, o).error == CUI_TEXTAREA_OK && state.count == 1);
    o.text_style = (cui_text_style){
        .family = 7, .weight = CUI_TEXT_WEIGHT_BOLD, .italic = true, .monospace = true};
    assert(frame(ui, edit, &state, o).error == CUI_TEXTAREA_OK && state.count == 2);
    assert(state.lines[0].end == 4 && state.lines[0].width == 40);
    assert(state.text_style.family == 7 && p.style.italic && p.style.monospace &&
           p.style.weight == CUI_TEXT_WEIGHT_BOLD);
    assert(cui_textarea_hit_test(ui, edit, &state, state.viewport.x + 14, state.viewport.y + 1) ==
           1);
    bool found = false;
    for (size_t i = 0; i < drawing.count; ++i)
        if (drawing.commands[i].type == CUI_DRAW_TEXT) {
            assert(drawing.commands[i].text_style.family == 7 &&
                   drawing.commands[i].text_style.weight == CUI_TEXT_WEIGHT_BOLD &&
                   drawing.commands[i].text_style.italic &&
                   drawing.commands[i].text_style.monospace);
            found = true;
        }
    assert(found);
    o.no_wrap = true;
    cui_edit_select(edit, 0, 0);
    frame(ui, edit, &state, o);
    cui_edit_select(edit, 8, 8);
    cui_focus(ui, 10);
    frame(ui, edit, &state, o);
    assert(state.maximum_x == 41 && state.scroll_x == 41);
    p.width = 3;
    cui_text_metrics_changed(ui);
    frame(ui, edit, &state, o);
    assert(state.lines[0].width == 48 && state.maximum_x == 9 && state.scroll_x == 9);
    o.text_style.family = 0;
    frame(ui, edit, &state, o);
    assert(state.lines[0].width == 24 && state.scroll_x == 0);
    cui_textarea_options scaled = {.width = 400, .height = 200, .text_style = o.text_style};
    for (int size = CUI_DESIGN_XS; size <= CUI_DESIGN_9XL; ++size) {
        scaled.design_size = (cui_design_size)size;
        cui_design_metrics metrics;
        assert(cui_design_measure(scaled.design_size, 1, &metrics));
        assert(frame(ui, edit, &state, scaled).error == CUI_TEXTAREA_OK);
        assert(state.font_size == metrics.font_size && state.line_height == metrics.line_height);
        assert(state.viewport.w == 400 - 2 * (metrics.padding_x + 1));
        for (size_t i = 0; i < drawing.count; ++i)
            if (drawing.commands[i].type == CUI_DRAW_TEXT)
                assert(drawing.commands[i].font_size == metrics.font_size &&
                       drawing.commands[i].text_style.monospace);
    }
    o.text_style.weight = (cui_text_weight)99;
    cui_edit_state saved = cui_edit_get_state(edit);
    assert(frame(ui, edit, &state, o).error == CUI_TEXTAREA_INVALID);
    assert(cui_edit_get_state(edit).revision == saved.revision);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static bool scoped_font_metrics(void *user, float size, cui_text_style style,
                                cui_font_metrics *out) {
    (void)user;
    const float extra = style.family == 7 ? 9 : 3;
    *out = (cui_font_metrics){.ascent = size, .descent = 2, .line_height = size + extra};
    return true;
}
static void test_scoped_textarea_typography(void) {
    styled_probe p = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .measure_styled = styled_measure, .measure_user = &p, .font_metrics = scoped_font_metrics});
    const cui_theme theme = cui_theme_light();
    char buffer[64] = "abcdefgh";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_set_reduced_motion(ui, true);
    const cui_textarea_options options = {
        .width = -1, .auto_grow = true, .scrollbar_style = &reflow_hidden};
    cui_text_defaults_v2 scope = {
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_COLOR | CUI_TEXT_DEFAULT_FAMILY |
                  CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 26,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD, .italic = true},
        .color = {17, 39, 71, 255}};
    begin_reflow_row(ui);
    assert(cui_set_text_defaults_v2(ui, scope));
    assert(cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                                  (cui_component_text_handler){0})
               .control.error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 232);
    assert(state.viewport.w == 40 && state.font_size == 18 && state.line_height == 26);
    assert(state.count == 2 && lines[1].start == 4 && cui_bounds(ui, 10).h == 70);
    size_t painted = 0;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *cmd = &drawing.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        assert(cmd->font_size == 18 && cmd->bounds.h == 26);
        assert(cmd->bounds.y == state.viewport.y + 26 * painted + (26 - 18) / 2);
        assert(cmd->text_style.family == 7 && cmd->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
        assert(cmd->text_style.italic && !memcmp(&cmd->color, &scope.color, sizeof scope.color));
        ++painted;
    }
    assert(painted == 2);
    cui_focus(ui, 10);
    cui_event click = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = state.viewport.x + 11,
                       .y = state.viewport.y + 27,
                       .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, click));
    click.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, click));
    text(ui, "X");
    scope.style.family = 0;
    scope.line_height = 0;
    reflow_observer observer = {.ui = ui};
    begin_reflow_row(ui);
    assert(cui_set_text_defaults_v2(ui, scope));
    cui_multiline_event_result result =
        cui_textarea_reflow_v1(ui, 10, &theme, cui_string("Notes"), edit, &state, options,
                               (cui_component_text_handler){observe_reflow, &observer});
    assert(result.control.error == CUI_TEXTAREA_OK && result.change_count == 1);
    end_reflow_row(ui, 212);
    assert(observer.calls == 1 && !strcmp(buffer, "abcdeXfgh"));
    assert(state.count == 1 && state.font_size == 18 && state.line_height == 21);
    assert(cui_bounds(ui, 10).h == 39);
    cui_rect ime;
    assert(cui_text_input_rect(ui, &ime) && ime.y == state.viewport.y);
    assert(ime.x == state.viewport.x + 30 && ime.h == state.line_height);

    /* An explicit component scale keeps its font size and padding. The
     * authored Textarea style overrides each matching field. */
    const cui_textarea_options explicit_options = {
        .width = 100,
        .design_size = CUI_DESIGN_SM,
        .text_style = {.family = 7, .weight = CUI_TEXT_WEIGHT_BOLD},
        .disabled = true};
    cui_design_metrics design;
    assert(cui_design_measure(CUI_DESIGN_SM, theme.font_size / 16, &design));
    begin_reflow_row(ui);
    assert(cui_set_text_defaults_v2(ui, scope));
    assert(
        cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, &state, explicit_options).error ==
        CUI_TEXTAREA_OK);
    end_reflow_row(ui, 40);
    assert(state.font_size == design.font_size && state.line_height == design.font_size + 9);
    assert(state.viewport.w == 100 - 2 * (design.padding_x + 1));
    assert(state.text_style.family == 7 && state.text_style.weight == CUI_TEXT_WEIGHT_BOLD &&
           state.text_style.italic);
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *cmd = &drawing.commands[i];
        if (cmd->type == CUI_DRAW_TEXT)
            assert(!memcmp(&cmd->color, &theme.muted, sizeof theme.muted));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_fold_projection(void) {
    styled_probe p = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &p});
    char buffer[128] = "abcd\r\nxx\r\nyy\r\nzz\r\nend";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    state.viewport.h = 100;
    cui_textarea_fold folds[] = {{0, 3, true}};
    assert(cui_textarea_set_folds(&state, edit, folds, 1));
    cui_textarea_metrics metrics = {14, 20, 0, 0};
    assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 10, true, (cui_text_style){0}) ==
           CUI_TEXTAREA_OK);
    assert(state.count == 5 && lines[0].start == 0 && lines[1].start == 2 && lines[2].start == 14 &&
           lines[3].start == 18 && lines[4].start == 20);
    assert(cui_textarea_hit_test(ui, edit, &state, 1, 41) == 14);
    folds[0].end_line = SIZE_MAX;
    assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 10, true, (cui_text_style){0}) ==
           CUI_TEXTAREA_INVALID);
    folds[0].end_line = 3;
    cui_edit_select(edit, 6, 8);
    assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 10, true, (cui_text_style){0}) ==
           CUI_TEXTAREA_OK);
    assert(!folds[0].collapsed && state.count == 7 && state.caret_line == 2);
    assert(cui_textarea_set_folds(&state, edit, NULL, 0));
    assert(!state.fold_count);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_grapheme_geometry(void) {
    styled_probe probe = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &probe});
    const char *clusters[] = {"é", "👩🏽‍💻", "🇨🇭", "क्‍ष", "각", " ́"};
    for (size_t i = 0; i < sizeof clusters / sizeof clusters[0]; i++) {
        char buffer[128] = "A";
        strcat(buffer, clusters[i]);
        strcat(buffer, "Z");
        cui_edit *edit = editor(buffer, sizeof buffer);
        cui_textarea_line lines[32];
        cui_textarea_state state;
        assert(cui_textarea_state_init(&state, lines, 32));
        state.viewport = (cui_rect){0, 0, 100, 100};
        cui_textarea_metrics metrics = {14, 20, 0, 0};
        /* A cluster wider than the viewport occupies an overflowing row as a
         * whole; neither wrapping nor pointer hit testing splits it. */
        assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 5, true, (cui_text_style){0}) ==
               CUI_TEXTAREA_OK);
        assert(state.count == 3);
        assert(lines[0].end == 1 && lines[1].start == 1);
        assert(lines[1].end == 1 + strlen(clusters[i]));
        for (size_t row = 0; row < state.count; row++) {
            assert(cui_grapheme_boundary(cui_edit_get_text(edit), lines[row].start));
            assert(cui_grapheme_boundary(cui_edit_get_text(edit), lines[row].end));
            for (int x = 0; x < 100; x++)
                assert(cui_grapheme_boundary(
                    cui_edit_get_text(edit),
                    cui_textarea_hit_test(ui, edit, &state, (float)x, row * 20.f + 1)));
        }
        assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 100, false, (cui_text_style){0}) ==
               CUI_TEXTAREA_OK);
        for (int x = 0; x < 100; x++)
            assert(cui_grapheme_boundary(cui_edit_get_text(edit),
                                         cui_textarea_hit_test(ui, edit, &state, (float)x, 1)));
        cui_edit_destroy(edit);
    }
    char buffer[128] = "AéZ\nA👩🏽‍💻Z";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options options = {.width = 220, .height = 100, .no_wrap = true};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(cui_edit_select(edit, 1, 1) == CUI_EDIT_OK);
    cui_focus(ui, 10);
    key(ui, CUI_KEY_RIGHT, 0);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(cui_edit_get_state(edit).cursor == 4);
    key(ui, CUI_KEY_DOWN, 0);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(cui_grapheme_boundary(cui_edit_get_text(edit), cui_edit_get_state(edit).cursor));
    size_t emoji_end = strlen(buffer) - 1;
    assert(cui_edit_select(edit, emoji_end, emoji_end) == CUI_EDIT_OK);
    key(ui, CUI_KEY_LEFT, CUI_MOD_SHIFT);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(cui_edit_get_state(edit).cursor == 7);
    assert(cui_edit_get_state(edit).anchor == emoji_end);
    key(ui, CUI_KEY_DELETE, 0);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(strcmp(buffer, "AéZ\nAZ") == 0);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_vertical_selection_document_edges(void) {
    styled_probe probe = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &probe});
    for (unsigned mode = 0; mode < 4; mode++) {
        char buffer[128];
        strcpy(buffer, mode == 0   ? "abcde\nfghij\nklmno"
                       : mode == 1 ? "abcdefghijklmnopq"
                       : mode == 2 ? "abcde\r\nfghij\r\nklmno"
                                   : "abcdefghijklmnopq");
        cui_edit *edit = editor(buffer, sizeof buffer);
        cui_textarea_line lines[32];
        cui_textarea_state state;
        assert(cui_textarea_state_init(&state, lines, 32));
        cui_textarea_options options = {
            .width = 40, .height = 100, .no_wrap = mode != 1, .readonly = mode == 3};
        assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
        uint64_t revision = cui_edit_get_state(edit).revision;
        cui_focus(ui, 10);
        assert(cui_edit_select(edit, 1, 1) == CUI_EDIT_OK);
        key(ui, CUI_KEY_UP, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 1);
        key(ui, CUI_KEY_UP, CUI_MOD_SHIFT);
        assert(frame(ui, edit, &state, options).selection_changed);
        assert(cui_edit_get_state(edit).cursor == 0 && cui_edit_get_state(edit).anchor == 1);
        key(ui, CUI_KEY_UP, CUI_MOD_SHIFT);
        assert(!frame(ui, edit, &state, options).selection_changed);
        size_t last = state.lines[state.count - 1].start + 1;
        assert(last < strlen(buffer));
        assert(cui_edit_select(edit, last, last) == CUI_EDIT_OK);
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == last);
        key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
        assert(frame(ui, edit, &state, options).selection_changed);
        assert(cui_edit_get_state(edit).cursor == strlen(buffer));
        assert(cui_edit_get_state(edit).anchor == last);
        /* Selection orientation never changes the sticky anchor. */
        assert(cui_edit_select(edit, 0, last) == CUI_EDIT_OK);
        key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == strlen(buffer));
        assert(cui_edit_get_state(edit).anchor == 0);
        assert(cui_edit_get_state(edit).revision == revision);
        assert(!cui_edit_get_state(edit).can_undo);
        options.disabled = true;
        assert(cui_edit_select(edit, 1, 1) == CUI_EDIT_OK);
        key(ui, CUI_KEY_UP, CUI_MOD_SHIFT);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 1 && cui_edit_get_state(edit).anchor == 1);
        cui_edit_destroy(edit);
    }
    char buffer[128] = "abcde\nfghij\nklmno\npqrst\nuvwxy";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_fold fold = {0, 4, true};
    assert(cui_textarea_set_folds(&state, edit, &fold, 1));
    cui_textarea_options options = {.width = 100, .height = 80, .no_wrap = true};
    frame(ui, edit, &state, options);
    assert(state.count == 2);
    cui_focus(ui, 10);
    cui_edit_select(edit, 1, 1);
    key(ui, CUI_KEY_UP, CUI_MOD_SHIFT);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 0 && fold.collapsed);
    cui_edit_select(edit, 25, 25);
    key(ui, CUI_KEY_DOWN, CUI_MOD_SHIFT);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == strlen(buffer) && fold.collapsed);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_unicode_word_keyboard(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[128] = "one,  two";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_options options = {.width = 200, .no_wrap = true};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    cui_edit_select(edit, 0, 0);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).selection_changed);
    assert(cui_edit_get_state(edit).cursor == 3);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_ALT | CUI_MOD_SHIFT);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 4 && cui_edit_get_state(edit).anchor == 3);
    key(ui, CUI_KEY_DELETE, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed);
    assert(!strcmp(buffer, "one  two"));
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(!strcmp(buffer, "one,  two"));
    assert(cui_edit_get_state(edit).cursor == 4 && cui_edit_get_state(edit).anchor == 3);
    options.readonly = true;
    uint64_t revision = cui_edit_get_state(edit).revision;
    key(ui, CUI_KEY_BACKSPACE, CUI_MOD_CTRL);
    assert(!frame(ui, edit, &state, options).changed);
    assert(cui_edit_get_state(edit).revision == revision && !strcmp(buffer, "one,  two"));
    key(ui, CUI_KEY_RIGHT, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 9);
    key(ui, CUI_KEY_LEFT, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 6);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_vertical_selection_collapse(void) {
    styled_probe probe = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &probe});
    char buffer[128] = "abcde\nfghij\nklmno\npqrst";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options options = {.width = 100, .height = 100, .no_wrap = true};
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    for (unsigned reversed = 0; reversed < 2; reversed++) {
        cui_edit_select(edit, reversed ? 15 : 8, reversed ? 8 : 15);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_UP, 0);
        assert(frame(ui, edit, &state, options).selection_changed);
        assert(cui_edit_get_state(edit).cursor == 0 && cui_edit_get_state(edit).anchor == 0);
        assert(state.preferred_x == 0);
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 6);
        cui_edit_select(edit, reversed ? 15 : 8, reversed ? 8 : 15);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 21 && cui_edit_get_state(edit).anchor == 21);
        assert(state.preferred_x == 15);
    }
    /* Exact frozen byte-biased Up calculation when selection begins at a
     * logical line start: floor(start-2), then move one visible row. */
    cui_edit_select(edit, 12, 16);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_UP, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 4);
    /* Page motion is explicitly non-collapsing in the frozen reference. */
    cui_edit_select(edit, 15, 8);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_PAGEDOWN, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 20 && cui_edit_get_state(edit).anchor == 20);
    options.readonly = true;
    cui_edit_select(edit, 15, 8);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_DOWN, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 21);
    options.disabled = true;
    cui_edit_select(edit, 8, 15);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_UP, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 15 && cui_edit_get_state(edit).anchor == 8);
    assert(cui_edit_get_state(edit).revision == 0 && !cui_edit_get_state(edit).can_undo);
    cui_edit_destroy(edit);
    strcpy(buffer, "abcdefghijklmnopqrst");
    edit = editor(buffer, sizeof buffer);
    assert(cui_textarea_state_init(&state, lines, 32));
    options = (cui_textarea_options){.width = 40, .height = 100};
    frame(ui, edit, &state, options);
    assert(state.count == 7 && lines[2].start == 6 && lines[4].start == 12);
    cui_focus(ui, 10);
    for (unsigned reversed = 0; reversed < 2; reversed++) {
        cui_edit_select(edit, reversed ? 13 : 8, reversed ? 8 : 13);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_UP, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 3);
        cui_edit_select(edit, reversed ? 13 : 8, reversed ? 8 : 13);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 16);
        /* The end of a wrap row and start of the next share byte9. Only an
         * active endpoint with upstream affinity retains the previous row. */
        cui_edit_select(edit, reversed ? 9 : 4, reversed ? 4 : 9);
        frame(ui, edit, &state, options);
        state.upstream_affinity = !reversed;
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 12 && cui_edit_get_state(edit).anchor == 12);
        assert(state.caret_line == (reversed ? 4 : 3));
        assert(state.upstream_affinity == !reversed);
        assert(state.preferred_x == (reversed ? 0 : 15));
    }
    cui_edit_destroy(edit);
    strcpy(buffer, "abcde\nfghij\nklmno\npqrst\nuvwxy\nzABCD");
    edit = editor(buffer, sizeof buffer);
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_fold fold = {1, 4, true};
    assert(cui_textarea_set_folds(&state, edit, &fold, 1));
    options = (cui_textarea_options){.width = 100, .height = 100, .no_wrap = true};
    frame(ui, edit, &state, options);
    assert(state.count == 4);
    cui_focus(ui, 10);
    for (unsigned reversed = 0; reversed < 2; reversed++) {
        cui_edit_select(edit, reversed ? 26 : 24, reversed ? 24 : 26);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_UP, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 5 && fold.collapsed);
        cui_edit_select(edit, reversed ? 26 : 24, reversed ? 24 : 26);
        frame(ui, edit, &state, options);
        key(ui, CUI_KEY_DOWN, 0);
        frame(ui, edit, &state, options);
        assert(cui_edit_get_state(edit).cursor == 32 && fold.collapsed);
    }
    assert(cui_edit_get_state(edit).revision == 0 && !cui_edit_get_state(edit).can_undo);
    cui_edit_destroy(edit);
    strcpy(buffer, "abcde\néXYZ\nabcde");
    edit = editor(buffer, sizeof buffer);
    assert(cui_textarea_state_init(&state, lines, 32));
    frame(ui, edit, &state, options);
    cui_focus(ui, 10);
    cui_edit_select(edit, 9, 15);
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_UP, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 0);
    cui_edit_select(edit, 0, 7); /* scalar endpoint inside e + combining mark */
    frame(ui, edit, &state, options);
    key(ui, CUI_KEY_DOWN, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 16);
    assert(cui_grapheme_boundary(cui_edit_get_text(edit), cui_edit_get_state(edit).cursor));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_atomic_inline_tokens(void) {
    styled_probe probe = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &probe});
    char buffer[128] = "Hello @Mary Jane!";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_edit_token_span span = {
        6, 16, {cui_string("mary"), cui_string("@Mary Jane"), cui_string("Mary")}};
    assert(cui_edit_set_tokens(edit, &span, 1) == CUI_EDIT_OK);
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_textarea_options options = {.width = 240, .no_wrap = true};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    assert(count == 1 && !semantics[0].details.handles_tab);
    assert(cui_textarea_hit_test(ui, edit, &state, state.viewport.x + 45, state.viewport.y + 1) ==
           6);
    cui_focus(ui, 10);
    cui_edit_select(edit, 6, 6);
    key(ui, CUI_KEY_RIGHT, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 16);
    key(ui, CUI_KEY_LEFT, CUI_MOD_CTRL | CUI_MOD_SHIFT);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 6 && cui_edit_get_state(edit).anchor == 16);
    key(ui, CUI_KEY_BACKSPACE, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed);
    assert(!strcmp(buffer, "Hello !") && cui_edit_get_content(edit).token_count == 0);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    frame(ui, edit, &state, options);
    assert(!strcmp(buffer, "Hello @Mary Jane!") && cui_edit_get_content(edit).token_count == 0);
    assert(cui_edit_set_tokens(edit, &span, 1) == CUI_EDIT_OK);
    options.readonly = true;
    cui_edit_select(edit, 6, 6);
    key(ui, CUI_KEY_RIGHT, 0);
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 16);
    key(ui, CUI_KEY_BACKSPACE, CUI_MOD_CTRL);
    assert(!frame(ui, edit, &state, options).changed);
    assert(cui_edit_get_content(edit).token_count == 1 && !strcmp(buffer, "Hello @Mary Jane!"));
    options.readonly = false;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = state.viewport.x + 45,
                                           .y = state.viewport.y + 1,
                                           .pointer_button = CUI_POINTER_PRIMARY}));
    frame(ui, edit, &state, options);
    assert(cui_edit_get_state(edit).cursor == 6 && cui_edit_get_state(edit).anchor == 6);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = state.viewport.x + 45,
                                           .y = state.viewport.y + 1,
                                           .pointer_button = CUI_POINTER_PRIMARY}));
    frame(ui, edit, &state, options);
    /* An inline atom remains one row even when its raw text is wider than the
     * viewport; no visual wrap boundary may split an annotation. */
    options.width = 40;
    options.no_wrap = false;
    frame(ui, edit, &state, options);
    bool whole = false;
    for (size_t i = 0; i < state.count; i++) {
        assert(!(lines[i].start > 6 && lines[i].start < 16));
        assert(!(lines[i].end > 6 && lines[i].end < 16));
        whole |= lines[i].start == 6 && lines[i].end == 16;
    }
    assert(whole);
    uint64_t revision = cui_edit_get_state(edit).revision;
    size_t cursor = cui_edit_get_state(edit).cursor;
    span.end = SIZE_MAX; /* simulated invalid borrowed range */
    key(ui, CUI_KEY_DELETE, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_INVALID);
    assert(cui_edit_get_state(edit).revision == revision &&
           cui_edit_get_state(edit).cursor == cursor);
    assert(!strcmp(buffer, "Hello @Mary Jane!"));
    semantics = cui_semantics(ui, &count);
    assert(count == 0);
    assert(cui_edit_set_tokens(edit, NULL, 0) == CUI_EDIT_OK);
    span.end = 16;
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void compare_incremental_rows(cui_context *ui, cui_edit *edit, cui_textarea_state *cached,
                                     float width) {
    cui_textarea_line fresh_lines[128];
    cui_textarea_state fresh;
    assert(cui_textarea_state_init(&fresh, fresh_lines, 128));
    cui_textarea_metrics metrics = {14, 20, 0, 0};
    assert(cui_textarea_layout(ui, edit, cached, metrics, width, true) == CUI_TEXTAREA_OK);
    assert(cui_textarea_layout(ui, edit, &fresh, metrics, width, true) == CUI_TEXTAREA_OK);
    assert(cached->count == fresh.count);
    for (size_t i = 0; i < fresh.count; ++i)
        assert(cached->lines[i].start == fresh.lines[i].start &&
               cached->lines[i].end == fresh.lines[i].end &&
               cached->lines[i].next == fresh.lines[i].next &&
               cached->lines[i].width == fresh.lines[i].width &&
               cached->lines[i].hard_break == fresh.lines[i].hard_break);
}
static void test_incremental_wrap_reflow(void) {
    styled_probe probe = {.width = 5};
    cui_context *ui = cui_create((cui_config){
        .width = 400, .height = 300, .measure_styled = styled_measure, .measure_user = &probe});
    char buffer[256] = "one two three four five\nabcde fg hij\nZ";
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = buffer,
                                                       .capacity = sizeof buffer,
                                                       .multiline = true,
                                                       .history_bytes = 1024,
                                                       .max_history_steps = 4});
    cui_textarea_line lines[128];
    cui_textarea_state cached;
    assert(ui && edit && cui_textarea_state_init(&cached, lines, 128));
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_replace_range(edit, 4, 4, cui_string("wide ")) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_replace_range(edit, 5, 5, cui_string("\n")) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_replace_range(edit, 0, 3, cui_string("A")) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_undo(edit) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_redo(edit) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    assert(cui_edit_replace_range(edit, 2, 2, cui_string("x")) == CUI_EDIT_OK);
    assert(cui_edit_replace_range(edit, 3, 3, cui_string("y")) == CUI_EDIT_OK);
    compare_incremental_rows(ui, edit, &cached, 35);
    cui_destroy(ui);
    cui_edit_destroy(edit);
}
static void test_large_document_viewport(void) {
    const size_t rows = 200000, bytes = rows * 2;
    styled_probe probe = {.width = 5};
    char *buffer = malloc(bytes + 64);
    cui_textarea_line *lines = malloc((rows + 4) * sizeof(*lines));
    assert(buffer && lines);
    for (size_t i = 0; i < rows; ++i) {
        buffer[2 * i] = 'a';
        buffer[2 * i + 1] = '\n';
    }
    buffer[bytes] = 0;
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = buffer,
                                                       .capacity = bytes + 64,
                                                       .multiline = true,
                                                       .history_bytes = 4 * (bytes + 64),
                                                       .max_history_steps = 4});
    assert(edit);
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, rows + 4));
    cui_context *ui = cui_create((cui_config){.width = 400,
                                              .height = 300,
                                              .frame_bytes = 4096,
                                              .measure_styled = styled_measure,
                                              .measure_user = &probe});
    assert(ui);
    cui_focus(ui, 10);
    cui_textarea_options options = {.width = 180, .height = 80};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.count == rows + 1 && state.maximum_y > 1000000);
    unsigned initial_calls = probe.calls;
    assert(initial_calls >= rows);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(probe.calls - initial_calls < 1000);
    float earlier_maximum = state.maximum_y;
    options.height = 120;
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.maximum_y < earlier_maximum && probe.calls - initial_calls < 1000);
    initial_calls = probe.calls;
    assert(cui_edit_select(edit, bytes - 2, bytes - 2) == CUI_EDIT_OK);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.scroll_y > 0 && state.caret_line == rows - 1);
    assert(probe.calls - initial_calls < 1000);
    cui_text_metrics_changed(ui);
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(probe.calls - initial_calls >= rows);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"}));
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(buffer[bytes - 2] == 'z' && buffer[bytes - 1] == 'a');
    assert(probe.calls - initial_calls < 1000);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_BACKSPACE}));
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(buffer[bytes - 2] == 'a' && probe.calls - initial_calls < 1000);
    assert(cui_edit_replace_range(edit, bytes - 2, bytes - 2, cui_string("z\n")) == CUI_EDIT_OK);
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.count == rows + 2 && probe.calls - initial_calls < 1000);
    assert(cui_edit_undo(edit) == CUI_EDIT_OK);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.count == rows + 1);
    assert(cui_edit_redo(edit) == CUI_EDIT_OK);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.count == rows + 2);
    assert(cui_edit_replace_range(edit, bytes / 2, bytes / 2, cui_string("Q")) == CUI_EDIT_OK);
    initial_calls = probe.calls;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(probe.calls - initial_calls > rows / 2 && probe.calls - initial_calls < rows * 2);

    /* Width changes need not measure the entire document in no-wrap mode. */
    size_t end = cui_edit_get_state(edit).length;
    const cui_str tail = cui_string("012345678901234567890123456789012345678901234567");
    assert(cui_edit_replace_range(edit, end, end, tail) == CUI_EDIT_OK);
    end += tail.length;
    assert(cui_edit_select(edit, end, end) == CUI_EDIT_OK);
    options.no_wrap = true;
    options.width = 180;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.count == rows + 2 && state.widest_width == tail.length * probe.width);
    assert(state.scroll_x == state.maximum_x && state.maximum_x > 0);
    size_t caret_row = state.caret_line;
    const float widths[] = {400, 130, 260, 160};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        options.width = widths[i];
        initial_calls = probe.calls;
        assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
        assert(probe.calls - initial_calls < 1000);
        assert(state.wrap_width == widths[i] - 22 && state.viewport.w == state.wrap_width);
        assert(state.maximum_x == fmaxf(0, state.widest_width + 1 - state.viewport.w));
        assert(state.scroll_x == state.maximum_x && state.caret_line == caret_row);
        cui_rect caret;
        assert(cui_text_input_rect(ui, &caret));
        assert(caret.x + caret.w <= state.viewport.x + state.viewport.w);
    }
    options.width = 200;
    initial_calls = probe.calls;
    assert(cui_edit_replace_range(edit, end, end, cui_string("xyz")) == CUI_EDIT_OK);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.widest_width == (tail.length + 3) * probe.width);
    assert(probe.calls - initial_calls < 1000);
    const cui_theme theme = cui_theme_light();
    key(ui, CUI_KEY_END, CUI_MOD_CTRL);
    initial_calls = probe.calls;
    assert(submit_unwrapped(ui, &theme, edit, &state, &reflow_hidden).error == CUI_TEXTAREA_OK);
    end_reflow_row(ui, 160);
    assert(probe.calls - initial_calls < 1000 && state.viewport.w == 112);
    assert(state.scroll_x == state.maximum_x && state.scroll_y == state.maximum_y);
    size_t painted = 0;
    for (size_t i = 0; i < drawing.count; ++i) {
        const cui_draw_command *command = &drawing.commands[i];
        if (command->type != CUI_DRAW_TEXT)
            continue;
        assert(command->text.length == tail.length + 3);
        assert(memcmp(command->text.data, tail.data, tail.length) == 0);
        assert(memcmp(command->text.data + tail.length, "xyz", 3) == 0);
        assert(command->bounds.x == state.viewport.x - state.scroll_x);
        ++painted;
    }
    assert(painted == 1);
    cui_destroy(ui);
    cui_edit_destroy(edit);
    free(lines);
    free(buffer);
}
static void test_ime_virtual_rows(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char document[256] = "original", preedit[64], view[320];
    cui_edit *edit = editor(document, sizeof(document));
    cui_textarea_line rows[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, rows, 32));
    cui_edit_composition composition = {.buffer = preedit,
                                        .capacity = sizeof(preedit),
                                        .view_buffer = view,
                                        .view_capacity = sizeof(view)};
    state.composition = &composition;
    cui_textarea_options options = {.width = 180, .rows = 3};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, 0, 8) == CUI_EDIT_OK);
    cui_event update = {.type = CUI_EVENT_COMPOSITION_UPDATE,
                        .text_data = "a\n\xf0\x9f\x98\x80",
                        .text_length = 6,
                        .composition_anchor = 2,
                        .composition_cursor = 6};
    assert(cui_queue_event(ui, update));
    cui_textarea_result result = frame(ui, edit, &state, options);
    assert(result.error == CUI_TEXTAREA_OK && !result.changed && composition.active);
    assert(!strcmp(document, "original") && state.count == 2 && rows[1].end == 6);
    assert(state.cursor == 6 && state.anchor == 2 && state.caret_line == 1);
    cui_rect caret;
    assert(cui_text_input_rect(ui, &caret) && caret.w == 1 && caret.h > 0);
    bool drawn = false;
    for (size_t i = 0; i < drawing.count; i++)
        if (drawing.commands[i].type == CUI_DRAW_TEXT && drawing.commands[i].text.length == 4 &&
            !memcmp(drawing.commands[i].text.data, "\xf0\x9f\x98\x80", 4))
            drawn = true;
    assert(drawn);
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK && state.count == 2);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    assert(!frame(ui, edit, &state, options).changed && composition.active);
    options.readonly = true;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK && !composition.active);
    assert(state.count == 1 && !strcmp(document, "original"));
    options.readonly = false;
    assert(cui_queue_event(ui, update));
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    update.type = CUI_EVENT_COMPOSITION_COMMIT;
    assert(cui_queue_event(ui, update));
    result = frame(ui, edit, &state, options);
    assert(result.changed && !composition.active && strlen(document) == 6);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && !strcmp(document, "original"));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_ime_large_default_document(void) {
    const size_t length = 200005, capacity = 220000;
    char *document = malloc(capacity);
    cui_textarea_line *rows = calloc(45000, sizeof(*rows));
    assert(document && rows);
    for (size_t i = 0; i < length; i++)
        document[i] = (i % 5 == 4) ? '\n' : 'a';
    document[length] = 0;
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = document,
                                                       .capacity = capacity,
                                                       .multiline = true,
                                                       .history_bytes = capacity * 4,
                                                       .max_history_steps = 3});
    assert(edit);
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, rows, 45000));
    cui_textarea_options options = {.width = 180, .height = 120, .no_wrap = true};
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    cui_focus(ui, 10);
    assert(cui_edit_select(edit, length, length) == CUI_EDIT_OK);
    cui_event update = {.type = CUI_EVENT_COMPOSITION_UPDATE,
                        .text_data = "\xf0\x9f\x98\x80",
                        .text_length = 4,
                        .composition_anchor = 4,
                        .composition_cursor = 4};
    assert(cui_queue_event(ui, update));
    cui_textarea_result result = frame(ui, edit, &state, options);
    assert(result.error == CUI_TEXTAREA_OK && result.edit_error == CUI_EDIT_OK && !result.changed);
    assert(state.composition_owned && state.composition->grow_view && state.composition->active);
    assert(cui_edit_composition_view(edit, state.composition).length > 200000 &&
           state.cursor == length + 4);
    assert(strlen(document) == length && state.scroll_y > 0 && state.caret_line == state.count - 1);
    const char *snapshot = cui_edit_composition_view(edit, state.composition).data;
    assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK &&
           cui_edit_composition_view(edit, state.composition).data == snapshot);
    update.type = CUI_EVENT_COMPOSITION_COMMIT;
    assert(cui_queue_event(ui, update));
    assert(frame(ui, edit, &state, options).changed && strlen(document) == length + 4);
    key(ui, CUI_KEY_Z, CUI_MOD_CTRL);
    assert(frame(ui, edit, &state, options).changed && strlen(document) == length);
    cui_edit_destroy(edit);
    cui_destroy(ui);
    free(rows);
    free(document);
}
static void test_overlay_scrollbars(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    char buffer[256] =
        "A very long unwrapped first line with horizontal overflow\n2\n3\n4\n5\n6\n7\n8\n9";
    cui_edit *edit = editor(buffer, sizeof(buffer));
    cui_textarea_line lines[32];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 32));
    cui_scrollbar_style style = {.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 12};
    cui_textarea_options options = {
        .width = 180, .rows = 3, .no_wrap = true, .scrollbar_style = &style};
    for (unsigned i = 0; i < 3; i++)
        assert(frame(ui, edit, &state, options).error == CUI_TEXTAREA_OK);
    assert(state.maximum_x > 0 && state.maximum_y > 0);
    cui_rect bounds = cui_bounds(ui, cui_scrollbar_id(10, true));
    assert(bounds.w == 12 && bounds.h > 0);
    assert(cui_bounds(ui, cui_scrollbar_id(10, false)).h == 12);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = bounds.x + bounds.w / 2,
                                           .y = bounds.y + bounds.h - 14}));
    frame(ui, edit, &state, options);
    assert(state.scroll_y > 0);
    assert(cui_bounds(ui, cui_scrollbar_id(10, true)).y == bounds.y);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = bounds.x, .y = bounds.y}));
    style.visibility = CUI_SCROLLBAR_HIDDEN;
    frame(ui, edit, &state, options);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        assert(semantics[i].id != cui_scrollbar_id(10, true) &&
               semantics[i].id != cui_scrollbar_id(10, false));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
int main(void) {
    test_host_text_selection();
    test_host_text_range_replacement();
    test_public_visual_lines();
    test_resolved_viewport_width();
    test_flexible_row_rewrap();
    test_flexible_row_keeps_submitted_text();
    test_opt_in_reflow();
    test_annotated_sibling_reflow();
    test_reflow_scroll_and_preedit();
    test_tall_reflow_viewport();
    test_unwrapped_sibling_reflow();
    test_reflow_exhausts_rows_at_resolved_width();
    test_capped_grow_column_rewrap();
    test_grow_clipped_ancestor_rewrap();
    test_percentage_column_rewrap();
    test_percentage_row_gap_follows_completed_layout();
    test_resize_uses_displayed_rows_for_pointer_input();
    test_default_width_rewrap();
    test_resize_keeps_visible_caret();
    test_wrap_edge_caret();
    test_overlay_scrollbars();
    test_ime_large_default_document();
    test_ime_virtual_rows();
    test_incremental_wrap_reflow();
    test_large_document_viewport();
    test_atomic_inline_tokens();
    test_vertical_selection_collapse();
    test_unicode_word_keyboard();
    test_vertical_selection_document_edges();
    test_grapheme_geometry();
    test_fold_projection();
    test_complete_text_style();
    test_scoped_textarea_typography();
    test_repeated_down_visible_rows();
    test_composition_navigation();
    test_tab_indent_and_focus();
    test_submit_and_horizontal();
    test_metrics_and_layout();
    test_editing_navigation_scroll();
    test_pointer_readonly_disabled();
    test_capacity_utf8_and_styles();
    return 0;
}
