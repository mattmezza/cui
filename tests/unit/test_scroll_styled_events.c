/* SPDX-License-Identifier: MIT */
#include "cui/cui_scroll_events.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static size_t calls;
static bool content_finished;
static cui_scroll_change saved;
static void changed(void *user, const cui_scroll_change *event) {
    assert(user == &calls && content_finished);
    assert(event->event.target == 10 && event->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(event->event.kind == CUI_COMPONENT_EVENT_CHANGE && event->event.frame_sequence);
    assert(event->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    saved = *event;
    calls++;
}
static cui_scroll_options options(void) {
    return (cui_scroll_options){.width = 200,
                                .height = 120,
                                .content_width = 400,
                                .content_height = 600,
                                .horizontal = true,
                                .vertical = true};
}
typedef struct {
    cui_draw_list draw;
    cui_scroll_event_result event;
} scene_result;
static scene_result scene(cui_context *ui, cui_scroll_state *state, cui_scroll_options o,
                          bool legacy, bool observer, unsigned passive, bool deferred) {
    cui_theme theme = cui_theme_light();
    scene_result r;
    memset(&r, 0, sizeof(r));
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 1,
                  (cui_box){.width = 350,
                            .height = 200,
                            .row = true,
                            .inert = passive == 1,
                            .layout_only = passive == 2});
    cui_scroll_event_scope scope = {0};
    content_finished = false;
    size_t before = calls;
    assert(legacy ? cui_scrollable_begin(ui, 10, &theme, state, o)
                  : cui_scrollable_begin_events(ui, 10, &theme, state, o, &scope));
    assert(calls == before);
    cui_begin_box(ui, 20, (cui_box){.width = 100, .height = 80, .background = {90, 20, 180, 255}});
    if (deferred) {
        cui_interact(ui, 20, CUI_ROLE_GROUP, cui_string("Nested"), false, false, 0);
        cui_set_semantic_details(ui, 20,
                                 (cui_semantic_details){.scrollable = true, .scroll_max_y = 100});
        size_t count;
        cui_frame_events(ui, &count);
        if (count) {
            assert(cui_event_target(ui, 0) == 20);
            assert(cui_defer_scroll_event(ui, 0, 20));
        }
    }
    cui_end_box(ui);
    content_finished = true;
    if (legacy)
        cui_scrollable_end_ex(ui, 10, &theme, state, o);
    else {
        r.event =
            cui_scrollable_end_events(ui, 10, &theme, state, o, &scope,
                                      (cui_scroll_handler){observer ? changed : NULL, &calls});
        assert(r.event.valid && calls == before + r.event.change_count);
        assert(!cui_scrollable_end_events(ui, 10, &theme, state, o, &scope,
                                          (cui_scroll_handler){changed, &calls})
                    .valid);
    }
    cui_begin_box(ui, 30, (cui_box){.width = 25, .height = 20, .background = {10, 40, 70, 255}});
    cui_end_box(ui);
    cui_end_box(ui);
    r.draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_bounds(ui, 30).x == 200); /* New end closed the owner, not just content. */
    return r;
}
static void wheel(cui_context *ui, float dy) {
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_SCROLL, .x = 25, .y = 25, .dy = dy, .scroll_precise = true}));
}
static void test_boundary_wheel_does_not_replay(void) {
    const cui_scroll_options o = options();
    const float maximum = cui_scroll_layout(o).maximum_y;
    for (unsigned legacy = 0; legacy < 2; ++legacy) {
        cui_context *ui = cui_create((cui_config){.max_elements = 128});
        assert(ui);
        cui_scroll_state state = {.y = maximum - 20};
        calls = 0;
        scene(ui, &state, o, legacy != 0, true, 0, false);

        wheel(ui, -30); /* Reaches the bottom. */
        wheel(ui, -10); /* Yields at the edge. */
        wheel(ui, 25);  /* Moves away from the edge. */
        scene_result result = scene(ui, &state, o, legacy != 0, true, 0, false);
        assert(state.y == maximum - 25);
        assert(cui_event_consumed(ui, 0) && !cui_event_consumed(ui, 1));
        assert(cui_event_target(ui, 1) == 10 && cui_event_consumed(ui, 2));
        if (!legacy) {
            assert(result.event.change_count == 1 && calls == 1);
            assert(saved.previous.y == maximum - 20 && saved.value.y == maximum - 25);
        }

        wheel(ui, -10);
        scene(ui, &state, o, legacy != 0, true, 0, false);
        assert(cui_event_consumed(ui, 0) && state.y == maximum - 15);
        cui_destroy(ui);
    }
}
static void test_nested_boundary_wheel_reaches_parent(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_scroll_options pane = {.width = 200,
                                     .height = 120,
                                     .content_height = 600,
                                     .vertical = true,
                                     .hide_scrollbars = true};
    const float maximum = cui_scroll_layout(pane).maximum_y;
    cui_scroll_state outer = {0}, inner = {.y = maximum - 10};
    for (unsigned pass = 0; pass < 2; ++pass) {
        if (pass) {
            wheel(ui, -20);
            wheel(ui, -5);
        }
        assert(cui_begin_frame(ui, 400, 300, .016f));
        assert(cui_scrollable_begin(ui, 10, &theme, &outer, pane));
        assert(cui_scrollable_begin(ui, 20, &theme, &inner, pane));
        cui_scrollable_end_ex(ui, 20, &theme, &inner, pane);
        cui_scrollable_end_ex(ui, 10, &theme, &outer, pane);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
    }
    assert(inner.y == maximum && outer.y == 5);
    assert(cui_event_target(ui, 0) == 20 && cui_event_target(ui, 1) == 10);
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1));
    cui_destroy(ui);
}
static cui_scroll_event_result fitted_scene(cui_context *ui, cui_scroll_state *state,
                                            float outer_width, bool row) {
    cui_theme theme = cui_theme_light();
    cui_scroll_options form = options();
    form.content_width = 0;
    cui_scroll_event_scope scope = {0};
    cui_scroll_event_result event = {0};
    content_finished = false;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = outer_width, .row = row, .padding = 10});
    if (cui_scrollable_fit_width(ui, state, &form)) {
        assert(form.width == (row ? 200 : outer_width - 20));
        assert(cui_scrollable_begin_events(ui, 10, &theme, state, form, &scope));
        cui_begin_box(ui, 20, (cui_box){.width = -1, .height = 80});
        cui_end_box(ui);
        content_finished = true;
        event = cui_scrollable_end_events(ui, 10, &theme, state, form, &scope,
                                          (cui_scroll_handler){changed, &calls});
        assert(event.valid);
    } else {
        assert(!row && outer_width == 20 && form.width == 200);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return event;
}
static void test_fit_width(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_scroll_state state = {0};
    cui_scroll_options form = options();
    assert(!cui_scrollable_fit_width(ui, &state, &form) && form.width == 200);
    const cui_id bar = cui_scrollbar_id(10, true);
    calls = 0;
    assert(!fitted_scene(ui, &state, 320, false).changed);
    assert(cui_bounds(ui, 10).w == 300 && cui_bounds(ui, 20).w == 290);

    wheel(ui, -7.5f);
    assert(fitted_scene(ui, &state, 220, false).change_count == 1);
    assert(calls == 1 && saved.previous.y == 0 && saved.value.y == 7.5f);
    assert(cui_bounds(ui, 10).w == 200 && cui_bounds(ui, 20).w == 190);
    assert(cui_bounds(ui, 20).y == 2.5f && cui_event_consumed(ui, 0));

    const cui_rect track = cui_bounds(ui, bar);
    const cui_rect thumb = cui_scrollbar_thumb(track, state.y, track.h, 600, true);
    const float x = thumb.x + thumb.w * .5f, y = thumb.y + thumb.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(!fitted_scene(ui, &state, 220, false).changed && state.dragging_y);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y + 30}));
    assert(!fitted_scene(ui, &state, 20, false).valid);
    assert(!cui_bounds(ui, 10).w && !cui_bounds(ui, bar).w && !state.dragging_y);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y + 30}));
    assert(!fitted_scene(ui, &state, 320, false).changed);
    assert(state.y == 7.5f && calls == 1 && cui_bounds(ui, 10).w == 300);
    assert(!fitted_scene(ui, &state, 320, true).changed);
    assert(cui_bounds(ui, 10).w == 200 && cui_bounds(ui, 20).w == 190);
    cui_destroy(ui);
}
static void compare(cui_context *a, cui_context *b, scene_result x, scene_result y) {
    assert(x.draw.count == y.draw.count);
    for (size_t i = 0; i < x.draw.count; i++) {
        const cui_draw_command *p = &x.draw.commands[i], *q = &y.draw.commands[i];
        assert(p->type == q->type && !memcmp(&p->bounds, &q->bounds, sizeof(p->bounds)));
        assert(!memcmp(&p->color, &q->color, sizeof(p->color)) && p->radius == q->radius);
    }
    assert(!memcmp(&(cui_rect){cui_bounds(a, 20).x, cui_bounds(a, 20).y, cui_bounds(a, 20).w,
                               cui_bounds(a, 20).h},
                   &(cui_rect){cui_bounds(b, 20).x, cui_bounds(b, 20).y, cui_bounds(b, 20).w,
                               cui_bounds(b, 20).h},
                   sizeof(cui_rect)));
    size_t na, nb;
    const cui_semantic *sa = cui_semantics(a, &na), *sb = cui_semantics(b, &nb);
    assert(na == nb);
    for (size_t i = 0; i < na; i++) {
        assert(sa[i].id == sb[i].id && sa[i].role == sb[i].role);
        assert(sa[i].details.scroll_x == sb[i].details.scroll_x &&
               sa[i].details.scroll_y == sb[i].details.scroll_y);
    }
}
static void test_equivalence(void) {
    cui_context *old = cui_create((cui_config){.max_elements = 128});
    cui_context *fresh = cui_create((cui_config){.max_elements = 128});
    assert(old && fresh);
    cui_scroll_state a = {0}, b = {0};
    cui_scroll_options o = options();
    calls = 0;
    for (unsigned pass = 0; pass < 4; pass++) {
        if (pass == 1) {
            wheel(old, -.5f);
            wheel(fresh, -.5f);
        }
        if (pass == 2) {
            wheel(old, -1);
            wheel(old, 1);
            wheel(fresh, -1);
            wheel(fresh, 1);
        }
        if (pass == 3) {
            o.disabled = true;
            a.y = b.y = 1000;
        }
        scene_result x = scene(old, &a, o, true, false, 0, false);
        scene_result y = scene(fresh, &b, o, false, true, 0, false);
        compare(old, fresh, x, y);
        assert(!memcmp(&a, &b, sizeof(a)));
        assert(y.event.change_count == (pass == 1 || pass == 3));
        if (pass == 1)
            assert(cui_event_consumed(old, 0) && cui_event_consumed(fresh, 0));
    }
    o.disabled = false;
    for (unsigned passive = 1; passive <= 2; passive++) {
        a.y = b.y = INFINITY;
        size_t before = calls;
        scene_result x = scene(old, &a, o, true, false, passive, false);
        scene_result y = scene(fresh, &b, o, false, true, passive, false);
        compare(old, fresh, x, y);
        assert(y.event.changed && !y.event.change_count && calls == before);
        assert(a.y == 0 && b.y == 0);
    }
    a.y = b.y = 0;
    scene(old, &a, o, true, false, 0, true);
    scene(fresh, &b, o, false, true, 0, true);
    wheel(old, -.5f);
    wheel(fresh, -.5f);
    scene_result x = scene(old, &a, o, true, false, 0, true);
    scene_result y = scene(fresh, &b, o, false, true, 0, true);
    compare(old, fresh, x, y);
    assert(y.event.change_count == 1 && a.y == .5f && b.y == .5f);
    assert(saved.previous.y == 0 && saved.value.y == .5f);
    cui_scroll_change copy = saved;
    cui_destroy(old);
    cui_destroy(fresh);
    assert(copy.event.frame_sequence && copy.event.target == 10 && copy.value.y == .5f);
}
static void test_layers(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_scroll_state state = {0};
    cui_scroll_options o = options();
    cui_theme theme = cui_theme_light();
    cui_scroll_event_scope scope = {0};
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(!cui_scrollable_begin_events(ui, 0, &theme, &state, o, &scope));
    assert(!cui_scrollable_end_events(ui, 10, &theme, &state, o, &scope, (cui_scroll_handler){0})
                .valid);
    assert(cui_scrollable_begin_events(ui, 10, &theme, &state, o, &scope));
    assert(!cui_scrollable_begin_events(ui, 10, &theme, &state, o, &scope));
    assert(!cui_base_scrollable_finish_events(ui, 10, &state, o, &scope, (cui_scroll_handler){0})
                .valid);
    assert(!cui_scrollable_end_events(ui, 11, &theme, &state, o, &scope, (cui_scroll_handler){0})
                .valid);
    assert(cui_scrollable_end_events(ui, 10, &theme, &state, o, &scope, (cui_scroll_handler){0})
               .valid);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_begin_frame(ui, 400, 300, .016f));
    (void)cui_base_scrollable_events(ui, 10, &state, o, &scope);
    assert(!cui_scrollable_end_events(ui, 10, &theme, &state, o, &scope, (cui_scroll_handler){0})
                .valid);
    cui_begin_box(ui, 10, (cui_box){.width = 200, .height = 120});
    cui_end_box(ui);
    assert(cui_base_scrollable_finish_events(ui, 10, &state, o, &scope, (cui_scroll_handler){0})
               .valid);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_keyboard_drag(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_scroll_state state = {0};
    cui_scroll_options o = options();
    calls = 0;
    scene(ui, &state, o, false, true, 0, false);
    cui_id bar = cui_scrollbar_id(10, true);
    cui_focus(ui, bar);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    assert(scene(ui, &state, o, false, true, 0, false).event.change_count == 1 && state.y == 490);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_HOME}));
    assert(scene(ui, &state, o, false, true, 0, false).event.change_count == 1 && state.y == 0);
    cui_rect bar_bounds = cui_bounds(ui, bar);
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = bar_bounds.x + 2, .y = bar_bounds.y + 2}));
    assert(!scene(ui, &state, o, false, true, 0, false).event.changed && state.dragging_y);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = bar_bounds.x + 2,
                                           .y = bar_bounds.y + bar_bounds.h - 1}));
    assert(scene(ui, &state, o, false, true, 0, false).event.change_count == 1 && state.y == 490);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = bar_bounds.x + 2,
                                           .y = bar_bounds.y + bar_bounds.h - 1}));
    assert(!scene(ui, &state, o, false, true, 0, false).event.changed && !state.dragging_y);
    wheel(ui, .5f);
    assert(!scene(ui, &state, o, false, false, 0, false).event.change_count);
    cui_destroy(ui);
}

