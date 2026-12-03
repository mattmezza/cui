/* SPDX-License-Identifier: MIT */
#include "cui/cui_scroll.h"
#ifndef CUI_SCROLL_BASE_ONLY
#include "cui/cui_base.h"
#include "cui/cui_components.h"
#include "cui/cui_resizable.h"
#endif
#include <assert.h>
#include <float.h>
#include <math.h>
static cui_draw_list scene(cui_context *ui, const cui_theme *theme, cui_scroll_state *s,
                           cui_scroll_options o) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
#ifdef CUI_SCROLL_BASE_ONLY
    (void)theme;
    cui_base_scrollable(ui, 1, s, o);
    cui_scroll_geometry g = cui_scroll_layout(o);
    cui_begin_box(ui, 1, (cui_box){.width = o.width, .height = o.height});
    cui_begin_box(ui, 0, (cui_box){.width = -1, .height = g.viewport.height, .row = true});
    cui_begin_box(ui, 20,
                  (cui_box){.width = g.viewport.width,
                            .height = g.viewport.height,
                            .clip = true,
                            .offset_x = -s->x,
                            .offset_y = -s->y});
    cui_begin_box(ui, 0, (cui_box){.width = o.content_width, .height = o.content_height});
#else
    assert(cui_scrollable_begin(ui, 1, theme, s, o));
#endif
    for (unsigned i = 0; i < 10; ++i) {
        cui_begin_box(ui, 100 + i, (cui_box){.width = 180, .height = 40});
        cui_interact(ui, 100 + i, CUI_ROLE_BUTTON, cui_string("Row"), false, false, 0);
        cui_end_box(ui);
    }
#ifdef CUI_SCROLL_BASE_ONLY
    cui_end_box(ui);
    cui_end_box(ui);
    if (o.vertical && !o.hide_scrollbars) {
        cui_begin_box(ui, cui_scrollbar_id(1, true),
                      (cui_box){.width = o.width - g.viewport.width, .height = g.viewport.height});
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (o.horizontal && !o.hide_scrollbars) {
        cui_begin_box(ui, cui_scrollbar_id(1, false),
                      (cui_box){.width = g.viewport.width, .height = o.height - g.viewport.height});
        cui_end_box(ui);
    }
    cui_end_box(ui);
#else
    cui_scrollable_end(ui, 1, theme, s, o);
#endif
    cui_draw_list list = cui_end_frame(ui);
#ifdef CUI_SCROLL_BASE_ONLY
    for (size_t i = 0; i < list.count; ++i)
        assert(list.commands[i].type == CUI_DRAW_CLIP_PUSH ||
               list.commands[i].type == CUI_DRAW_CLIP_POP);
#endif
    assert(cui_last_error(ui) == CUI_OK);
    return list;
}
static void key(cui_context *ui, cui_key key) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key}));
}
static void pointer(cui_context *ui, cui_event_type type, float x, float y) {
    assert(cui_queue_event(ui, (cui_event){.type = type, .x = x, .y = y}));
}
static void behavior(void) {
#ifdef CUI_SCROLL_BASE_ONLY
    cui_theme themes[4] = {0};
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    for (unsigned i = 0; i < 4; ++i) {
        cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
        assert(ui);
        cui_scroll_state s = {0};
        cui_scroll_options o = {.width = 200,
                                .height = 120,
                                .content_width = 400,
                                .content_height = 400,
                                .horizontal = true,
                                .vertical = true};
        cui_scroll_geometry g = cui_scroll_layout(o);
        assert(g.viewport.width == 190 && g.viewport.height == 110 && g.maximum_x == 210 &&
               g.maximum_y == 290);
#ifdef CUI_SCROLL_BASE_ONLY
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_base_scrollable(ui, 1, &s, o);
        assert(cui_end_frame(ui).count == 0);
#endif
        scene(ui, &themes[i], &s, o);
        assert(cui_queue_event(
            ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 50, .y = 50, .dy = -1, .dx = -2}));
        scene(ui, &themes[i], &s, o);
        assert(s.x == 96 && s.y == 48);
        cui_rect row = cui_bounds(ui, 102);
        assert(row.x == -96 && row.y == 32);
        for (unsigned precise = 0; precise < 2; ++precise) {
            float delta = precise ? .5f : -.5f;
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                   .x = 50,
                                                   .y = 50,
                                                   .dx = delta,
                                                   .dy = delta,
                                                   .scroll_precise = true,
                                                   .scroll_phase = CUI_SCROLL_PHASE_MOVED}));
            scene(ui, &themes[i], &s, o);
            assert(s.x == (precise ? 96 : 96.5f) && s.y == (precise ? 48 : 48.5f));
        }
        pointer(ui, CUI_EVENT_POINTER_DOWN, 10, 10);
        scene(ui, &themes[i], &s, o);
        assert(cui_focused(ui) == 101); /* Row 0 is outside the clipped viewport. */
        pointer(ui, CUI_EVENT_POINTER_UP, 10, 10);
        scene(ui, &themes[i], &s, o);
        cui_id bar = cui_scrollbar_id(1, true);
        cui_focus(ui, bar);
        key(ui, CUI_KEY_END);
        scene(ui, &themes[i], &s, o);
        assert(s.y == g.maximum_y);
        key(ui, CUI_KEY_PAGEUP);
        scene(ui, &themes[i], &s, o);
        assert(s.y == 180);
        key(ui, CUI_KEY_HOME);
        scene(ui, &themes[i], &s, o);
        assert(s.y == 0);
        cui_rect bounds = cui_bounds(ui, bar);
        cui_rect thumb =
            cui_scrollbar_thumb(bounds, s.y, g.viewport.height, o.content_height, true);
        pointer(ui, CUI_EVENT_POINTER_DOWN, thumb.x + 2, thumb.y + 2);
        scene(ui, &themes[i], &s, o);
        assert(s.dragging_y);
        pointer(ui, CUI_EVENT_POINTER_MOVE, thumb.x + 2, bounds.y + bounds.h - 1);
        scene(ui, &themes[i], &s, o);
        assert(s.y == g.maximum_y);
        pointer(ui, CUI_EVENT_POINTER_UP, thumb.x + 2, bounds.y + bounds.h - 1);
        scene(ui, &themes[i], &s, o);
        assert(!s.dragging_y);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        assert(nodes[0].details.scrollable && nodes[0].details.scroll_y == s.y &&
               nodes[0].details.scroll_max_y == 290);
        assert(nodes[2].role == CUI_ROLE_SCROLLBAR &&
               nodes[2].details.orientation == CUI_ORIENTATION_VERTICAL &&
               nodes[2].details.maximum == 290);
        o.disabled = true;
        float old = s.y;
        key(ui, CUI_KEY_HOME);
        scene(ui, &themes[i], &s, o);
        assert(s.y == old);
        s.x = NAN;
        s.y = INFINITY;
        o.content_width = o.content_height = 1;
        scene(ui, &themes[i], &s, o);
        assert(s.x == 0 && s.y == 0);
        cui_destroy(ui);
    }
}
static void consumed_wheel(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_scroll_state state = {0};
    cui_scroll_options options = {
        .width = 200, .height = 120, .content_height = 400, .vertical = true};
    cui_theme theme = {0};
    scene(ui, &theme, &state, options);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 50, .y = 50, .dy = -1}));
    assert(cui_begin_frame(ui, 400, 300, 0));
    assert(cui_event_target(ui, 0) == 1 && cui_consume_event(ui, 0));
    cui_base_scrollable(ui, 1, &state, options);
    cui_end_frame(ui);
    assert(state.y == 0);
    cui_destroy(ui);
}

