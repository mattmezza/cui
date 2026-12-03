/* SPDX-License-Identifier: MIT */
#include "../../src/core/cui_column_width_internal.h"
#include "cui/cui_resizable.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static unsigned completed;
static void resize_completed(void *user, const cui_resizable_state *state) {
    assert(user == &completed && state->active_handle == 0 && !state->dragging);
    completed++;
}
static void near(float a, float b) {
    assert(fabsf(a - b) < .01f);
}
static void test_handle_geometry(void) {
    for (int axis = 0; axis < 2; axis++)
        for (int edge = 0; edge < 3; edge++) {
            cui_rect band, line;
            assert(cui_resize_handle_rectangles((cui_resizable_axis)axis, (cui_resize_edge)edge,
                                                (cui_size){200, 200}, &band, &line));
            float size = edge == CUI_RESIZE_STRADDLE ? 9 : 5;
            float start = edge == CUI_RESIZE_STRADDLE ? -4 : edge == CUI_RESIZE_LEADING ? 0 : 195;
            near(axis == 0 ? band.w : band.h, size);
            near(axis == 0 ? band.x : band.y, start);
            near(axis == 0 ? line.x : line.y, edge == CUI_RESIZE_TRAILING ? 199 : 0);
            near(axis == 0 ? line.w : line.h, 1);
        }
    cui_rect band = {1, 2, 3, 4}, line = {5, 6, 7, 8};
    assert(!cui_resize_handle_rectangles(CUI_RESIZABLE_HORIZONTAL, CUI_RESIZE_LEADING,
                                         (cui_size){NAN, 200}, &band, &line));
    assert(band.x == 1 && line.x == 5);
}
static void test_model(void) {
    cui_resizable_state state;
    cui_resizable_slot storage[4];
    assert(!cui_resizable_state_init(NULL, storage, 4));
    assert(!cui_resizable_state_init(&state, storage, 0));
    assert(cui_resizable_state_init(&state, storage, 4));
    cui_resizable_panel panels[] = {cui_resizable_panel_default(10),
                                    cui_resizable_panel_default(11)};
    assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    near(storage[0].size, 200);
    near(storage[1].size, 200);
    state.on_resize = resize_completed;
    state.resize_user = &completed;
    completed = 0;
    assert(cui_resizable_resize_panel(&state, 0, 220));
    near(storage[0].size, 220);
    near(storage[1].size, 180);
    assert(completed == 1);
    assert(cui_resizable_resize_panel(&state, 1, 210));
    near(storage[0].size, 190);
    near(storage[1].size, 210);
    assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 800) ==
           CUI_RESIZABLE_OK);
    near(storage[0].size, 380);
    near(storage[1].size, 420);
    panels[0].custom_range = panels[1].custom_range = true;
    panels[0].minimum = panels[1].minimum = 150;
    panels[0].maximum = panels[1].maximum = 300;
    assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 800) ==
           CUI_RESIZABLE_INFEASIBLE);
    assert(!state.fit_constraints);
    near(storage[0].size, 300);
    near(storage[1].size, 300);
    assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 200) ==
           CUI_RESIZABLE_INFEASIBLE);
    near(storage[0].size, 150);
    near(storage[1].size, 150);
    cui_resizable_clear(&state);
    cui_resizable_panel triple[] = {{.id = 20,
                                     .has_initial_size = true,
                                     .initial_size = 150,
                                     .custom_range = true,
                                     .minimum = 100,
                                     .maximum = 400},
                                    {.id = 21,
                                     .has_initial_size = true,
                                     .initial_size = 150,
                                     .custom_range = true,
                                     .minimum = 100,
                                     .maximum = 400},
                                    {.id = 22,
                                     .has_initial_size = true,
                                     .initial_size = 300,
                                     .custom_range = true,
                                     .minimum = 100,
                                     .maximum = 400}};
    assert(cui_resizable_sync(&state, triple, 3, CUI_RESIZABLE_HORIZONTAL, 600) ==
           CUI_RESIZABLE_OK);
    assert(cui_resizable_resize_panel(&state, 1, 50));
    near(storage[0].size, 100);
    near(storage[1].size, 100);
    near(storage[2].size, 400);
    assert(cui_resizable_resize_panel(&state, 0, 400));
    near(storage[0].size, 400);
    near(storage[1].size, 100);
    near(storage[2].size, 100);
    assert(cui_resizable_sync(&state, triple, 3, CUI_RESIZABLE_VERTICAL, 450) == CUI_RESIZABLE_OK);
    near(storage[0].size, 250);
    near(storage[1].size, 100);
    near(storage[2].size, 100);
    assert(!cui_resizable_resize_panel(&state, 0, 300));
    float saved[4];
    assert(cui_resizable_save(&state, saved, 4));
    assert(!cui_resizable_save(&state, saved, 2));
    float bad[] = {200, NAN, 250};
    assert(cui_resizable_restore(&state, bad, 3) == CUI_RESIZABLE_INVALID);
    near(storage[0].size, 250);
    float restored[] = {150, 150, 150};
    assert(cui_resizable_restore(&state, restored, 3) == CUI_RESIZABLE_OK);
    near(storage[0].size, 150);
    assert(cui_resizable_restore(&state, saved, 3) == CUI_RESIZABLE_OK);
    near(storage[0].size, 250);
    assert(cui_resizable_insert(&state, 1, cui_resizable_panel_default(23)) == CUI_RESIZABLE_OK);
    assert(state.count == 4 && storage[1].id == 23);
    assert(cui_resizable_insert(&state, 4, cui_resizable_panel_default(24)) ==
           CUI_RESIZABLE_CAPACITY);
    assert(cui_resizable_remove(&state, 1) && state.count == 3);
    assert(cui_resizable_reset(&state, 0) && storage[0].minimum == 100);
    cui_resizable_panel reorder[] = {triple[2], triple[0], triple[1]};
    float original = storage[2].size;
    assert(cui_resizable_sync(&state, reorder, 3, CUI_RESIZABLE_VERTICAL, 450) == CUI_RESIZABLE_OK);
    assert(storage[0].id == 22);
    near(storage[0].size, original);
    reorder[1].hidden = true;
    assert(cui_resizable_sync(&state, reorder, 3, CUI_RESIZABLE_VERTICAL, 450) == CUI_RESIZABLE_OK);
    near(storage[0].size + storage[2].size, 450);
    assert(!cui_resizable_resize_panel(&state, 1, 120));
    cui_resizable_slot before[4];
    memcpy(before, storage, sizeof(before));
    reorder[2].id = 22;
    assert(cui_resizable_sync(&state, reorder, 3, CUI_RESIZABLE_VERTICAL, 450) ==
           CUI_RESIZABLE_INVALID);
    assert(memcmp(before, storage, sizeof(before)) == 0);
    assert(cui_resizable_sync(&state, triple, 3, CUI_RESIZABLE_VERTICAL, NAN) ==
           CUI_RESIZABLE_INVALID);
    cui_resizable_clear(&state);
    assert(state.count == 0);
    assert(cui_resizable_sync(&state, NULL, 0, CUI_RESIZABLE_HORIZONTAL, 400) == CUI_RESIZABLE_OK);
    cui_resizable_panel collapsed[] = {{.id = 30,
                                        .has_initial_size = true,
                                        .initial_size = 0,
                                        .custom_range = true,
                                        .minimum = 0,
                                        .maximum = 400},
                                       {.id = 31,
                                        .has_initial_size = true,
                                        .initial_size = 400,
                                        .custom_range = true,
                                        .minimum = 0,
                                        .maximum = 400}};
    assert(cui_resizable_sync(&state, collapsed, 2, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    assert(cui_resizable_reset(&state, 0));
    near(storage[0].size, 0);
    assert(storage[0].minimum == 0);
}
static cui_resize_result base_frame(cui_context *ui, cui_resizable_state *s, bool disabled) {
    assert(cui_begin_frame(ui, 400, 100, .016f));
    cui_begin_box(ui, 100, (cui_box){.width = 400, .height = 100});
    cui_resize_result result = cui_base_resize_handle(ui, 101, s, 0, disabled, 10);
    cui_begin_absolute_box(ui, 101, (cui_box){0}, (cui_rect){s->slots[0].size - 4, 0, 9, -1});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void test_base_input(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 100});
    assert(ui);
    cui_resizable_slot slots[2];
    cui_resizable_state state;
    assert(cui_resizable_state_init(&state, slots, 2));
    cui_resizable_panel panels[] = {cui_resizable_panel_default(10),
                                    cui_resizable_panel_default(11)};
    assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    state.on_resize = resize_completed;
    state.resize_user = &completed;
    completed = 0;
    base_frame(ui, &state, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 198, .y = 50}));
    cui_resize_result r = base_frame(ui, &state, false);
    assert(r.phase == CUI_RESIZE_PRESSED);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_RESIZE_HORIZONTAL);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 220, .y = 50}));
    r = base_frame(ui, &state, false);
    assert(r.changed && r.phase == CUI_RESIZE_DRAGGING);
    near(slots[0].size, 220);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 350, .y = 50}));
    base_frame(ui, &state, false);
    near(slots[0].size, 300);
    near(slots[1].size, 100);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 330, .y = 50}));
    base_frame(ui, &state, false);
    near(slots[0].size, 300); /* Pointer still beyond constraint. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 330, .y = 50}));
    r = base_frame(ui, &state, false);
    assert(r.completed && completed == 1 && r.phase == CUI_RESIZE_IDLE);
    cui_focus(ui, 101);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_LEFT}));
    r = base_frame(ui, &state, false);
    assert(r.changed && r.completed);
    near(slots[0].size, 290);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_HOME}));
    base_frame(ui, &state, false);
    near(slots[0].size, 100);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    base_frame(ui, &state, false);
    near(slots[0].size, 300);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_LEFT}));
    base_frame(ui, &state, true);
    near(slots[0].size, 300);
    base_frame(ui, &state, false);
    cui_rect band = cui_bounds(ui, 101);
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = band.x + 2, .y = 50}));
    base_frame(ui, &state, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
    r = base_frame(ui, &state, false);
    assert(r.phase != CUI_RESIZE_PRESSED && r.phase != CUI_RESIZE_DRAGGING && !r.completed &&
           !state.active_handle);
    state.axis = CUI_RESIZABLE_VERTICAL;
    cui_focus(ui, 101);
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP, .modifiers = CUI_MOD_SHIFT}));
    base_frame(ui, &state, false);
    near(slots[0].size, 200);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 1 && nodes[0].role == CUI_ROLE_SEPARATOR &&
           nodes[0].details.orientation == CUI_ORIENTATION_HORIZONTAL);
    assert(nodes[0].details.minimum == 100 && nodes[0].details.controls == 10);
    float old_size = slots[0].size;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP}));
    assert(cui_begin_frame(ui, 400, 100, .016f));
    cui_begin_box(ui, 100, (cui_box){.width = 400, .height = 100, .inert = true});
    r = cui_base_resize_handle(ui, 101, &state, 0, false, 10);
    assert(!r.changed && !r.completed);
    near(slots[0].size, old_size);
    cui_end_box(ui);
    cui_end_frame(ui);
    cui_semantics(ui, &count);
    assert(count == 0);
    cui_destroy(ui);
}
typedef struct {
    cui_resize_event events[16];
    int order[24];
    size_t count, length;
} resize_trace;

static void trace_legacy(void *user, const cui_resizable_state *state) {
    resize_trace *trace = user;
    assert(!state->dragging && !state->active_handle);
    assert(trace->length < sizeof(trace->order) / sizeof(*trace->order));
    trace->order[trace->length++] = -1;
}

static void trace_resize(void *user, const cui_resize_event *event) {
    resize_trace *trace = user;
    assert(trace->count < sizeof(trace->events) / sizeof(*trace->events));
    assert(trace->length < sizeof(trace->order) / sizeof(*trace->order));
    assert((event->metadata.flags & (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
                                     CUI_COMPONENT_EVENT_HAS_SOURCE)) ==
           (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
            CUI_COMPONENT_EVENT_HAS_SOURCE));
    assert(event->metadata.frame_sequence);
    trace->order[trace->length++] = event->metadata.kind;
    trace->events[trace->count++] = *event;
}

static cui_resize_result observed_base_submit(cui_context *ui, cui_resizable_state *state,
                                              size_t index, bool disabled, bool inert, bool omit,
                                              resize_trace *trace) {
    cui_begin_box(ui, 100, (cui_box){.width = 400, .height = 100, .inert = inert});
    cui_resize_result result = {0};
    if (!omit) {
        result = cui_base_resize_handle_observe(ui, 101, state, index, disabled, 10,
                                                (cui_resize_handler){trace_resize, trace});
        float offset = 0;
        for (size_t i = 0; i <= index; i++)
            if (!state->slots[i].hidden)
                offset += state->slots[i].size;
        cui_begin_absolute_box(ui, 101, (cui_box){0}, (cui_rect){offset - 4, 0, 9, -1});
        cui_end_box(ui);
    }
    cui_end_box(ui);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}

static cui_resize_result observed_base_frame(cui_context *ui, cui_resizable_state *state,
                                             size_t index, bool disabled, bool inert, bool omit,
                                             resize_trace *trace) {
    assert(cui_begin_frame(ui, 400, 100, .016f));
    return observed_base_submit(ui, state, index, disabled, inert, omit, trace);
}

static void observed_key(cui_context *ui, cui_key key, unsigned modifiers) {
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key, .modifiers = modifiers}));
}

static void test_observed_input(void) {
    const int change = CUI_COMPONENT_EVENT_CHANGE, commit = CUI_COMPONENT_EVENT_COMMIT;
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 100});
    assert(ui);
    cui_resizable_state state;
    cui_resizable_slot slots[4];
    cui_resizable_panel panels[] = {{.id = 10}, {.id = 11, .hidden = true}, {.id = 12}};
    assert(cui_resizable_state_init(&state, slots, 4));
    assert(cui_resizable_sync(&state, panels, 3, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    resize_trace trace = {0};
    state.on_resize = trace_legacy;
    state.resize_user = &trace;
    observed_base_frame(ui, &state, 0, false, false, false, &trace);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 200, .y = 50}));
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(trace.count == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 220, .y = 50}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 350, .y = 50}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 330, .y = 50}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 330, .y = 50}));
    cui_resize_result result = observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(result.changed && result.completed && trace.count == 3 && trace.length == 4);
    assert(trace.order[0] == change && trace.order[1] == change && trace.order[2] == -1 &&
           trace.order[3] == commit);
    assert(trace.events[0].previous_position == 200 && trace.events[0].position == 220 &&
           trace.events[1].previous_position == 220 && trace.events[1].position == 300);
    assert(trace.events[0].metadata.event_index == 0 && trace.events[1].metadata.event_index == 1 &&
           trace.events[2].metadata.event_index == 3);
    for (size_t i = 0; i < trace.count; i++) {
        const cui_resize_event *event = &trace.events[i];
        assert(event->metadata.target == 101 && event->leading_panel == 10 &&
               event->trailing_panel == 12 && event->axis == CUI_RESIZABLE_HORIZONTAL);
        assert(event->metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER && event->has_pointer &&
               event->pointer.type == CUI_POINTER_MOUSE && event->pointer.y == 50);
        assert(event->has_previous_position == (i < 2));
    }
    assert(!(trace.events[0].metadata.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    assert(trace.events[0].pointer.x == 220 && trace.events[2].pointer.x == 330 &&
           trace.events[2].position == 300);

    cui_focus(ui, 101);
    observed_key(ui, CUI_KEY_LEFT, CUI_MOD_SHIFT);
    observed_key(ui, CUI_KEY_HOME, 0);
    observed_key(ui, CUI_KEY_LEFT, 0);
    result = observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(result.changed && result.completed && trace.count == 8 && trace.length == 12);
    const int keyboard_order[] = {-1, change, commit, -1, change, commit, -1, commit};
    for (size_t i = 0; i < sizeof(keyboard_order) / sizeof(*keyboard_order); i++)
        assert(trace.order[4 + i] == keyboard_order[i]);
    const cui_resize_event *key = &trace.events[3], *stopped = &trace.events[7];
    assert(key->previous_position == 300 && key->position == 200 && key->key == CUI_KEY_LEFT &&
           key->modifiers == CUI_MOD_SHIFT && !key->has_pointer);
    assert(key->metadata.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD &&
           key->metadata.frame_sequence == trace.events[4].metadata.frame_sequence &&
           key->metadata.event_index == trace.events[4].metadata.event_index);
    assert(stopped->metadata.kind == CUI_COMPONENT_EVENT_COMMIT && stopped->key == CUI_KEY_LEFT &&
           stopped->position == 100 && !stopped->has_previous_position);

    observed_key(ui, CUI_KEY_RIGHT, 0);
    result = observed_base_frame(ui, &state, 0, true, false, false, &trace);
    assert(!result.changed && !result.completed && trace.count == 8);
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    cui_focus(ui, 101);
    observed_key(ui, CUI_KEY_RIGHT, 0);
    result = observed_base_frame(ui, &state, 0, false, true, false, &trace);
    assert(!result.changed && !result.completed && trace.count == 8);
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    cui_focus(ui, 101);
    observed_key(ui, CUI_KEY_RIGHT, 0);
    observed_base_frame(ui, &state, 0, false, false, true, &trace);
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(trace.count == 8);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 100, .y = 50}));
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 140, .y = 50}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
    result = observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(result.changed && !result.completed && trace.count == 9 && slots[0].size == 140);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 140, .y = 50}));
    observed_base_frame(ui, &state, 0, false, false, false, &trace);
    assert(trace.count == 9);

    assert(cui_resizable_resize_panel(&state, 0, 150));
    assert(trace.count == 9 && trace.order[trace.length - 1] == -1);
    cui_destroy(ui);
    assert(trace.events[0].position == 220 && trace.events[8].previous_position == 100 &&
           trace.events[8].position == 140);
}

static void test_consumed_resize_input(void) {
    const cui_pointer_type types[] = {CUI_POINTER_MOUSE, CUI_POINTER_TOUCH};
    for (size_t i = 0; i < sizeof(types) / sizeof(*types); i++) {
        cui_context *ui = cui_create((cui_config){.width = 400, .height = 100});
        assert(ui);
        cui_resizable_state state;
        cui_resizable_slot slots[2];
        const cui_resizable_panel panels[] = {{.id = 10}, {.id = 11}};
        assert(cui_resizable_state_init(&state, slots, 2));
        assert(cui_resizable_sync(&state, panels, 2, CUI_RESIZABLE_HORIZONTAL, 400) ==
               CUI_RESIZABLE_OK);
        resize_trace trace = {0};
        state.on_resize = trace_legacy;
        state.resize_user = &trace;
        observed_base_frame(ui, &state, 0, false, false, false, &trace);

        cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                             .x = 200,
                             .y = 50,
                             .pointer_type = types[i],
                             .pointer_id = types[i] == CUI_POINTER_TOUCH ? 1 : 0};
        assert(cui_queue_event(ui, pointer));
        observed_base_frame(ui, &state, 0, false, false, false, &trace);
        assert(state.active_handle == 101);
        pointer.type = CUI_EVENT_POINTER_MOVE;
        pointer.x = 220;
        assert(cui_queue_event(ui, pointer));
        pointer.x = 290;
        assert(cui_queue_event(ui, pointer));
        pointer.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, pointer));
        observed_key(ui, CUI_KEY_SPACE, 0);

        assert(cui_begin_frame(ui, 400, 100, .016f));
        assert(cui_event_target(ui, 0) == 101 && cui_event_target(ui, 1) == 101 &&
               cui_event_target(ui, 2) == 101);
        assert(cui_consume_event(ui, 1) && cui_consume_event(ui, 2));
        assert(cui_pressed(ui, 101)); /* Space can still leave the divider visually pressed. */
        cui_resize_result result = observed_base_submit(ui, &state, 0, false, false, false, &trace);
        assert(result.changed && !result.completed && !state.active_handle && !state.dragging);
        assert(trace.count == 1 && trace.length == 1 && slots[0].size == 220);
        assert(trace.events[0].pointer.type == types[i] && trace.events[0].position == 220);

        pointer.type = CUI_EVENT_POINTER_DOWN;
        pointer.x = 220;
        assert(cui_queue_event(ui, pointer));
        pointer.type = CUI_EVENT_POINTER_MOVE;
        pointer.x = 240;
        assert(cui_queue_event(ui, pointer));
        pointer.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, pointer));
        assert(cui_begin_frame(ui, 400, 100, .016f));
        assert(cui_event_target(ui, 0) == 101 && cui_consume_event(ui, 0));
        result = observed_base_submit(ui, &state, 0, false, false, false, &trace);
        assert(!result.changed && !result.completed && !state.active_handle && !state.dragging);
        assert(trace.count == 1 && trace.length == 1 && slots[0].size == 220);

        pointer.type = CUI_EVENT_POINTER_DOWN;
        pointer.x = 220;
        assert(cui_queue_event(ui, pointer));
        pointer.type = CUI_EVENT_POINTER_MOVE;
        pointer.x = 175;
        assert(cui_queue_event(ui, pointer));
        pointer.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, pointer));
        result = observed_base_frame(ui, &state, 0, false, false, false, &trace);
        assert(result.changed && result.completed && !state.active_handle && !state.dragging);
        assert(trace.count == 3 && trace.length == 4 && slots[0].size == 175);
        assert(trace.order[2] == -1 && trace.order[3] == CUI_COMPONENT_EVENT_COMMIT);

        cui_focus(ui, 101);
        observed_key(ui, CUI_KEY_RIGHT, 0);
        observed_key(ui, CUI_KEY_RIGHT, 0);
        assert(cui_begin_frame(ui, 400, 100, .016f));
        assert(cui_event_target(ui, 0) == 101 && cui_consume_event(ui, 0));
        result = observed_base_submit(ui, &state, 0, false, false, false, &trace);
        assert(result.changed && result.completed && slots[0].size == 185);
        assert(trace.count == 5 && trace.length == 7);
        assert(trace.events[3].metadata.event_index == 1 && trace.events[3].key == CUI_KEY_RIGHT);
        cui_destroy(ui);
    }
}