static void reveal_row(cui_context *ui, cui_id id, float x, float y, bool disabled) {
    cui_begin_box(ui, 0, (cui_box){.height = y});
    cui_end_box(ui);
    cui_begin_box(ui, 0, (cui_box){.row = true, .height = 30});
    if (x > 0) {
        cui_begin_box(ui, 0, (cui_box){.width = x});
        cui_end_box(ui);
    }
    cui_begin_box(ui, id, (cui_box){.width = 40, .height = 30});
    cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string("Reveal target"), disabled, false, 0);
    cui_end_box(ui);
    cui_end_box(ui);
}
static void reveal_scene(cui_context *ui, cui_scroll_state *outer, cui_scroll_state *inner,
                         unsigned variant) {
    cui_theme theme = cui_theme_light();
    cui_scroll_options o = options();
    o.width = 120;
    o.height = 100;
    o.hide_scrollbars = true;
    o.disabled = variant == 4;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    if (variant == 6)
        cui_consume_event(ui, 0);
    cui_begin_box(ui, 1, (cui_box){.inert = variant == 3});
    cui_id owner = variant == 5 ? 11 : 10;
    assert(cui_scrollable_begin(ui, owner, &theme, outer, o));
    if (inner) {
        cui_begin_box(ui, 0, (cui_box){.height = 155});
        cui_end_box(ui);
        cui_scroll_options nested = o;
        nested.width = 110;
        nested.height = 75;
        assert(cui_scrollable_begin(ui, 12, &theme, inner, nested));
        reveal_row(ui, 20, 0, 160, false);
        cui_scrollable_end_ex(ui, 12, &theme, inner, nested);
    } else if (variant == 8) {
        cui_begin_portal(ui, 20, (cui_box){0}, (cui_rect){220, 170, 40, 30}, 1);
        cui_interact(ui, 20, CUI_ROLE_BUTTON, cui_string("Detached target"), false, false, 0);
        cui_end_box(ui);
    } else if (variant != 1)
        reveal_row(ui, 20, 220, 170, variant == 2);
    cui_scrollable_end_ex(ui, owner, &theme, outer, o);
    cui_end_box(ui);
    if (variant == 7) {
        assert(cui_begin_focus_scope(ui, 30, true));
        cui_begin_box(ui, 30, (cui_box){.width = 100, .height = 50});
        cui_interact(ui, 30, CUI_ROLE_DIALOG, cui_string("Active modal"), false, false, 0);
        cui_end_box(ui);
        cui_end_focus_scope(ui);
    }
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_accessibility_reveal(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_scroll_state outer = {0}, inner = {0};
    reveal_scene(ui, &outer, NULL, 0);
    assert(cui_bounds(ui, 20).x == 220 && cui_bounds(ui, 20).y == 170);
    assert(!cui_accessibility_action_supported(ui, 10, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_accessibility_action_supported(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_queue_accessibility_action(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    reveal_scene(ui, &outer, NULL, 0);
    assert(outer.x == 0 && outer.y == 0 && cui_event_target(ui, 0) == 20);
    assert(cui_event_consumed(ui, 0) && !cui_event_activation(ui, 0));
    assert(cui_get_redraw_schedule(ui).immediate);
    reveal_scene(ui, &outer, NULL, 0);
    assert(outer.x == 140 && outer.y == 100 && !cui_focused(ui));
    assert(cui_bounds(ui, 20).x == 80 && cui_bounds(ui, 20).y == 70);

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, 20, CUI_ACCESSIBILITY_SCROLL_TOP_LEFT));
    reveal_scene(ui, &outer, NULL, 0);
    reveal_scene(ui, &outer, NULL, 0);
    assert(outer.x == 220 && outer.y == 170);
    assert(cui_bounds(ui, 20).x == 0 && cui_bounds(ui, 20).y == 0);

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, 20, CUI_ACCESSIBILITY_SCROLL_TOP_LEFT));
    assert(
        cui_queue_accessibility_scroll_into_view_v1(ui, 20, CUI_ACCESSIBILITY_SCROLL_BOTTOM_RIGHT));
    reveal_scene(ui, &outer, NULL, 0);
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1));
    reveal_scene(ui, &outer, NULL, 0);
    assert(outer.x == 140 && outer.y == 100);

    for (unsigned variant = 1; variant <= 8; ++variant) {
        outer = (cui_scroll_state){0};
        reveal_scene(ui, &outer, NULL, 0);
        assert(cui_queue_accessibility_action(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
        reveal_scene(ui, &outer, NULL, variant);
        assert(!cui_event_target(ui, 0) && cui_event_consumed(ui, 0));
        if (variant == 8)
            assert(!cui_accessibility_action_supported(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
        reveal_scene(ui, &outer, NULL, 0);
        assert(outer.x == 0 && outer.y == 0);
    }

    assert(cui_queue_accessibility_action(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    reveal_scene(ui, &outer, NULL, 0);
    outer.x = 50;
    reveal_scene(ui, &outer, NULL, 0);
    assert(outer.x == 50 && outer.y == 100);
    outer = (cui_scroll_state){0};
    reveal_scene(ui, &outer, &inner, 0);
    assert(cui_queue_accessibility_action(ui, 20, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    reveal_scene(ui, &outer, &inner, 0);
    reveal_scene(ui, &outer, &inner, 0);
    assert(inner.y == 115 && outer.y == 130);
    assert(cui_bounds(ui, 20).y == 70);
    cui_destroy(ui);
}
static cui_scroll_event_result keyboard_viewport(cui_context *ui, cui_scroll_state *state,
                                                 cui_scroll_options o) {
    const cui_theme theme = cui_theme_light();
    cui_scroll_event_scope scope = {0};
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_scrollable_begin_keyboard_v1(ui, 10, &theme, state, o, &scope));
    (void)cui_interact(ui, 20, CUI_ROLE_BUTTON, cui_string("Child"), false, false, 0);
    cui_begin_absolute_box(ui, 20, (cui_box){0}, (cui_rect){55, 130, 100, 30});
    cui_end_box(ui);
    content_finished = true;
    cui_scroll_event_result result = cui_scrollable_end_events(
        ui, 10, &theme, state, o, &scope, (cui_scroll_handler){changed, &calls});
    cui_end_frame(ui);
    assert(result.valid && cui_last_error(ui) == CUI_OK);
    return result;
}
static void test_keyboard_viewport(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_scroll_state state = {0};
    cui_scroll_options o = options();
    o.hide_scrollbars = true;
    calls = 0;
    assert(!keyboard_viewport(ui, &state, o).changed);
    assert(cui_accessibility_action_supported(ui, 10, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    assert(!keyboard_viewport(ui, &state, o).changed && cui_focused(ui) == 10);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_RIGHT}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_PAGEDOWN}));
    wheel(ui, -2.5f);
    assert(keyboard_viewport(ui, &state, o).change_count == 1 && calls == 1);
    assert(state.x == 48 && state.y == 122.5f && cui_focused(ui) == 10);
    assert(saved.previous.x == 0 && saved.previous.y == 0 && saved.value.y == 122.5f);
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1) && cui_event_consumed(ui, 2));
    assert(cui_bounds(ui, 20).y == 7.5f);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    assert(!keyboard_viewport(ui, &state, o).changed && cui_focused(ui) == 20);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    assert(!keyboard_viewport(ui, &state, o).changed && !cui_event_consumed(ui, 0));

    assert(cui_queue_accessibility_action(ui, 10, CUI_ACCESSIBILITY_FOCUS));
    assert(!keyboard_viewport(ui, &state, o).changed && cui_focused(ui) == 10);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_PAGEDOWN}));
    o.disabled = true;
    assert(!keyboard_viewport(ui, &state, o).changed && !cui_event_consumed(ui, 0));
    assert(cui_focused(ui) != 10);
    cui_destroy(ui);
}
int main(void) {
    test_boundary_wheel_does_not_replay();
    test_nested_boundary_wheel_reaches_parent();
    test_keyboard_viewport();
    test_accessibility_reveal();
    test_equivalence();
    test_layers();
    test_keyboard_drag();
    test_fit_width();
    return 0;
}