static void numeric_scrollbar_actions(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    const cui_theme theme = {0};
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 120,
                                  .content_width = 400,
                                  .content_height = 400,
                                  .horizontal = true,
                                  .vertical = true,
                                  .wheel_step = 25};
    const cui_id vertical = cui_scrollbar_id(1, true), horizontal = cui_scrollbar_id(1, false);
    scene(ui, &theme, &state, options);
    cui_focus(ui, 100);
    assert(cui_accessibility_action_supported(ui, vertical, CUI_ACCESSIBILITY_SET_VALUE));
    assert(cui_accessibility_action_supported(ui, horizontal, CUI_ACCESSIBILITY_INCREMENT));
    assert(!cui_accessibility_action_supported(ui, vertical, CUI_ACCESSIBILITY_ACTIVATE));
    cui_accessibility_set_value_v1 request = {.version = 1, .value = 51.5};
    assert(cui_queue_accessibility_set_value_v1(ui, vertical, sizeof(request), &request));
    assert(cui_queue_accessibility_action(ui, vertical, CUI_ACCESSIBILITY_DECREMENT));
    assert(cui_queue_accessibility_action(ui, horizontal, CUI_ACCESSIBILITY_INCREMENT));
    scene(ui, &theme, &state, options);
    assert(state.x == 25 && state.y == 26.5f && cui_focused(ui) == 100);
    const cui_rect row = cui_bounds(ui, 102);
    assert(row.x == -25 && row.y == 53.5f);
    assert(!state.dragging_x && !state.dragging_y);

    request.value = DBL_MAX;
    assert(cui_queue_accessibility_set_value_v1(ui, vertical, sizeof(request), &request));
    request.value = -DBL_MAX;
    assert(cui_queue_accessibility_set_value_v1(ui, horizontal, sizeof(request), &request));
    scene(ui, &theme, &state, options);
    assert(state.y == 290 && state.x == 0);

    assert(cui_queue_accessibility_action(ui, vertical, CUI_ACCESSIBILITY_DECREMENT));
    options.disabled = true;
    scene(ui, &theme, &state, options);
    assert(state.y == 290);
    assert(!cui_accessibility_action_supported(ui, vertical, CUI_ACCESSIBILITY_DECREMENT));
    options.disabled = false;
    scene(ui, &theme, &state, options);
    assert(state.y == 290); /* Dropped requests never replay. */
    assert(cui_queue_accessibility_action(ui, vertical, CUI_ACCESSIBILITY_DECREMENT));
    options.hide_scrollbars = true;
    scene(ui, &theme, &state, options);
    assert(state.y == 280); /* The gutter is gone and the viewport is taller. */
    assert(!cui_accessibility_action_supported(ui, vertical, CUI_ACCESSIBILITY_SET_VALUE));
    options.hide_scrollbars = false;
    options.content_width = options.content_height = 10;
    scene(ui, &theme, &state, options);
    assert(state.x == 0 && state.y == 0);
    assert(!cui_accessibility_action_supported(ui, horizontal, CUI_ACCESSIBILITY_INCREMENT));
    cui_destroy(ui);
}