static void test_observed_cascade(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 100});
    assert(ui);
    cui_resizable_state state;
    cui_resizable_slot slots[4];
    cui_resizable_panel panels[] = {{.id = 10, .has_initial_size = true, .initial_size = 140},
                                    {.id = 11, .hidden = true},
                                    {.id = 12, .has_initial_size = true, .initial_size = 100},
                                    {.id = 13}};
    assert(cui_resizable_state_init(&state, slots, 4));
    assert(cui_resizable_sync(&state, panels, 4, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    resize_trace trace = {0};
    observed_base_frame(ui, &state, 2, false, false, false, &trace);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 1 && nodes[0].value == 240 && nodes[0].details.minimum == 200 &&
           nodes[0].details.maximum == 300);
    cui_focus(ui, 101);
    observed_key(ui, CUI_KEY_LEFT, CUI_MOD_SHIFT);
    cui_resize_result result = observed_base_frame(ui, &state, 2, false, false, false, &trace);
    assert(result.changed && result.completed && trace.count == 2);
    assert(slots[0].size == 100 && slots[2].size == 100 && slots[3].size == 200);
    assert(trace.events[0].leading_panel == 12 && trace.events[0].trailing_panel == 13 &&
           trace.events[0].previous_position == 240 && trace.events[0].position == 200);
    nodes = cui_semantics(ui, &count);
    assert(count == 1 && nodes[0].value == 200 && nodes[0].details.minimum == 200 &&
           nodes[0].details.maximum == 300);
    cui_destroy(ui);
}

