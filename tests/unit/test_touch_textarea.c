/* SPDX-License-Identifier: MIT */
#include "cui/cui_textarea.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static cui_textarea_result frame(cui_context *ui, cui_edit *edit, cui_textarea_state *state) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_textarea_result result = cui_textarea(ui, 10, &theme, cui_string("Notes"), edit, state,
                                              (cui_textarea_options){.width = 200, .rows = 5});
    assert(result.error == CUI_TEXTAREA_OK);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void touch(cui_context *ui, cui_event_type type, float x, float y) {
    assert(cui_queue_event(
        ui, (cui_event){
                .type = type, .pointer_type = CUI_POINTER_TOUCH, .pointer_id = 9, .x = x, .y = y}));
}
int main(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    char document[128];
    for (size_t i = 0; i < 79; ++i)
        document[i] = i % 2 ? '\n' : 'a';
    document[79] = 0;
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = document,
                                                       .capacity = sizeof(document),
                                                       .multiline = true,
                                                       .history_bytes = 8192,
                                                       .max_history_steps = 32});
    assert(edit);
    cui_textarea_line lines[64];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 64));
    char preedit[128], view[256];
    cui_edit_composition composition = {.buffer = preedit,
                                        .capacity = sizeof(preedit),
                                        .view_buffer = view,
                                        .view_capacity = sizeof(view)};
    state.composition = &composition;
    frame(ui, edit, &state);
    cui_focus(ui, 10);
    cui_edit_select(edit, 0, 0);
    frame(ui, edit, &state);
    assert(cui_edit_select(edit, 65, 79) == CUI_EDIT_OK);
    frame(ui, edit, &state);
    assert(state.scroll_y == state.maximum_y && state.scroll_y > 35);
    const float x = state.viewport.x + 10, y = state.viewport.y + state.viewport.h - 3;
    const float before = state.scroll_y;
    const cui_edit_state selected = cui_edit_get_state(edit);
    touch(ui, CUI_EVENT_POINTER_DOWN, x, y);
    assert(!frame(ui, edit, &state).selection_changed && state.scroll_y == before);
    touch(ui, CUI_EVENT_POINTER_MOVE, x, y + 35);
    cui_textarea_result pan = frame(ui, edit, &state);
    assert(pan.scrolled && !pan.selection_changed && !pan.changed);
    /* Capture cancellation must not reveal the caret and undo the user's pan. */
    assert(fabsf(state.scroll_y - (before - 35)) < .01f);
    assert(!state.dragging && !composition.active);
    touch(ui, CUI_EVENT_POINTER_UP, x, y + 35);
    assert(!frame(ui, edit, &state).selection_changed);
    frame(ui, edit, &state);
    assert(fabsf(state.scroll_y - (before - 35)) < .01f);
    cui_edit_state current = cui_edit_get_state(edit);
    assert(current.anchor == selected.anchor && current.cursor == selected.cursor);

    touch(ui, CUI_EVENT_POINTER_DOWN, x, y - 20);
    assert(!frame(ui, edit, &state).selection_changed);
    touch(ui, CUI_EVENT_CANCEL, x, y - 20);
    assert(!frame(ui, edit, &state).selection_changed);
    assert(fabsf(state.scroll_y - (before - 35)) < .01f);

    touch(ui, CUI_EVENT_POINTER_DOWN, x, y - 20);
    assert(!frame(ui, edit, &state).selection_changed);
    touch(ui, CUI_EVENT_POINTER_UP, x, y - 20);
    cui_textarea_result tap = frame(ui, edit, &state);
    assert(tap.selection_changed && !tap.changed && !state.dragging);
    current = cui_edit_get_state(edit);
    assert(current.anchor == current.cursor && current.cursor < selected.cursor &&
           current.revision == selected.revision && strlen(document) == 79);
    assert(!frame(ui, edit, &state).selection_changed);
    cui_edit_destroy(edit);
    cui_destroy(ui);
    return 0;
}