static void deferred_frame(cui_context *ui, cui_scroll_state *s, bool defer) {
    cui_scroll_options o = {.width = 200, .height = 120, .content_height = 400, .vertical = true};
    assert(cui_begin_frame(ui, 400, 300, .016f));
#ifdef CUI_SCROLL_BASE_ONLY
    cui_base_scrollable(ui, 1, s, o);
    cui_begin_box(ui, 1, (cui_box){.width = 200, .height = 120});
    cui_begin_box(ui, 20, (cui_box){.width = 190, .height = 120, .clip = true, .offset_y = -s->y});
#else
    cui_theme theme = cui_theme_light();
    assert(cui_scrollable_begin(ui, 1, &theme, s, o));
#endif
    cui_begin_box(ui, 30, (cui_box){.width = 100, .height = 80});
    cui_interact(ui, 30, CUI_ROLE_GROUP, cui_string("Child scroll"), false, false, 0);
    cui_set_semantic_details(ui, 30,
                             (cui_semantic_details){.scrollable = true, .scroll_max_y = 100});
    cui_end_box(ui);
    if (defer) {
        assert(s->y == 0 && cui_event_target(ui, 0) == 30);
        assert(cui_defer_scroll_event(ui, 0, 30));
    }
#ifdef CUI_SCROLL_BASE_ONLY
    cui_base_scrollable_finish(ui, 1, s, o);
    assert(cui_set_box_scroll_offset(ui, 20, 0, -s->y));
    cui_end_box(ui);
    cui_end_box(ui);
#else
    cui_scrollable_end_ex(ui, 1, &theme, s, o);
#endif
    if (defer) {
        assert(s->y == .5f && cui_event_consumed(ui, 0));
        assert(!cui_base_scrollable_finish(ui, 1, s, o)); /* No replay. */
        assert(s->y == .5f);
    }
    assert(!cui_set_box_scroll_offset(ui, 30, 0, 1)); /* Not clipped. */
    assert(!cui_set_box_scroll_offset(ui, 999, 0, 1));
    cui_end_frame(ui);
    assert(fabsf(cui_bounds(ui, 30).y + s->y) < .001f);
    assert(!cui_set_box_scroll_offset(ui, 20, 0, 1)); /* Outside frame. */
    assert(cui_last_error(ui) == CUI_OK);
}
static void deferred_scroll(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_scroll_state s = {0};
    deferred_frame(ui, &s, false);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 50, .y = 50, .dy = -.5f, .scroll_precise = true}));
    deferred_frame(ui, &s, true);
    cui_destroy(ui);
}
static void hidden_tracks(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_theme theme = {0};
    cui_scroll_state state = {.dragging_x = true, .dragging_y = true};
    cui_scroll_options o = {.width = 200,
                            .height = 100,
                            .content_width = 600,
                            .content_height = 400,
                            .horizontal = true,
                            .hide_scrollbars = true,
                            .axis_lock = true};
    cui_scroll_geometry g = cui_scroll_layout(o);
    assert(g.viewport.width == 200 && g.viewport.height == 100 && g.maximum_x == 400);
    scene(ui, &theme, &state, o);
    assert(!state.dragging_x && !state.dragging_y);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    bool found = false;
    for (size_t i = 0; i < count; i++) {
        assert(sem[i].id != cui_scrollbar_id(1, true));
        assert(sem[i].id != cui_scrollbar_id(1, false));
        if (sem[i].id == 1) {
            found = true;
            assert(sem[i].details.scroll_axis_lock);
            assert(sem[i].details.orientation == CUI_ORIENTATION_HORIZONTAL);
        }
    }
    assert(found);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 50, .y = 50, .dx = -25, .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(state.x == 25 && cui_event_consumed(ui, 0));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -2,
                                           .dy = -25,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(state.x == 25 && !cui_event_consumed(ui, 0));
    /* Finish must preserve the routing policy rather than replace it with zeroes. */
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_base_scrollable(ui, 1, &state, o);
    cui_begin_box(ui, 1, (cui_box){.width = 200, .height = 100});
    cui_base_scrollable_finish(ui, 1, &state, o);
    cui_end_box(ui);
    cui_end_frame(ui);
    sem = cui_semantics(ui, &count);
    assert(count == 1 && sem[0].details.scroll_axis_lock &&
           sem[0].details.orientation == CUI_ORIENTATION_HORIZONTAL);
    o.horizontal = false;
    o.vertical = true;
    scene(ui, &theme, &state, o);
    sem = cui_semantics(ui, &count);
    assert(sem[0].details.orientation == CUI_ORIENTATION_VERTICAL);
    cui_destroy(ui);
}
static void horizontal_mask_edges(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_theme theme = {0};
    cui_scroll_state state = {0};
    cui_scroll_options o = {.width = 200,
                            .height = 100,
                            .content_width = 200,
                            .content_height = 100,
                            .horizontal = true,
                            .hide_scrollbars = true,
                            .axis_lock = true,
                            .trap_horizontal = true};
    for (int overflow = 0; overflow < 2; overflow++) {
        o.content_width = overflow ? 600 : 200;
        state.x = overflow ? 400 : 0;
        scene(ui, &theme, &state, o);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = 50,
                                               .y = 50,
                                               .dx = -40,
                                               .dy = -10,
                                               .scroll_precise = true}));
        scene(ui, &theme, &state, o);
        assert(state.x == (overflow ? 400 : 0));
        assert(cui_event_target(ui, 0) == 1 && cui_event_consumed(ui, 0));
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = 50,
                                               .y = 50,
                                               .dx = -10,
                                               .dy = -40,
                                               .scroll_precise = true}));
        scene(ui, &theme, &state, o);
        assert(!cui_event_consumed(ui, 0));
    }
    o.trap_horizontal = false;
    scene(ui, &theme, &state, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(!cui_event_consumed(ui, 0));
    cui_destroy(ui);
}
static void gesture_filter(void) {
    cui_scroll_gesture state = {0};
    cui_event e = {.type = CUI_EVENT_SCROLL, .dx = -40, .dy = -10, .scroll_precise = true};
    assert(cui_scroll_gesture_filter(&state, &e, 1));
    assert(e.dx == -40 && e.dy == 0);
    e.dx = -10;
    e.dy = -15;
    assert(cui_scroll_gesture_filter(&state, &e, 1.01));
    assert(e.dx == -10 && e.dy == 0);
    e.dx = -10;
    e.dy = -25;
    assert(cui_scroll_gesture_filter(&state, &e, 1.02));
    assert(e.dx == -10 && e.dy == -25 && !state.locked);
    e.dx = -40;
    e.dy = -10;
    assert(cui_scroll_gesture_filter(&state, &e, 1.03));
    assert(e.dy == -10); /* Released gestures do not relock without a boundary. */
    assert(cui_scroll_gesture_filter(&state, &e, 1.07));
    assert(e.dy == 0 && state.locked);
    e.scroll_phase = CUI_SCROLL_PHASE_ENDED;
    assert(cui_scroll_gesture_filter(&state, &e, 1.08));
    assert(!state.has_last);
    e.scroll_phase = CUI_SCROLL_PHASE_MOVED;
    e.dx = -3;
    e.dy = -3;
    assert(cui_scroll_gesture_filter(&state, &e, 1.09));
    assert(e.dx == 0 && e.dy == -3); /* Ties are vertical. */
    e.dx = -5;
    e.dy = -1;
    assert(cui_scroll_gesture_filter(&state, &e, 1.10));
    assert(e.dx == 0); /* Sub6px jitter cannot unlock. */
    e.scroll_phase = CUI_SCROLL_PHASE_CANCELLED;
    assert(cui_scroll_gesture_filter(&state, &e, 1.11) && !state.has_last);
    e.scroll_phase = CUI_SCROLL_PHASE_NONE;
    e.scroll_precise = false;
    e.dx = -40;
    e.dy = -10;
    assert(cui_scroll_gesture_filter(&state, &e, 1.12));
    assert(e.dx == -40 && e.dy == -10 && !state.has_last);
    assert(!cui_scroll_gesture_filter(&state, &e, NAN));
    assert(e.dx == -40 && e.dy == -10 && !state.has_last);
}
static void persistent_owner(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_theme theme = {0};
    cui_scroll_state state = {0};
    cui_scroll_options o = {.width = 200,
                            .height = 100,
                            .content_width = 600,
                            .content_height = 100,
                            .horizontal = true,
                            .hide_scrollbars = true,
                            .axis_lock = true,
                            .trap_horizontal = true,
                            .gesture_lock = true};
    scene(ui, &theme, &state, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(state.x == 40);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -10,
                                           .dy = -15,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
#if defined(__wasm__)
    assert(state.x == 40);
#else
    assert(state.x == 50 && cui_event_consumed(ui, 0));
#endif
    float before = state.x;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -10,
                                           .dy = -25,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(state.x == before && !cui_event_consumed(ui, 0));
    /* Two idle16ms frames delimit the next gesture. */
    scene(ui, &theme, &state, o);
    scene(ui, &theme, &state, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 50,
                                           .y = 50,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true}));
    scene(ui, &theme, &state, o);
    assert(state.x == before + 40);
    cui_destroy(ui);
}
static void touch_pan_pixels(void) {
#ifdef CUI_SCROLL_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 120,
                                  .content_width = 400,
                                  .content_height = 400,
                                  .horizontal = true,
                                  .vertical = true};
    scene(ui, &theme, &state, options);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 7,
                                           .x = 60,
                                           .y = 60}));
    scene(ui, &theme, &state, options);
    assert(cui_interaction_state(ui, 101).pressed);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 7,
                                           .x = 55,
                                           .y = 56}));
    scene(ui, &theme, &state, options);
    assert(state.x == 0 && state.y == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 7,
                                           .x = 40,
                                           .y = 30}));
    scene(ui, &theme, &state, options);
    assert(state.x == 20 && state.y == 30);
    assert(!cui_interaction_state(ui, 101).pressed);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 7,
                                           .x = 40,
                                           .y = 30}));
    scene(ui, &theme, &state, options);
    assert(state.x == 20 && state.y == 30);
    for (unsigned row = 100; row < 110; row++)
        assert(!cui_interaction_state(ui, row).activated);
    cui_id bar = cui_scrollbar_id(1, true);
    cui_rect bounds = cui_bounds(ui, bar);
    cui_scroll_geometry geometry = cui_scroll_layout(options);
    cui_rect thumb = cui_scrollbar_thumb(bounds, state.y, geometry.viewport.height,
                                         options.content_height, true);
    float x = thumb.x + thumb.w / 2, y = thumb.y + thumb.h / 2;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 8,
                                           .x = x,
                                           .y = y}));
    scene(ui, &theme, &state, options);
    assert(state.dragging_y);
    float before_thumb = state.y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 8,
                                           .x = x,
                                           .y = y + 15}));
    scene(ui, &theme, &state, options);
    assert(cui_frame_events(ui, NULL)[0].type == CUI_EVENT_POINTER_MOVE);
    assert(state.y > before_thumb && state.x == 20);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 8,
                                           .x = x,
                                           .y = y + 15}));
    scene(ui, &theme, &state, options);
    assert(!state.dragging_y);
    cui_destroy(ui);
}
static void full_touch_queue_handoff(void) {
#ifdef CUI_SCROLL_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 120,
                                  .content_width = 400,
                                  .content_height = 400,
                                  .horizontal = true,
                                  .vertical = true};
    scene(ui, &theme, &state, options);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 17,
                                           .x = 60,
                                           .y = 60}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 17,
                                           .x = 60,
                                           .y = 30}));
    for (unsigned n = 2; n < 256; n++)
        assert(
            cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = -100, .y = -100}));
    scene(ui, &theme, &state, options);
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 257 && events[1].type == CUI_EVENT_CANCEL);
    assert(cui_event_target(ui, 1) == 101 && events[1].pointer_id == 17);
    assert(events[2].type == CUI_EVENT_SCROLL &&
           events[2].scroll_phase == CUI_SCROLL_PHASE_STARTED);
    assert(events[2].dy == -30 && cui_event_target(ui, 2) == 1);
    assert(state.y == 30 && !cui_interaction_state(ui, 101).pressed);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 17,
                                           .x = 60,
                                           .y = 30}));
    scene(ui, &theme, &state, options);
    assert(state.y == 30 && !cui_interaction_state(ui, 101).activated);
    cui_destroy(ui);
}
#ifndef CUI_SCROLL_BASE_ONLY
static void nested_drag_scene(cui_context *ui, cui_scroll_state *scroll,
                              cui_resizable_state *resize, float *slider, int divider) {
    cui_theme theme = cui_theme_light();
    cui_scroll_options options = {.width = 200,
                                  .height = 120,
                                  .content_width = 400,
                                  .content_height = 400,
                                  .horizontal = true,
                                  .vertical = true};
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_scrollable_begin(ui, 1, &theme, scroll, options));
    cui_begin_box(ui, 2, (cui_box){.width = 180, .height = 30});
    if (divider == 1)
        cui_base_resize_handle(ui, 2, resize, 0, false, 1);
    else
        cui_base_slider(ui, 2, cui_string("Slider"), slider, 0, 100, 1, false);
    if (divider == 2) {
        assert(cui_set_semantic_role(ui, 2, CUI_ROLE_BUTTON));
        assert(cui_set_touch_drag_priority(ui, 2, true));
    }
    cui_end_box(ui);
    cui_scrollable_end(ui, 1, &theme, scroll, options);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void nested_touch_drag_controls(void) {
    for (int divider = 0; divider < 3; divider++) {
        cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
        cui_scroll_state scroll = {0};
        cui_resizable_state resize;
        cui_resizable_slot slots[2];
        cui_resizable_panel panels[] = {cui_resizable_panel_default(10),
                                        cui_resizable_panel_default(11)};
        assert(cui_resizable_state_init(&resize, slots, 2));
        assert(cui_resizable_sync(&resize, panels, 2, CUI_RESIZABLE_HORIZONTAL, 400) ==
               CUI_RESIZABLE_OK);
        float slider = 0;
        nested_drag_scene(ui, &scroll, &resize, &slider, divider);
        cui_rect bounds = cui_bounds(ui, 2);
        float x = bounds.x + 60, y = bounds.y + 10;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_type = CUI_POINTER_TOUCH,
                                               .pointer_id = 1,
                                               .x = x,
                                               .y = y}));
        nested_drag_scene(ui, &scroll, &resize, &slider, divider);
        float before = divider == 1 ? slots[0].size : slider;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                               .pointer_type = CUI_POINTER_TOUCH,
                                               .pointer_id = 1,
                                               .x = x + 40,
                                               .y = y}));
        nested_drag_scene(ui, &scroll, &resize, &slider, divider);
        assert(cui_frame_events(ui, NULL)[0].type == CUI_EVENT_POINTER_MOVE);
        assert((divider == 1 ? slots[0].size : slider) != before);
        assert(scroll.x == 0 && scroll.y == 0);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                               .pointer_type = CUI_POINTER_TOUCH,
                                               .pointer_id = 1,
                                               .x = x + 40,
                                               .y = y}));
        nested_drag_scene(ui, &scroll, &resize, &slider, divider);
        assert(!resize.dragging && scroll.x == 0 && scroll.y == 0);
        cui_destroy(ui);
    }
}
#endif
static void appearance_policy(void) {
    cui_scrollbar_style style = {.visibility = CUI_SCROLLBAR_HIDDEN, .thickness = 18};
    cui_scroll_options options = {.width = 100,
                                  .height = 100,
                                  .content_width = 400,
                                  .content_height = 400,
                                  .horizontal = true,
                                  .vertical = true,
                                  .scrollbar_style = &style};
    cui_scroll_geometry geometry = cui_scroll_layout(options);
    assert(geometry.viewport.width == 100 && geometry.viewport.height == 100);
    style.visibility = CUI_SCROLLBAR_VISIBLE;
    geometry = cui_scroll_layout(options);
    assert(geometry.viewport.width == 82 && geometry.viewport.height == 82);
    cui_rect thumb = cui_scrollbar_thumb_ex((cui_rect){0, 0, 10, 100}, 0, 1, 1000, true, 25);
    assert(thumb.h == 25);
    cui_context *ui = cui_create((cui_config){.width = 100, .height = 100});
    assert(ui);
    style = (cui_scrollbar_style){
        .visibility = CUI_SCROLLBAR_AUTO_HIDE, .idle_seconds = .05f, .fade_seconds = .05f};
    float opacity = 0;
    for (unsigned frame = 0; frame < 14; frame++) {
        assert(cui_begin_frame(ui, 100, 100, .02f));
        opacity = cui_scrollbar_opacity(ui, 1, 2, &style, 0, false);
        cui_end_frame(ui);
        if (frame == 0)
            assert(opacity == 1 && cui_needs_redraw(ui));
        if (frame == 4)
            assert(opacity > 0 && opacity < 1);
        if (frame > 6)
            assert(opacity == 0 && !cui_needs_redraw(ui));
    }
    assert(cui_begin_frame(ui, 100, 100, .02f));
    assert(cui_scrollbar_opacity(ui, 1, 2, &style, 20, false) == 1);
    cui_end_frame(ui);
    for (unsigned frame = 0; frame < 10; frame++) {
        assert(cui_begin_frame(ui, 100, 100, .02f));
        assert(cui_scrollbar_opacity(ui, 1, 2, &style, 20, true) == 1);
        cui_end_frame(ui);
        assert(!cui_needs_redraw(ui)); /* A held bar needs no timer-driven frames. */
    }
    style.reduced_motion = true;
    for (unsigned frame = 0; frame < 7; frame++) {
        assert(cui_begin_frame(ui, 100, 100, .02f));
        opacity = cui_scrollbar_opacity(ui, 1, 2, &style, 20, false);
        assert(opacity == 0 || opacity == 1);
        cui_end_frame(ui);
    }
    assert(opacity == 0 && !cui_needs_redraw(ui));
    cui_destroy(ui);
    ui = cui_create((cui_config){.max_resources = 1, .resource_bytes = 1});
    style.visibility = CUI_SCROLLBAR_VISIBLE;
    options.scrollbar_style = &style;
    float x = 3, y = 4;
    assert(cui_begin_frame(ui, 100, 100, .016f));
    assert(!cui_base_scrollbar_overlay(ui, 1, &x, &y, (cui_rect){0, 0, NAN, 100},
                                       (cui_size){400, 400}, options));
    assert(x == 3 && y == 4 && cui_last_error(ui) == CUI_OK);
    assert(cui_resource_get(ui, 999, 1, 1, NULL, NULL));
    assert(!cui_base_scrollbar_overlay(ui, 1, &x, &y, (cui_rect){0, 0, 100, 100},
                                       (cui_size){400, 400}, options));
    assert(x == 3 && y == 4 && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    cui_end_frame(ui);
    cui_destroy(ui);
}
#ifndef CUI_SCROLL_BASE_ONLY
static bool has_scrollbar(cui_context *ui, cui_id owner, bool vertical) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (semantics[i].id == cui_scrollbar_id(owner, vertical))
            return true;
    return false;
}
static void styled_tracks(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_dark();
    theme.scrollbar = (cui_scrollbar_style){.visibility = CUI_SCROLLBAR_VISIBLE,
                                            .thickness = 17,
                                            .min_thumb = 27,
                                            .thumb_radius = 7,
                                            .no_track = true,
                                            .custom_thumb_color = true,
                                            .thumb_color = {231, 17, 109, 255}};
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 100,
                                  .content_width = 600,
                                  .content_height = 500,
                                  .horizontal = true,
                                  .vertical = true};
    cui_draw_list drawing = scene(ui, &theme, &state, options);
    assert(has_scrollbar(ui, 1, true) && has_scrollbar(ui, 1, false));
    assert(cui_bounds(ui, cui_scrollbar_id(1, true)).w == 17);
    unsigned thumbs = 0;
    for (size_t i = 0; i < drawing.count; i++)
        if (drawing.commands[i].type == CUI_DRAW_RECT && drawing.commands[i].color.r == 231 &&
            drawing.commands[i].color.g == 17) {
            assert(drawing.commands[i].radius == 7);
            thumbs++;
        }
    assert(thumbs == 2);
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    scene(ui, &theme, &state, options);
    assert(!has_scrollbar(ui, 1, true) && !has_scrollbar(ui, 1, false));
    pointer(ui, CUI_EVENT_POINTER_DOWN, 195, 50);
    scene(ui, &theme, &state, options);
    assert(!state.dragging_x && !state.dragging_y && state.x == 0 && state.y == 0);
    pointer(ui, CUI_EVENT_POINTER_UP, 195, 50);
    scene(ui, &theme, &state, options);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 50, .y = 50, .dy = -31, .scroll_precise = true}));
    scene(ui, &theme, &state, options);
    assert(state.y == 31);
    cui_destroy(ui);
}
static void list_overlay_policy(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_light();
    cui_choice_item rows[12];
    for (size_t i = 0; i < 12; i++)
        rows[i] = (cui_choice_item){.id = i + 100, .label = {"Option", 6}};
    cui_list_state state = {0};
    cui_id selected = 100;
    cui_list_options options = {.visible_count = 3};
    for (unsigned policy = 0; policy < 3; policy++) {
        theme.scrollbar.visibility = policy == 0   ? CUI_SCROLLBAR_INHERIT
                                     : policy == 1 ? CUI_SCROLLBAR_VISIBLE
                                                   : CUI_SCROLLBAR_HIDDEN;
        for (unsigned frame = 0; frame < 3; frame++) {
            assert(cui_begin_frame(ui, 400, 300, .016f));
            cui_begin_box(ui, 50, (cui_box){.width = 200});
            cui_list(ui, 1, &theme, rows, 12, &selected, &state, options);
            cui_end_box(ui);
            cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
        }
        assert(has_scrollbar(ui, 1, true) == (policy == 1));
        if (policy == 1) {
            cui_rect bounds = cui_bounds(ui, cui_scrollbar_id(1, true));
            assert(bounds.w > 0 && bounds.h > 0);
            pointer(ui, CUI_EVENT_POINTER_DOWN, bounds.x + bounds.w / 2, bounds.y + bounds.h - 2);
            assert(cui_begin_frame(ui, 400, 300, .016f));
            cui_begin_box(ui, 50, (cui_box){.width = 200});
            cui_list(ui, 1, &theme, rows, 12, &selected, &state, options);
            cui_end_box(ui);
            cui_end_frame(ui);
            assert(state.first_visible > 0 && selected == 100);
            pointer(ui, CUI_EVENT_POINTER_UP, bounds.x, bounds.y);
        }
    }
    cui_destroy(ui);
}
#endif
#ifndef CUI_SCROLL_BASE_ONLY
static void reveal_current_child(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_light();
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 100,
                                  .vertical = true,
                                  .hide_scrollbars = true,
                                  .auto_measure_content = true};
    assert(ui);

    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_scrollable_begin(ui, 1, &theme, &state, options));
    cui_begin_box(ui, 2, (cui_box){.height = 180});
    cui_end_box(ui);
    cui_begin_box(ui, 3, (cui_box){.height = 40});
    cui_end_box(ui);
    cui_scrollable_end_reveal_y(ui, 1, &theme, &state, options, 3);
    assert(cui_end_frame(ui).count && cui_last_error(ui) == CUI_OK);
    assert(state.y == 120 && cui_bounds(ui, 3).y == 60 && cui_needs_redraw(ui));

    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_scrollable_begin(ui, 1, &theme, &state, options));
    cui_begin_box(ui, 2, (cui_box){.height = 140});
    cui_end_box(ui);
    cui_scrollable_end_reveal_y(ui, 1, &theme, &state, options, 3);
    /* An omitted target still allows clamping to the shorter current content. */
    assert(cui_end_frame(ui).count && cui_last_error(ui) == CUI_OK);
    assert(state.y == 40 && cui_bounds(ui, 3).h == 0);
    cui_destroy(ui);
}