static void queue_divider_position(cui_context *ui, double position) {
    const cui_accessibility_set_value_v1 value = {.version = 1, .value = position};
    assert(cui_queue_accessibility_set_value_v1(ui, 101, sizeof value, &value));
}

static void test_assistive_divider_position(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 100});
    assert(ui);
    cui_resizable_state state;
    cui_resizable_slot slots[3];
    const cui_resizable_panel panels[] = {{.id = 10, .has_initial_size = true, .initial_size = 140},
                                          {.id = 11, .has_initial_size = true, .initial_size = 100},
                                          {.id = 12}};
    assert(cui_resizable_state_init(&state, slots, 3));
    assert(cui_resizable_sync(&state, panels, 3, CUI_RESIZABLE_HORIZONTAL, 400) ==
           CUI_RESIZABLE_OK);
    resize_trace trace = {0};
    state.on_resize = trace_legacy;
    state.resize_user = &trace;
    state.awaiting_measure = true;
    observed_base_frame(ui, &state, 1, false, false, false, &trace);
    assert(!cui_accessibility_action_supported(ui, 101, CUI_ACCESSIBILITY_SET_VALUE));
    state.awaiting_measure = false;
    observed_base_frame(ui, &state, 1, false, false, false, &trace);
    assert(cui_accessibility_action_supported(ui, 101, CUI_ACCESSIBILITY_SET_VALUE));
    assert(!cui_accessibility_action_supported(ui, 101, CUI_ACCESSIBILITY_INCREMENT));

    queue_divider_position(ui, 219.5);
    queue_divider_position(ui, -1);
    queue_divider_position(ui, 0);
    cui_resize_result result = observed_base_frame(ui, &state, 1, false, false, false, &trace);
    assert(result.changed && result.completed && slots[0].size == 100 && slots[1].size == 100);
    assert(cui_focused(ui) == 0 && !state.active_handle);
    const int change = CUI_COMPONENT_EVENT_CHANGE, commit = CUI_COMPONENT_EVENT_COMMIT;
    const int order[] = {-1, change, commit, -1, change, commit, -1, commit};
    assert(trace.count == 5 && trace.length == sizeof(order) / sizeof(*order));
    assert(memcmp(trace.order, order, sizeof order) == 0);
    assert(trace.events[0].previous_position == 240 && trace.events[0].position == 219.5);
    assert(trace.events[2].previous_position == 219.5 && trace.events[2].position == 200);
    assert(trace.events[4].position == 200 && !trace.events[4].has_previous_position);
    const size_t indices[] = {0, 0, 1, 1, 2};
    for (size_t i = 0; i < trace.count; i++) {
        const cui_resize_event *event = &trace.events[i];
        assert(event->metadata.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY &&
               event->metadata.event_index == indices[i] && !event->has_pointer &&
               event->key == CUI_KEY_NONE && !event->modifiers &&
               !(event->metadata.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    }
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1) && cui_event_consumed(ui, 2));

    for (unsigned blocked = 0; blocked < 4; blocked++) {
        queue_divider_position(ui, 250);
        if (blocked == 3)
            assert(cui_resizable_sync(&state, panels, 3, CUI_RESIZABLE_VERTICAL, 400) ==
                   CUI_RESIZABLE_OK);
        result =
            observed_base_frame(ui, &state, 1, blocked == 0, blocked == 1, blocked == 2, &trace);
        assert(!result.changed && !result.completed && trace.count == 5);
        assert(slots[0].size == 100 && slots[1].size == 100 && slots[2].size == 200);
        assert(cui_resizable_sync(&state, panels, 3, CUI_RESIZABLE_HORIZONTAL, 400) ==
               CUI_RESIZABLE_OK);
        observed_base_frame(ui, &state, 1, false, false, false, &trace);
    }
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 200, .y = 50}));
    queue_divider_position(ui, 280);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 220, .y = 50}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 220, .y = 50}));
    result = observed_base_frame(ui, &state, 1, false, false, false, &trace);
    assert(result.changed && result.completed && slots[1].size == 120 && trace.count == 7);
    assert(trace.events[5].metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER &&
           trace.events[6].metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(!cui_event_consumed(ui, 1));
    cui_destroy(ui);
}

#ifndef CUI_RESIZABLE_BASE_ONLY
static void test_styled_divider_ranges(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 160});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_resizable_state state;
    cui_resizable_slot slots[3];
    assert(cui_resizable_state_init(&state, slots, 3));
    const cui_resizable_panel panels[] = {
        {.id = 10, .has_initial_size = true, .initial_size = 140},
        {.id = 11, .has_initial_size = true, .initial_size = 100},
        {.id = 12, .custom_range = true, .minimum = 100, .maximum = 170}};
    const cui_id first = cui_resizable_handle_id(100, 10);
    const cui_id second = cui_resizable_handle_id(100, 11);
    const cui_resizable_options options = {.extent = 400, .cross_size = 160};
    for (unsigned frame = 0; frame < 2; frame++) {
        if (frame == 1) {
            cui_focus(ui, second);
            observed_key(ui, CUI_KEY_HOME, 0);
        }
        assert(cui_begin_frame(ui, 400, 160, .016f));
        assert(cui_resizable(ui, 100, &theme, &state, panels, 3, options) == CUI_RESIZABLE_OK);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        assert(count == 6 && nodes[1].id == first && nodes[2].id == second);
        assert(nodes[1].value == (frame ? 130 : 140) && nodes[1].details.minimum == 100 &&
               nodes[1].details.maximum == 200);
        assert(nodes[2].value == (frame ? 230 : 240) && nodes[2].details.minimum == 230 &&
               nodes[2].details.maximum == 300);
        near(cui_bounds(ui, first).x + 4, nodes[1].value);
        near(cui_bounds(ui, second).x + 4, nodes[2].value);
    }
    cui_destroy(ui);
}