static void auto_content(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_light();
    cui_scroll_state state = {0};
    cui_scroll_options options = {.width = 200,
                                  .height = 100,
                                  .vertical = true,
                                  .hide_scrollbars = true,
                                  .auto_measure_content = true};
    assert(ui);
    scene(ui, &theme, &state, options);
    state.y = 1000;
    scene(ui, &theme, &state, options);
    assert(state.y == 300); /* Ten FIT rows total 400, viewport 100. */
    assert(cui_bounds(ui, 100).y == -300);
    /* Shrinking content replaces the retained extent after one frame. */
    for (int frame = 0; frame < 2; frame++) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        assert(cui_scrollable_begin(ui, 1, &theme, &state, options));
        cui_begin_box(ui, 100, (cui_box){.width = 180, .height = 20});
        cui_end_box(ui);
        cui_scrollable_end_ex(ui, 1, &theme, &state, options);
        cui_end_frame(ui);
    }
    assert(state.y == 0 && cui_bounds(ui, 100).y == 0);
    /* Explicit height wins even when automatic measurement is enabled. */
    options.content_height = 700;
    state.y = 1000;
    scene(ui, &theme, &state, options);
    assert(state.y == 600);
    options.content_height = 0;
    options.width = 100;
    /* Text wraps to the viewport width; FIT height retains all wrapped lines. */
    float wrapped_height = 0;
    for (int frame = 0; frame < 2; frame++) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        if (frame)
            state.y = 1000;
        assert(cui_scrollable_begin(ui, 1, &theme, &state, options));
        cui_begin_box(ui, 100, (cui_box){.width = -1});
        cui_text(ui,
                 cui_string("one two three four five six seven eight nine ten "
                            "one two three four five six seven eight nine ten "
                            "one two three four five six seven eight nine ten"),
                 20, (cui_color){255, 255, 255, 255});
        cui_end_box(ui);
        cui_scrollable_end_ex(ui, 1, &theme, &state, options);
        cui_end_frame(ui);
        if (!frame) {
            wrapped_height = cui_bounds(ui, 100).h;
            assert(wrapped_height > 100);
        }
    }
    assert(fabsf(state.y - (wrapped_height - 100)) < .01f);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
#endif
int main(void) {
    appearance_policy();
    cui_rect thumb = cui_scrollbar_thumb((cui_rect){10, 20, 10, 100}, 450, 100, 1000, true);
    assert(thumb.y == 64 && thumb.h == 12);
    thumb = cui_scrollbar_thumb((cui_rect){0, 0, 100, 10}, -1, 100, 50, false);
    assert(thumb.x == 0 && thumb.w == 100);
#ifndef CUI_SCROLL_BASE_ONLY
    reveal_current_child();
    auto_content();
    styled_tracks();
    list_overlay_policy();
    nested_touch_drag_controls();
#endif
    full_touch_queue_handoff();
    touch_pan_pixels();
    persistent_owner();
    gesture_filter();
    horizontal_mask_edges();
    hidden_tracks();
    deferred_scroll();
    consumed_wheel();
    numeric_scrollbar_actions();
    behavior();
    return 0;
}