static bool declined(cui_context *ui, cui_id id, cui_resizable_axis axis, cui_resize_phase phase,
                     cui_rect band, double length, double opacity, void *user) {
    (void)ui;
    (void)id;
    (void)axis;
    (void)phase;
    (void)band;
    (void)length;
    (void)opacity;
    (*(unsigned *)user)++;
    return false;
}
static cui_draw_list styled_frame(cui_context *ui, cui_theme *t, cui_resizable_state *s,
                                  cui_resizable_panel *panels, cui_resizable_options o,
                                  bool overlay) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = 400, .height = 300});
    assert(cui_resizable(ui, 100, t, s, panels, 2, o) == CUI_RESIZABLE_OK);
    if (overlay) {
        cui_interact(ui, 999, CUI_ROLE_BUTTON, cui_string("Cover"), false, false, 0);
        cui_begin_portal(ui, 999, (cui_box){.background = {40, 50, 60, 255}},
                         (cui_rect){0, 0, 400, 300}, 10);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return list;
}
typedef struct {
    cui_resizable_state state;
    cui_resizable_slot slots[2];
    cui_resizable_panel panels[2];
    cui_resizable_options options;
    cui_theme *theme;
} nested_group;
static void nested_content(cui_context *ui, void *user) {
    nested_group *n = user;
    assert(cui_resizable(ui, 200, n->theme, &n->state, n->panels, 2, n->options) ==
           CUI_RESIZABLE_OK);
}
static void under_handle_control(cui_context *ui, void *user) {
    unsigned *activations = user;
    cui_interaction interaction =
        cui_interact(ui, 888, CUI_ROLE_BUTTON, cui_string("Pane control"), false, false, 0);
    *activations += interaction.activated;
    cui_begin_box(ui, 888, (cui_box){.width = -1, .height = -1});
    cui_end_box(ui);
}
static void test_edge_appearance(void) {
    cui_context *ui = cui_create((cui_config){.width = 200, .height = 200});
    assert(ui);
    cui_theme theme = cui_theme_light();
    for (int axis = 0; axis < 2; axis++)
        for (int edge = 0; edge < 3; edge++) {
            cui_rect band, line;
            assert(cui_resize_handle_rectangles((cui_resizable_axis)axis, (cui_resize_edge)edge,
                                                (cui_size){200, 200}, &band, &line));
            assert(cui_begin_frame(ui, 200, 200, .016f));
            cui_begin_box(ui, 500, (cui_box){.width = 200, .height = 200, .clip = true});
            cui_begin_absolute_box(ui, 501, (cui_box){0}, band);
            cui_resize_handle_appearance(ui, &theme, (cui_resizable_axis)axis,
                                         (cui_resize_edge)edge, 20, .35);
            cui_end_box(ui);
            cui_end_box(ui);
            cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            bool found = false;
            unsigned clips = 0;
            for (size_t i = 0; i < list.count; i++) {
                const cui_draw_command *command = &list.commands[i];
                clips += command->type == CUI_DRAW_CLIP_PUSH;
                if (command->type == CUI_DRAW_RECT &&
                    (axis == 0 ? command->bounds.w : command->bounds.h) == 1) {
                    near(command->bounds.x, line.x);
                    near(command->bounds.y, line.y);
                    near(command->bounds.w, line.w);
                    near(command->bounds.h, line.h);
                    found = true;
                }
            }
            assert(found && clips > 0);
        }
    cui_destroy(ui);
}
static void responsive_content(cui_context *ui, void *user) {
    cui_id id = *(cui_id *)user;
    cui_begin_box(ui, id, (cui_box){.width = -1, .height = -1});
    cui_text(ui, cui_string("Panel content"), 14, (cui_color){20, 20, 20, 255});
    cui_end_box(ui);
}
typedef struct {
    cui_id id;
    const resize_trace *trace;
    size_t expected_count;
} observed_pane;

static void responsive_observed_content(cui_context *ui, void *user) {
    observed_pane *pane = user;
    assert(pane->trace->count == pane->expected_count);
    responsive_content(ui, &pane->id);
}

static void responsive_frame(cui_context *ui, cui_resizable_state *state,
                             cui_resizable_panel *panels, cui_resizable_options options,
                             resize_trace *trace) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 1400, 1400, .016f));
    assert(cui_resizable_observe(ui, 100, &theme, state, panels, 2, options,
                                 (cui_resize_handler){trace_resize, trace}) == CUI_RESIZABLE_OK);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_responsive_actual_panels(void) {
    for (int axis = 0; axis < 2; axis++)
        for (int wide = 0; wide < 2; wide++)
            for (int touch = 0; touch < 2; touch++) {
                cui_context *ui = cui_create((cui_config){.width = 1400, .height = 1400});
                assert(ui);
                cui_resizable_state state;
                cui_resizable_slot slots[2];
                assert(cui_resizable_state_init(&state, slots, 2));
                float extent = wide ? 1100 : 320;
                resize_trace trace = {0};
                observed_pane content[] = {{30, &trace, 0}, {31, &trace, 0}};
                cui_resizable_panel panels[] = {{.id = 10,
                                                 .has_initial_size = true,
                                                 .initial_size = 140,
                                                 .custom_range = true,
                                                 .minimum = 80,
                                                 .maximum = 300,
                                                 .content = responsive_observed_content,
                                                 .content_user = &content[0]},
                                                {.id = 11,
                                                 .custom_range = true,
                                                 .minimum = 80,
                                                 .maximum = extent,
                                                 .content = responsive_observed_content,
                                                 .content_user = &content[1]}};
                cui_resizable_options options = cui_resizable_options_default();
                options.axis = (cui_resizable_axis)axis;
                options.extent = extent;
                options.cross_size = 200;
                options.reduced_motion = true;
                completed = 0;
                state.on_resize = resize_completed;
                state.resize_user = &completed;
                responsive_frame(ui, &state, panels, options, &trace);
                assert(state.fit_constraints);
                cui_rect before = cui_bounds(ui, 10), content_before = cui_bounds(ui, 30);
                cui_rect handle = cui_bounds(ui, cui_resizable_handle_id(100, 10));
                float x = handle.x + handle.w / 2, y = handle.y + handle.h / 2;
                cui_pointer_type type = touch ? CUI_POINTER_TOUCH : CUI_POINTER_MOUSE;
                assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                       .pointer_type = type,
                                                       .pointer_id = 7,
                                                       .x = x,
                                                       .y = y}));
                responsive_frame(ui, &state, panels, options, &trace);
                assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                                       .pointer_type = type,
                                                       .pointer_id = 7,
                                                       .x = x + (axis == 0 ? 24 : 0),
                                                       .y = y + (axis == 1 ? 24 : 0)}));
                content[0].expected_count = content[1].expected_count = 1;
                responsive_frame(ui, &state, panels, options, &trace);
                assert(trace.count == 1 &&
                       trace.events[0].metadata.kind == CUI_COMPONENT_EVENT_CHANGE);
                assert(trace.events[0].has_pointer && trace.events[0].pointer.type == type &&
                       trace.events[0].pointer.contact == 7 &&
                       trace.events[0].axis == options.axis);
                cui_rect after = cui_bounds(ui, 10), content_after = cui_bounds(ui, 30);
                assert((axis == 0 ? after.w - before.w : after.h - before.h) > 23);
                near(axis == 0 ? after.w : after.h, slots[0].size);
                near(axis == 0 ? content_after.w - content_before.w
                               : content_after.h - content_before.h,
                     axis == 0 ? after.w - before.w : after.h - before.h);
                near(slots[0].size + slots[1].size, extent);
                assert(completed == 0);
                assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                                       .pointer_type = type,
                                                       .pointer_id = 7,
                                                       .x = x + (axis == 0 ? 24 : 0),
                                                       .y = y + (axis == 1 ? 24 : 0)}));
                content[0].expected_count = content[1].expected_count = 2;
                responsive_frame(ui, &state, panels, options, &trace);
                assert(completed == 1 && !state.dragging && trace.count == 2);
                assert(trace.events[1].metadata.kind == CUI_COMPONENT_EVENT_COMMIT &&
                       trace.events[1].position == trace.events[0].position &&
                       trace.events[1].pointer.type == type &&
                       !trace.events[1].has_previous_position);
                cui_destroy(ui);
            }
}

static void test_padded_panels(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_resizable_slot slots[2];
    cui_resizable_state state;
    assert(cui_resizable_state_init(&state, slots, 2));
    cui_theme theme = cui_theme_light();
    cui_id content = 31;
    cui_resizable_panel panels[] = {
        cui_resizable_panel_default(10),
        {.id = 11,
         .box = {.custom_padding = true, .padding_edges = {12, 16, 9, 15}},
         .content = responsive_content,
         .content_user = &content}};
    for (int axis = 0; axis < 2; axis++) {
        cui_resizable_options options = cui_resizable_options_default();
        options.axis = (cui_resizable_axis)axis;
        options.extent = 220;
        options.cross_size = 300;
        options.box = (cui_box){.custom_padding = true, .padding_edges = {8, 12, 6, 14}};
        assert(cui_begin_frame(ui, 400, 400, .016f));
        assert(cui_resizable(ui, 100, &theme, &state, panels, 2, options) == CUI_RESIZABLE_OK);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect group = cui_bounds(ui, 100), first = cui_bounds(ui, 10), next = cui_bounds(ui, 11);
        cui_rect body = cui_bounds(ui, content);
        cui_rect band = cui_bounds(ui, cui_resizable_handle_id(100, 10));
        near(first.x, group.x + 8);
        near(first.y, group.y + 6);
        near(axis == 0 ? first.w : first.h, 100);
        near(axis == 0 ? next.w : next.h, 100);
        near(next.x + next.w, group.x + group.w - 12);
        near(next.y + next.h, group.y + group.h - 14);
        near(body.x, next.x + 12);
        near(body.y, next.y + 9);
        near(body.w, next.w - 28);
        near(body.h, next.h - 24);
        near(band.x + (axis == 0 ? 4 : 0), next.x);
        near(band.y + (axis == 1 ? 4 : 0), next.y);
        near(band.w, axis == 0 ? 9 : next.w);
        near(band.h, axis == 0 ? next.h : 9);
    }
    cui_destroy(ui);
}

static void measure_pane_content(cui_context *ui, void *user) {
    assert(cui_core_query_column_inner_width(ui, user));
}

typedef struct {
    cui_resizable_state state;
    const cui_theme *theme;
    float measured_width;
} nested_pane;

static void draw_nested_split(cui_context *ui, void *user) {
    nested_pane *nested = user;
    cui_resizable_panel panels[] = {cui_resizable_panel_default(21),
                                    {.id = 22,
                                     .box = {.padding = 5},
                                     .content = measure_pane_content,
                                     .content_user = &nested->measured_width}};
    cui_resizable_options options = cui_resizable_options_default();
    options.axis = CUI_RESIZABLE_VERTICAL;
    options.extent = 240;
    assert(cui_resizable(ui, 20, nested->theme, &nested->state, panels, 2, options) ==
           CUI_RESIZABLE_OK);
}

static void test_current_container_width(void) {
    cui_context *ui = cui_create((cui_config){.width = 640, .height = 320});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_resizable_slot slots[2], nested_slots[2];
    cui_resizable_state state;
    nested_pane nested = {.theme = &theme};
    assert(cui_resizable_state_init(&state, slots, 2));
    assert(cui_resizable_state_init(&nested.state, nested_slots, 2));
    float measured = -1;
    cui_resizable_panel panels[] = {
        {.id = 11,
         .has_initial_size = true,
         .initial_size = 180,
         .box = {.padding = 6},
         .content = measure_pane_content,
         .content_user = &measured},
        {.id = 12, .box = {.padding = 10}, .content = draw_nested_split, .content_user = &nested}};
    cui_resizable_options options = cui_resizable_options_default();
    options.cross_size = 280;
    options.box = (cui_box){.padding = 10, .max_width = 520};
    const float parent_widths[] = {640, 424, 620, 620};
    const float group_widths[] = {520, 408, 520, 302};
    for (size_t i = 0; i < sizeof parent_widths / sizeof *parent_widths; ++i) {
        if (i == 3) {
            options.box.width = .5f;
            options.box.width_percent = true;
        }
        assert(cui_begin_frame(ui, parent_widths[i], 320, .016f));
        cui_begin_box(ui, 1, (cui_box){.width = parent_widths[i], .padding = 8});
        assert(cui_resizable(ui, 10, &theme, &state, panels, 2, options) == CUI_RESIZABLE_OK);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && !state.awaiting_measure);
        near(state.extent, group_widths[i] - 20);
        near(cui_bounds(ui, 10).w, group_widths[i]);
        near(cui_bounds(ui, 11).w, slots[0].size);
        near(cui_bounds(ui, 12).w, slots[1].size);
        near(slots[0].size + slots[1].size, state.extent);
        near(measured, slots[0].size - 12);
        near(cui_bounds(ui, 20).w, slots[1].size - 20);
        near(nested.measured_width, slots[1].size - 30);
        near(cui_bounds(ui, cui_resizable_handle_id(10, 11)).x + 4, cui_bounds(ui, 12).x);
        if (i == 0)
            near(slots[0].size, 180);
    }
    cui_destroy(ui);
}

static void test_styled(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t ti = 0; ti < 4; ti++)
        for (int axis = 0; axis < 2; axis++) {
            cui_resizable_slot slots[2];
            cui_resizable_state state;
            assert(cui_resizable_state_init(&state, slots, 2));
            cui_resizable_panel panels[] = {cui_resizable_panel_default(10),
                                            cui_resizable_panel_default(11)};
            cui_resizable_options o = cui_resizable_options_default();
            o.axis = (cui_resizable_axis)axis;
            o.extent = 400;
            o.cross_size = 100;
            o.reduced_motion = true;
            cui_draw_list list = styled_frame(ui, &themes[ti], &state, panels, o, false);
            cui_id handle = cui_resizable_handle_id(100, 10);
            cui_rect band = cui_bounds(ui, handle);
            assert((axis == 0 ? band.w : band.h) == 9 && (axis == 0 ? band.h : band.w) == 100);
            bool hairline = false;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_RECT) {
                    cui_rect b = list.commands[i].bounds;
                    if ((axis == 0 ? b.w : b.h) == 1 && (axis == 0 ? b.h : b.w) == 100) {
                        hairline = true;
                        assert(memcmp(&list.commands[i].color, &themes[ti].border,
                                      sizeof(cui_color)) == 0);
                    }
                }
            assert(hairline);
            assert(cui_queue_event(
                ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = band.x + 4, .y = band.y + 4}));
            list = styled_frame(ui, &themes[ti], &state, panels, o, false);
            assert(slots[0].phase == CUI_RESIZE_HOVERED);
            near((float)slots[0].indicator_length, 20);
            near((float)slots[0].indicator_opacity, .35f);
            bool pill = false;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_RECT) {
                    cui_rect b = list.commands[i].bounds;
                    if ((axis == 0 ? b.w : b.h) == 3 && (axis == 0 ? b.h : b.w) == 20) {
                        pill = true;
                        near(axis == 0 ? b.y - band.y : b.x - band.x, 40);
                    }
                }
            assert(pill);
            assert(cui_queue_event(
                ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = band.x + 4, .y = band.y + 4}));
            styled_frame(ui, &themes[ti], &state, panels, o, false);
            assert(slots[0].phase == CUI_RESIZE_PRESSED);
            near((float)slots[0].indicator_length, 28);
            assert(cui_queue_event(
                ui,
                (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = band.x + 20, .y = band.y + 20}));
            styled_frame(ui, &themes[ti], &state, panels, o, false);
            assert(slots[0].phase == CUI_RESIZE_DRAGGING);
            near((float)slots[0].indicator_length, 44);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
            styled_frame(ui, &themes[ti], &state, panels, o, true);
            assert(cui_queue_event(
                ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = band.x + 4, .y = band.y + 4}));
            styled_frame(ui, &themes[ti], &state, panels, o, true);
            assert(slots[0].phase == CUI_RESIZE_IDLE);
            near((float)slots[0].indicator_length, 0);
        }
    cui_resizable_slot slots[2];
    cui_resizable_state state;
    assert(cui_resizable_state_init(&state, slots, 2));
    cui_resizable_panel panels[] = {{.id = 10, .has_initial_size = true, .initial_size = 240},
                                    {.id = 11}};
    cui_resizable_options o = cui_resizable_options_default();
    unsigned appearances = 0;
    o.appearance = declined;
    o.appearance_user = &appearances;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].bounds.w, 240);
    near(slots[1].bounds.w, 160);
    cui_rect band = cui_bounds(ui, cui_resizable_handle_id(100, 10));
    near(band.x, 236);
    near(band.h, 300);
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].size, 240);
    near(slots[1].size, 160);
    assert(cui_resizable_resize_panel(&state, 0, 220));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].size, 220);
    near(slots[0].bounds.w, 220);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 220, .y = 50}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near((float)slots[0].indicator_length, 0);
    o.now_seconds = .06;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(slots[0].indicator_length > 0 && slots[0].indicator_length < 20);
    o.now_seconds = .3;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near((float)slots[0].indicator_length, 20);
    assert(appearances >= 5);

    /* No motion or geometry changes leave the UI idle after measurement settles. */
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(!cui_needs_redraw(ui));
    nested_group nested = {.theme = &themes[0]};
    assert(cui_resizable_state_init(&nested.state, nested.slots, 2));
    nested.panels[0] = cui_resizable_panel_default(20);
    nested.panels[1] = cui_resizable_panel_default(21);
    nested.options = cui_resizable_options_default();
    nested.options.axis = CUI_RESIZABLE_VERTICAL;
    cui_resizable_clear(&state);
    panels[0] = (cui_resizable_panel){.id = 10, .content = nested_content, .content_user = &nested};
    panels[1] = cui_resizable_panel_default(11);
    o = cui_resizable_options_default();
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].bounds.w, 200);
    near(nested.slots[0].bounds.h, 150);
    cui_id inner_handle = cui_resizable_handle_id(200, 20);
    cui_rect inner = cui_bounds(ui, inner_handle);
    near(inner.y, 146);
    near(inner.w, 200);
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(cui_resizable_resize_panel(&state, 0, 250));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(cui_bounds(ui, inner_handle).w, 250); /* Same-frame nested cross-axis growth. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 50, .y = 148}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 50, .y = 180}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(nested.slots[0].size, 180);
    near(nested.slots[1].size, 120);
    near(slots[0].size, 250); /* Inner capture never resizes its parent. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 50, .y = 180}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    panels[1].hidden = true;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(cui_bounds(ui, cui_resizable_handle_id(100, 10)).w == 0);
    near(slots[0].size, 400);
    cui_resizable_clear(&state);
    unsigned child_activations = 0;
    panels[0] = cui_resizable_panel_default(10);
    panels[1] = (cui_resizable_panel){
        .id = 11, .content = under_handle_control, .content_user = &child_activations};
    o = cui_resizable_options_default();
    o.extent = 400;
    o.cross_size = 100;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 202, .y = 50}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(state.active_handle == cui_resizable_handle_id(100, 10));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 220, .y = 50}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].size, 220);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 220, .y = 50}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(child_activations == 0);
    /* Following-panel clipping limits the straddling band and its input. */
    panels[1].box.clip = true;
    styled_frame(ui, &themes[0], &state, panels, o, false);
    cui_rect clipped = cui_bounds(ui, cui_resizable_handle_id(100, 10));
    near(clipped.x, 216);
    near(clipped.w, 9); /* Layout bounds stay full; inherited clip constrains hit region. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 218, .y = 50}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    assert(!state.active_handle);
    panels[1].box.clip = false;
    panels[1].box.inert = true;
    cui_focus(ui, cui_resizable_handle_id(100, 10));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_RIGHT}));
    styled_frame(ui, &themes[0], &state, panels, o, false);
    near(slots[0].size, 220);
    panels[1].box.inert = false;
    /* Invalid declarations leave retained state and semantic output untouched. */
    float old_size = slots[0].size;
    panels[0].custom_range = true;
    panels[0].minimum = NAN;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_resizable(ui, 100, &themes[0], &state, panels, 2, o) == CUI_RESIZABLE_INVALID);
    cui_end_frame(ui);
    near(slots[0].size, old_size);
    size_t count;
    cui_semantics(ui, &count);
    assert(count == 0);
    panels[0] = cui_resizable_panel_default(10);
    panels[1] = cui_resizable_panel_default(cui_resizable_handle_id(100, 10));
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_resizable(ui, 100, &themes[0], &state, panels, 2, o) == CUI_RESIZABLE_INVALID);
    cui_end_frame(ui);
    cui_semantics(ui, &count);
    assert(count == 0);
    cui_destroy(ui);
}
#endif
int main(void) {
    test_handle_geometry();
    test_model();
    test_base_input();
    test_observed_input();
    test_consumed_resize_input();
    test_observed_cascade();
    test_assistive_divider_position();
#ifndef CUI_RESIZABLE_BASE_ONLY
    test_styled_divider_ranges();
    test_edge_appearance();
    test_responsive_actual_panels();
    test_padded_panels();
    test_current_container_width();
    test_styled();
#endif
    return 0;
}
