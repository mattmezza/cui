/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_scroll.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static bool allow_accept, consume_first;
static unsigned decisions;
static bool decide(void *user, cui_surface_result result) {
    (void)user;
    decisions++;
    return result != CUI_SURFACE_ACCEPTED || allow_accept;
}
static void key(cui_context *ui, cui_key key) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key}));
}
static bool button(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                   bool disabled) {
#ifdef CUI_SURFACE_BASE_ONLY
    (void)theme;
    cui_begin_box(ui, id, (cui_box){.width = 100, .height = 28});
    bool activated = cui_interact(ui, id, CUI_ROLE_BUTTON, name, disabled, false, 0).activated;
    cui_end_box(ui);
    return activated;
#else
    return cui_button(ui, id, theme, name, disabled);
#endif
}
static bool begin_with_outside_focus(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                                     cui_surface_options options,
                                     cui_popover_outside_focus outside_focus) {
#ifdef CUI_SURFACE_BASE_ONLY
    bool admitted = outside_focus == CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER
                        ? cui_base_surface_begin(ui, s, cui_string("Surface title"),
                                                 cui_string("Description"), options)
                        : cui_base_surface_begin_with_outside_focus(
                              ui, s, cui_string("Surface title"), cui_string("Description"),
                              options, outside_focus);
    if (!admitted)
        return false;
    cui_rect bounds = cui_surface_current_geometry(s, options);
    cui_begin_portal(ui, s->overlay.id, (cui_box){0}, bounds,
                     options.layer ? (int16_t)(options.layer + 1) : 101);
    cui_rect handle = cui_surface_resize_bounds(s, options);
    if (handle.w > 0 && handle.h > 0) {
        cui_begin_portal(ui, cui_surface_part_id(s->overlay.id, 5), (cui_box){0}, handle,
                         options.layer ? (int16_t)(options.layer + 2) : 102);
        cui_base_surface_submit_resize(ui, s, options);
        cui_end_box(ui);
    }
    cui_begin_box(ui, cui_surface_part_id(s->overlay.id, 4), (cui_box){.width = 100, .height = 20});
    cui_end_box(ui);
    if (!options.hide_close && (s->kind != CUI_SURFACE_ALERT || options.show_alert_close))
        button(ui, cui_surface_part_id(s->overlay.id, 1), theme, cui_string("Close"), false);
    return true;
#else
    if (outside_focus != CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER)
        return cui_popover_begin_with_outside_focus(ui, theme, s, cui_string("Surface title"),
                                                    cui_string("Description"), options,
                                                    (cui_popover_position){0}, outside_focus);
    return cui_surface_begin(ui, theme, s, cui_string("Surface title"), cui_string("Description"),
                             options);
#endif
}
static bool begin(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                  cui_surface_options options) {
    return begin_with_outside_focus(ui, theme, s, options,
                                    CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER);
}
static void end(cui_context *ui) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_end_box(ui);
    cui_base_surface_end(ui);
#else
    cui_surface_end(ui);
#endif
}
static cui_draw_list scene(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                           cui_surface_options options, bool body_closes) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    if (consume_first)
        assert(cui_consume_event(ui, 0));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    button(ui, 2, theme, cui_string("Background"), false);
    cui_begin_box(ui, 901, (cui_box){.width = 40, .height = 40, .clip = true});
    if (begin(ui, theme, s, options)) {
        if (s->kind == CUI_SURFACE_ALERT) {
            button(ui, cui_surface_part_id(s->overlay.id, 3), theme, cui_string("Cancel"), false);
            button(ui, cui_surface_part_id(s->overlay.id, 2), theme, cui_string("Confirm"), false);
        } else {
            if (button(ui, 20, theme, cui_string("First action"), false) && body_closes)
                cui_surface_close(ui, s, CUI_SURFACE_CLOSED);
            button(ui, 21, theme, cui_string("Disabled"), true);
            button(ui, 22, theme, cui_string("Last action"), false);
        }
        end(ui);
    }
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
#ifdef CUI_SURFACE_BASE_ONLY
    for (size_t i = 0; i < list.count; ++i)
        assert(list.commands[i].type == CUI_DRAW_CLIP_PUSH ||
               list.commands[i].type == CUI_DRAW_CLIP_POP);
#endif
    return list;
}
static void pointer(cui_context *ui, float x, float y) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
}
static cui_draw_list inset_sheet_scene(cui_context *ui, const cui_theme *theme,
                                       cui_surface_state *state, cui_surface_options options,
                                       cui_sheet_insets_v1 insets) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    button(ui, 1, theme, cui_string("Open"), false);
#ifdef CUI_SURFACE_BASE_ONLY
    cui_rect viewport;
    bool shown = cui_sheet_inset_viewport_v1(options.viewport, insets, &viewport);
    if (shown) {
        options.viewport = viewport;
        shown = begin(ui, theme, state, options);
    }
#else
    const cui_sheet_presentation_v1 presentation = {
        .insets = insets,
        .style = {.fields = CUI_SHEET_STYLE_BACKDROP_V1, .backdrop = {21, 31, 61, 99}}};
    bool shown = cui_sheet_present_v1(ui, theme, state, cui_string("Inspector"), (cui_str){0},
                                      options, presentation);
#endif
    if (shown)
        end(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}
static void inset_sheets(void) {
    const cui_rect viewport = {10, 12, 560, 360};
    const cui_sheet_insets_v1 insets = {.top = 28, .right = 16, .bottom = 20, .left = 24};
    cui_rect area;
    assert(cui_sheet_inset_viewport_v1(viewport, insets, &area));
    assert(area.x == 34 && area.y == 40 && area.w == 520 && area.h == 312);
    assert(cui_sheet_inset_viewport_v1((cui_rect){7.25f, 11.5f, 21, .5f},
                                       (cui_sheet_insets_v1){10, 30, 20, 10}, &area));
    assert(area.x == 12.25f && area.y == 11.5f && area.w == 1 && area.h == .5f);
    assert(!cui_sheet_inset_viewport_v1(viewport, (cui_sheet_insets_v1){.left = -1}, &area));
    assert(!cui_sheet_inset_viewport_v1(viewport, (cui_sheet_insets_v1){.right = INFINITY}, &area));
    assert(!cui_sheet_inset_viewport_v1((cui_rect){0}, insets, &area));
    assert(area.x == 12.25f && area.y == 11.5f && area.w == 1 && area.h == .5f);

#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    const cui_theme theme = cui_theme_light();
#endif
    const cui_rect expected[] = {
        {36, 42, 200, 308}, {352, 42, 200, 308}, {36, 42, 516, 185}, {36, 165, 516, 185}};
    for (unsigned edge = 0; edge < 4; ++edge) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state state;
        cui_surface_init(&state, 100, CUI_SURFACE_SHEET);
        cui_surface_open(ui, &state, 1);
        const cui_surface_options o = {
            .viewport = viewport, .width = 200, .height = 185, .margin = 2, .edge = edge};
        cui_draw_list draw = inset_sheet_scene(ui, &theme, &state, o, insets);
        cui_rect panel = cui_bounds(ui, 100), target = expected[edge];
        assert(panel.x == target.x && panel.y == target.y && panel.w == target.w &&
               panel.h == target.h);
#ifdef CUI_SURFACE_BASE_ONLY
        (void)draw;
#else
        bool backdrop = false;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type == CUI_DRAW_RECT && cmd->color.r == 21 && cmd->color.g == 31 &&
                cmd->color.b == 61 && cmd->color.a == 99) {
                backdrop = true;
                assert(cmd->bounds.x == viewport.x && cmd->bounds.y == viewport.y &&
                       cmd->bounds.w == viewport.w && cmd->bounds.h == viewport.h);
            }
        }
        assert(backdrop);
#endif
        cui_id resize = cui_surface_part_id(100, 5);
        cui_rect handle = cui_bounds(ui, resize);
        pointer(ui, handle.x + handle.w / 2, handle.y + handle.h / 2);
        key(ui, CUI_KEY_END);
        inset_sheet_scene(ui, &theme, &state, o, insets);
        panel = cui_bounds(ui, 100);
        assert(state.sheet_size == (edge < CUI_SHEET_TOP ? 516 : 308));
        assert(panel.x == 36 && panel.y == 42 && panel.w == 516 && panel.h == 308);
        assert(cui_focused(ui) == resize);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        bool range = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].id == resize)
                range = nodes[i].value == state.sheet_size &&
                        nodes[i].details.maximum == state.sheet_size;
        assert(range);
        const cui_sheet_insets_v1 narrow = {.top = 128, .right = 116, .bottom = 20, .left = 124};
        inset_sheet_scene(ui, &theme, &state, o, narrow);
        panel = cui_bounds(ui, 100);
        assert(panel.x == 136 && panel.y == 142 && panel.w == 316 && panel.h == 208);
        assert(state.sheet_size == (edge < CUI_SHEET_TOP ? 516 : 308));
        inset_sheet_scene(ui, &theme, &state, o, insets);
        panel = cui_bounds(ui, 100);
        assert(panel.w == 516 && panel.h == 308);
        pointer(ui, 50, 15); /* Inside the original viewport, above the panel. */
        inset_sheet_scene(ui, &theme, &state, o, insets);
        assert(!state.overlay.open && cui_focused(ui) == 1 &&
               cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);

        cui_surface_open(ui, &state, 1);
        cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
        inset_sheet_scene(ui, &theme, &state, o, (cui_sheet_insets_v1){.right = NAN});
        assert(state.overlay.open && state.pending_close == CUI_SURFACE_CLOSED);
        inset_sheet_scene(ui, &theme, &state, o, insets);
        assert(!state.overlay.open && cui_surface_take_result(&state) == CUI_SURFACE_CLOSED);
        cui_destroy(ui);
    }
}
typedef struct {
    unsigned background, covered, panel, scrolls;
    bool close_during_submission, trap_focus, empty_panel;
    cui_id scroll_target;
} nonmodal_probe;
static void nonmodal_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *state,
                           cui_surface_options options, float dt, nonmodal_probe *probe) {
    assert(cui_begin_frame(ui, 600, 400, dt));
    button(ui, 1, theme, cui_string("Open inspector"), false);
    probe->background += button(ui, 2, theme, cui_string("Workspace action"), false);
    cui_begin_portal(ui, 95, (cui_box){0}, (cui_rect){460, 250, 128, 50}, 1);
    probe->covered += button(ui, 3, theme, cui_string("Covered action"), false);
    cui_end_box(ui);
    if (probe->trap_focus) {
        cui_begin_portal(ui, 96, (cui_box){0}, (cui_rect){20, 200, 555, 150}, 1);
        cui_interact(ui, 96, CUI_ROLE_GROUP, cui_string("Workspace scroll"), false, false, 0);
        cui_set_semantic_details(ui, 96,
                                 (cui_semantic_details){.scrollable = true, .scroll_max_y = 500});
        cui_end_box(ui);
        size_t count;
        const cui_event *events = cui_frame_events(ui, &count);
        for (size_t i = 0; i < count; i++)
            if (events[i].type == CUI_EVENT_SCROLL) {
                probe->scrolls++;
                probe->scroll_target = cui_event_target(ui, i);
            }
    }
#ifdef CUI_SURFACE_BASE_ONLY
    bool shown =
        probe->trap_focus
            ? cui_base_sheet_begin_with_input_v1(ui, state, cui_string("Inspector"), (cui_str){0},
                                                 options, CUI_SHEET_INPUT_TRAPPED_FOCUS_V1)
            : cui_base_sheet_begin_nonmodal_v1(ui, state, cui_string("Inspector"), (cui_str){0},
                                               options);
    if (shown)
        cui_begin_portal(ui, state->overlay.id, (cui_box){0},
                         cui_surface_current_geometry(state, options), 101);
#else
    bool shown =
        probe->trap_focus
            ? cui_sheet_begin_composed_v2(
                  ui, theme, state, cui_string("Inspector"), (cui_str){0}, options,
                  (cui_sheet_composition_v2){.input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1})
            : cui_sheet_present_nonmodal_v1(ui, theme, state, cui_string("Inspector"), (cui_str){0},
                                            options, (cui_sheet_presentation_v1){0});
#endif
    if (shown) {
        if (!probe->empty_panel) {
            probe->panel += button(ui, 20, theme, cui_string("Inspector action"), false);
            if (probe->trap_focus)
                button(ui, 21, theme, cui_string("Apply changes"), false);
        }
        if (probe->close_during_submission)
            cui_surface_close(ui, state, CUI_SURFACE_CLOSED);
        end(ui);
    }
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void pointer_on(cui_context *ui, cui_id id) {
    cui_rect r = cui_bounds(ui, id);
    assert(r.w > 0 && r.h > 0);
    pointer(ui, r.x + r.w / 2, r.y + r.h / 2);
}
static void sheet_focus_frame(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                              cui_sheet_input_v1 input, bool only_far_control, cui_id late_focus) {
    cui_surface_options options = {.viewport = {0, 0, 600, 400},
                                   .width = 260,
                                   .edge = CUI_SHEET_RIGHT,
                                   .hide_close = true,
                                   .no_sheet_resize = true};
    assert(cui_begin_frame(ui, 600, 400, .016f));
    button(ui, 1, theme, cui_string("Open"), false);
#ifdef CUI_SURFACE_BASE_ONLY
    assert(cui_base_sheet_begin_with_input_v1(ui, s, cui_string("Preferences"), (cui_str){0},
                                              options, input));
    cui_begin_portal(ui, s->overlay.id, (cui_box){0}, cui_surface_current_geometry(s, options),
                     101);
    cui_begin_box(ui, cui_surface_part_id(s->overlay.id, 4), (cui_box){.height = 30});
    cui_end_box(ui);
    cui_begin_box(ui, cui_surface_part_id(s->overlay.id, 6),
                  (cui_box){.width = -1, .height = 280, .clip = true, .offset_y = -s->body_scroll});
    cui_base_surface_submit_body(ui, s);
    cui_begin_box(ui, cui_surface_part_id(s->overlay.id, 7), (cui_box){.width = -1});
#else
    assert(cui_sheet_begin_composed_v2(ui, theme, s, cui_string("Preferences"), (cui_str){0},
                                       options, (cui_sheet_composition_v2){.input = input}));
#endif
    if (!only_far_control)
        assert(!button(ui, 20, theme, cui_string("First preference"), false));
    cui_begin_box(ui, 0, (cui_box){.height = 740, .fixed_height = true});
    cui_end_box(ui);
    assert(!button(ui, 22, theme, cui_string("Last preference"), false));
    if (!only_far_control) {
        cui_begin_box(ui, 0, (cui_box){.height = 360, .fixed_height = true});
        cui_end_box(ui);
        cui_begin_box(
            ui, 24,
            (cui_box){
                .width = -1, .height = 100, .fixed_height = true, .clip = true, .offset_y = -70});
        cui_interact(ui, 24, CUI_ROLE_GROUP, cui_string("Nested scroll"), false, false, 0);
        cui_set_semantic_details(
            ui, 24,
            (cui_semantic_details){.scrollable = true, .scroll_y = 70, .scroll_max_y = 200});
        cui_begin_box(ui, 0, (cui_box){.height = 230, .fixed_height = true});
        cui_end_box(ui);
        assert(!button(ui, 25, theme, cui_string("Nested preference"), false));
        cui_end_box(ui);
    }
#ifdef CUI_SURFACE_BASE_ONLY
    cui_end_box(ui);
    cui_end_box(ui);
#else
    cui_surface_footer_begin(ui, theme);
#endif
    assert(!button(ui, 30, theme, cui_string("Apply preferences"), false));
    if (late_focus)
        cui_focus(ui, late_focus);
    end(ui);
    cui_end_frame(ui);
    cui_diagnostic diagnostic;
    if (cui_first_diagnostic(ui, &diagnostic))
        fprintf(stderr, "Sheet input %d error %d operation %s message %s id %llu\n", input,
                (int)cui_last_error(ui), diagnostic.operation, diagnostic.message,
                (unsigned long long)diagnostic.id);
    assert(cui_last_error(ui) == CUI_OK);
}
static bool sheet_body_contains_y(cui_context *ui, const cui_surface_state *s, cui_id id) {
    cui_rect target = cui_bounds(ui, id);
    return target.h > 0 && target.y >= s->body_viewport.y - .1f &&
           target.y + target.h <= s->body_viewport.y + s->body_viewport.h + .1f;
}
static void sheet_focus_reveal(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
#endif
    for (unsigned mode = CUI_SHEET_INPUT_MODAL_V1; mode <= CUI_SHEET_INPUT_TRAPPED_FOCUS_V1;
         ++mode) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state s;
        cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
        cui_surface_open(ui, &s, 0);
        cui_sheet_input_v1 input = (cui_sheet_input_v1)mode;
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        cui_focus(ui, 20);
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        float header_y = cui_bounds(ui, cui_surface_part_id(100, 4)).y;
        float footer_y = cui_bounds(ui, 30).y;
        assert(cui_focused(ui) == 20 && s.body_scroll == 0 && sheet_body_contains_y(ui, &s, 20));
        assert(!sheet_body_contains_y(ui, &s, 22));

        key(ui, CUI_KEY_TAB);
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 22 && s.body_scroll > 0 && sheet_body_contains_y(ui, &s, 22));
        assert(cui_bounds(ui, cui_surface_part_id(100, 4)).y == header_y &&
               cui_bounds(ui, 30).y == footer_y);

        cui_rect body = s.body_viewport;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = body.x + body.w / 2,
                                               .y = body.y + body.h / 2,
                                               .dy = 100}));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 22 && s.body_scroll == 0 && !sheet_body_contains_y(ui, &s, 22));

        assert(cui_queue_accessibility_action(ui, 30, CUI_ACCESSIBILITY_FOCUS));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 30 && s.body_scroll == 0);
        assert(cui_queue_accessibility_action(ui, 25, CUI_ACCESSIBILITY_FOCUS));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 25 && sheet_body_contains_y(ui, &s, 24));
        assert(cui_bounds(ui, 25).y > cui_bounds(ui, 24).y + cui_bounds(ui, 24).h);

        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                               .key = CUI_KEY_TAB,
                                               .modifiers = CUI_MOD_SHIFT}));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 22 && sheet_body_contains_y(ui, &s, 22));
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                               .key = CUI_KEY_TAB,
                                               .modifiers = CUI_MOD_SHIFT}));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 20 && sheet_body_contains_y(ui, &s, 20));
        assert(cui_bounds(ui, cui_surface_part_id(100, 4)).y == header_y &&
               cui_bounds(ui, 30).y == footer_y);

        sheet_focus_frame(ui, &theme, &s, input, false, 22);
        assert(cui_focused(ui) == 22 && !sheet_body_contains_y(ui, &s, 22));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(cui_focused(ui) == 22 && sheet_body_contains_y(ui, &s, 22));
        cui_destroy(ui);
    }

    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_surface_state s;
    cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
    cui_surface_open(ui, &s, 0);
    sheet_focus_frame(ui, &theme, &s, CUI_SHEET_INPUT_TRAPPED_FOCUS_V1, true, 0);
    assert(cui_focused(ui) == 22 && s.body_scroll == 0 && !sheet_body_contains_y(ui, &s, 22));
    sheet_focus_frame(ui, &theme, &s, CUI_SHEET_INPUT_TRAPPED_FOCUS_V1, true, 0);
    assert(cui_focused(ui) == 22 && s.body_scroll > 0 && sheet_body_contains_y(ui, &s, 22));
    cui_destroy(ui);
}
#ifndef CUI_SURFACE_BASE_ONLY
static void sheet_accessibility_reveal(void) {
    cui_theme theme = cui_theme_light();
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    for (unsigned mode = CUI_SHEET_INPUT_MODAL_V1; mode <= CUI_SHEET_INPUT_TRAPPED_FOCUS_V1;
         ++mode) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state s;
        const cui_sheet_input_v1 input = (cui_sheet_input_v1)mode;
        const cui_id header = cui_surface_part_id(100, 4);
        cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
        cui_surface_open(ui, &s, 1);
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        cui_focus(ui, 30);
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        const float header_y = cui_bounds(ui, header).y, footer_y = cui_bounds(ui, 30).y;
        assert(cui_focused(ui) == 30 && s.body_scroll == 0 && !sheet_body_contains_y(ui, &s, 22));
        assert(!cui_accessibility_action_supported(ui, 30, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

        assert(
            cui_queue_accessibility_scroll_into_view_v1(ui, 22, CUI_ACCESSIBILITY_SCROLL_TOP_EDGE));
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(s.body_scroll == 0);
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        assert(sheet_body_contains_y(ui, &s, 22) && s.body_scroll > 0);
        assert(fabsf(cui_bounds(ui, 22).y - s.body_viewport.y) < .1f);
        assert(cui_focused(ui) == 30 && cui_bounds(ui, header).y == header_y &&
               cui_bounds(ui, 30).y == footer_y);

        s.body_scroll = 0;
        sheet_focus_frame(ui, &theme, &s, input, false, 0);
        for (unsigned staged = 0; staged <= 1; ++staged) {
            assert(cui_queue_accessibility_action(ui, 22, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
            if (staged)
                sheet_focus_frame(ui, &theme, &s, input, false, 0);
            cui_overlay_close(ui, &s.overlay);
            cui_surface_open(ui, &s, 1);
            sheet_focus_frame(ui, &theme, &s, input, false, 0);
            sheet_focus_frame(ui, &theme, &s, input, false, 0);
            assert(s.body_scroll == 0 && !sheet_body_contains_y(ui, &s, 22));
        }
        cui_destroy(ui);
    }
}
#endif
static void nonmodal_sheet(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    const cui_theme theme = cui_theme_light();
#endif
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_SHEET);
    cui_surface_options o = {.viewport = {0, 0, 600, 400},
                             .width = 260,
                             .edge = CUI_SHEET_RIGHT,
                             .sheet_animation_seconds = .25f,
                             .hide_close = true,
                             .no_sheet_resize = true};
    nonmodal_probe probe = {0};
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    cui_surface_open(ui, &state, 1);
    nonmodal_scene(ui, &theme, &state, o, .25f, &probe);
    assert(state.overlay.open && !state.overlay.modal);
    pointer_on(ui, 2);
    pointer_on(ui, 3);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(state.overlay.open && probe.background == 1 && probe.covered == 0 &&
           cui_focused(ui) == 2);
    pointer_on(ui, 20);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(probe.panel == 1 && cui_focused(ui) == 20);
    key(ui, CUI_KEY_TAB);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(cui_focused(ui) == 1 && state.overlay.open);

    cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(state.sheet_closing && cui_surface_take_result(&state) == CUI_SURFACE_NONE);
    pointer_on(ui, 20);
    pointer_on(ui, 2);
    nonmodal_scene(ui, &theme, &state, o, .125f, &probe);
    assert(state.overlay.open && probe.background == 2 && probe.panel == 1 && cui_focused(ui) == 2);
    nonmodal_scene(ui, &theme, &state, o, .125f, &probe);
    assert(!state.overlay.open && cui_focused(ui) == 2);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_CLOSED);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_NONE);

    o.sheet_animation_seconds = 0;
    cui_surface_open(ui, &state, 1);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    pointer_on(ui, 20);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(cui_focused(ui) == 20);
    key(ui, CUI_KEY_ESCAPE);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(!state.overlay.open && cui_focused(ui) == 1 &&
           cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);

    cui_surface_open(ui, &state, 1);
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    pointer_on(ui, 2);
    probe.close_during_submission = true;
    nonmodal_scene(ui, &theme, &state, o, 0, &probe);
    assert(!state.overlay.open && cui_focused(ui) == 2 &&
           cui_surface_take_result(&state) == CUI_SURFACE_CLOSED);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(nodes[i].id != 100 && nodes[i].id != 20);
    cui_destroy(ui);
}

static void trapped_sheet(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    const cui_theme theme = cui_theme_light();
#endif
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_SHEET);
    const cui_surface_options options = {.viewport = {0, 0, 600, 400},
                                         .width = 260,
                                         .edge = CUI_SHEET_RIGHT,
                                         .sheet_animation_seconds = .25f,
                                         .hide_close = true,
                                         .no_sheet_resize = true};
    nonmodal_probe probe = {.trap_focus = true};
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    cui_surface_open(ui, &state, 1);
    nonmodal_scene(ui, &theme, &state, options, .25f, &probe);
    assert(state.overlay.open && !state.overlay.modal && cui_focused(ui) == 20);

    key(ui, CUI_KEY_TAB);
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(cui_focused(ui) == 21);
    pointer_on(ui, 2);
    pointer_on(ui, 3);
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(probe.background == 1 && probe.covered == 0 && state.overlay.open);
    assert(cui_focused(ui) == 21);
    assert(!cui_focus_restore(ui, 2)); /* Background popup dismissal cannot move focus. */
    cui_focus(ui, 0);
    assert(cui_focused(ui) == 21);
    key(ui, CUI_KEY_TAB);
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(cui_focused(ui) == 20);

    cui_event scroll = {.type = CUI_EVENT_SCROLL, .x = 30, .y = 290, .dy = -42};
    assert(cui_queue_event(ui, scroll));
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(probe.scrolls == 1 && probe.scroll_target == 96);
    scroll.x = 475;
    assert(cui_queue_event(ui, scroll));
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(probe.scrolls == 2 && probe.scroll_target != 96);

    for (unsigned point = 0; point < 2; point++) {
        unsigned before = probe.scrolls;
        float x = point ? 475 : 30;
        cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                           .pointer_type = CUI_POINTER_TOUCH,
                           .pointer_id = point + 1,
                           .x = x,
                           .y = 305};
        assert(cui_queue_event(ui, touch));
        touch.type = CUI_EVENT_POINTER_MOVE;
        touch.y = 265;
        assert(cui_queue_event(ui, touch));
        nonmodal_scene(ui, &theme, &state, options, 0, &probe);
        if (!point)
            assert(probe.scrolls > before && probe.scroll_target == 96);
        else
            assert(probe.scrolls == before || probe.scroll_target != 96);
        touch.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, touch));
        nonmodal_scene(ui, &theme, &state, options, 0, &probe);
        assert(cui_focused(ui) == 20 && state.overlay.open);
    }

    key(ui, CUI_KEY_ESCAPE);
    nonmodal_scene(ui, &theme, &state, options, 0, &probe);
    assert(state.sheet_closing && cui_focused(ui) == 20);
    pointer_on(ui, 20);
    pointer_on(ui, 2);
    nonmodal_scene(ui, &theme, &state, options, .125f, &probe);
    assert(state.overlay.open && probe.background == 2 && probe.panel == 0 &&
           cui_focused(ui) == 20);
    nonmodal_scene(ui, &theme, &state, options, .125f, &probe);
    assert(!state.overlay.open && cui_focused(ui) == 1);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_NONE);
    probe.empty_panel = true;
    cui_surface_open(ui, &state, 1);
    nonmodal_scene(ui, &theme, &state, options, .25f, &probe);
    assert(state.overlay.open && !cui_focused(ui));
    key(ui, CUI_KEY_ESCAPE);
    nonmodal_scene(ui, &theme, &state, options, .25f, &probe);
    nonmodal_scene(ui, &theme, &state, options, .25f, &probe);
    assert(!state.overlay.open && cui_focused(ui) == 1);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);
    cui_destroy(ui);
}
static void dialog_events(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme themes[4] = {0};
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    for (unsigned theme = 0; theme < 4; ++theme) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        cui_surface_state s;
        cui_surface_init(&s, 100, CUI_SURFACE_DIALOG);
        cui_surface_options options = {.viewport = {0, 0, 600, 400}, .width = 300, .height = 260};
        scene(ui, &themes[theme], &s, options, false);
        cui_focus(ui, 1);
        cui_surface_open(ui, &s, 1);
        scene(ui, &themes[theme], &s, options, false);
        cui_rect bounds = cui_bounds(ui, 100);
        assert(bounds.x == 150 && bounds.y == 70 && bounds.w == 300 && bounds.h == 260);
        assert(cui_bounds(ui, 20).x >= bounds.x &&
               cui_bounds(ui, 20).x > 40); /* Portal escapes parent clip. */
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        bool dialog = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].id == 100) {
                dialog = true;
                assert(nodes[i].role == CUI_ROLE_DIALOG &&
                       nodes[i].details.description.length == 11 &&
                       nodes[i].details.labelled_by == cui_surface_part_id(100, 4));
            }
        assert(dialog);
        for (unsigned i = 0; i < 23; ++i)
            key(ui, CUI_KEY_TAB);
        scene(ui, &themes[theme], &s, options, false);
        assert(cui_focused(ui) == 20 || cui_focused(ui) == 22 ||
               cui_focused(ui) == cui_surface_part_id(100, 1));
        consume_first = true;
        key(ui, CUI_KEY_ESCAPE);
        scene(ui, &themes[theme], &s, options, false);
        assert(s.overlay.open && cui_surface_take_result(&s) == CUI_SURFACE_NONE);
        consume_first = false;
        key(ui, CUI_KEY_ESCAPE);
        scene(ui, &themes[theme], &s, options, false);
        assert(!s.overlay.open && cui_focused(ui) == 1 &&
               cui_surface_take_result(&s) == CUI_SURFACE_CANCELLED);
        assert(cui_surface_take_result(&s) == CUI_SURFACE_NONE);
        cui_surface_open(ui, &s, 1);
        scene(ui, &themes[theme], &s, options, false);
        consume_first = true;
        pointer(ui, 5, 5);
        scene(ui, &themes[theme], &s, options, false);
        assert(s.overlay.open);
        consume_first = false;
        pointer(ui, 5, 5);
        scene(ui, &themes[theme], &s, options, false);
        assert(!s.overlay.open && cui_focused(ui) == 1);
        cui_surface_open(ui, &s, 1);
        scene(ui, &themes[theme], &s, options, false);
        cui_focus(ui, 20);
        key(ui, CUI_KEY_ENTER);
        scene(ui, &themes[theme], &s, options, true);
        assert(!s.overlay.open && cui_focused(ui) == 1 &&
               cui_surface_take_result(&s) == CUI_SURFACE_CLOSED);
        nodes = cui_semantics(ui, &count);
        for (size_t i = 0; i < count; ++i)
            assert(nodes[i].id != 100 && nodes[i].id != 20);
        cui_destroy(ui);
    }
}
static void confirmation_and_popover(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state s;
    cui_surface_init(&s, 100, CUI_SURFACE_ALERT);
    cui_surface_options options = {
        .viewport = {0, 0, 600, 400}, .width = 300, .height = 260, .decide = decide};
    scene(ui, &theme, &s, options, false);
    cui_surface_open(ui, &s, 1);
    scene(ui, &theme, &s, options, false);
    pointer(ui, 5, 5);
    scene(ui, &theme, &s, options, false);
    assert(s.overlay.open); /* Alert dialogs do not dismiss on outside presses by default. */
    allow_accept = false;
    decisions = 0;
    cui_focus(ui, cui_surface_part_id(100, 2));
    key(ui, CUI_KEY_ENTER);
    scene(ui, &theme, &s, options, false);
    assert(s.overlay.open && decisions == 1 && s.result == CUI_SURFACE_NONE);
    allow_accept = true;
    key(ui, CUI_KEY_ENTER);
    scene(ui, &theme, &s, options, false);
    assert(!s.overlay.open && decisions == 2 && cui_focused(ui) == 1 &&
           cui_surface_take_result(&s) == CUI_SURFACE_ACCEPTED);
    cui_surface_init(&s, 100, CUI_SURFACE_POPOVER);
    options.anchor = (cui_rect){500, 350, 50, 30};
    options.side = CUI_POPUP_BELOW;
    options.no_escape_dismiss = options.no_outside_dismiss = true;
    cui_surface_open(ui, &s, 1);
    scene(ui, &theme, &s, options, false);
    cui_rect panel = cui_bounds(ui, 100);
    assert(panel.x + panel.w <= 600 && panel.y + panel.h <= 400 && panel.y < options.anchor.y);
    cui_focus(ui, 1);
    key(ui, CUI_KEY_TAB);
    scene(ui, &theme, &s, options, false);
    assert(cui_focused(ui) ==
           2); /* Nonmodal popovers leave background keyboard navigation available. */
    key(ui, CUI_KEY_ESCAPE);
    pointer(ui, 5, 5);
    scene(ui, &theme, &s, options, false);
    assert(s.overlay.open);
    cui_destroy(ui);
}
typedef struct {
    cui_context *ui;
    const cui_surface_state *surface;
    unsigned count, decisions;
    cui_id focus;
    cui_surface_result result;
    bool veto;
} popover_close_observation;
static void observe_popover_close(void *user, cui_surface_result result) {
    popover_close_observation *close = user;
    assert(!close->surface->overlay.open && close->surface->result == result);
    close->count++;
    close->focus = cui_focused(close->ui);
    close->result = result;
}
static bool decide_popover_close(void *user, cui_surface_result result) {
    popover_close_observation *close = user;
    assert(close->surface->overlay.open && result == CUI_SURFACE_CANCELLED);
    close->decisions++;
    return !close->veto;
}
static bool popover_focus_frame(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                                cui_surface_options options,
                                cui_popover_outside_focus outside_focus) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    if (consume_first)
        assert(cui_consume_event(ui, 0));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    bool clicked = button(ui, 2, theme, cui_string("Background"), false);
    if (begin_with_outside_focus(ui, theme, s, options, outside_focus)) {
        button(ui, 20, theme, cui_string("First action"), false);
        end(ui);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return clicked;
}
static void check_popover_outside_focus(cui_popover_outside_focus outside_focus, bool modal) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_POPOVER);
    popover_close_observation close = {.ui = ui, .surface = &state};
    cui_surface_options options = {.viewport = {0, 0, 600, 400},
                                   .anchor = {100, 100, 30, 30},
                                   .width = 280,
                                   .height = 200,
                                   .modal_popover = modal,
                                   .decide = decide_popover_close,
                                   .decision_user = &close,
                                   .on_close = observe_popover_close,
                                   .close_user = &close};
    popover_focus_frame(ui, &theme, &state, options, outside_focus);
    cui_surface_open(ui, &state, 1);
    popover_focus_frame(ui, &theme, &state, options, outside_focus);
    cui_focus(ui, 20);
    cui_rect outside = cui_bounds(ui, 2);
    float x = outside.x + outside.w / 2, y = outside.y + outside.h / 2;
    if (!modal && outside_focus == CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER) {
        consume_first = true;
        pointer(ui, x, y);
        popover_focus_frame(ui, &theme, &state, options, outside_focus);
        assert(state.overlay.open && close.decisions == 0 && close.count == 0);
        consume_first = false;
        close.veto = true;
        pointer(ui, x, y);
        popover_focus_frame(ui, &theme, &state, options, outside_focus);
        assert(state.overlay.open && close.decisions == 1 && close.count == 0);
        close.veto = false;
    }
    pointer(ui, x, y);
    assert(popover_focus_frame(ui, &theme, &state, options, outside_focus) == !modal);
    assert(!state.overlay.open && close.count == 1 && close.result == CUI_SURFACE_CANCELLED);
    cui_id expected = !modal && outside_focus == CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER ? 2 : 1;
    assert(close.focus == expected && cui_focused(ui) == expected);

    cui_surface_open(ui, &state, 1);
    popover_focus_frame(ui, &theme, &state, options, outside_focus);
    cui_focus(ui, 20);
    key(ui, CUI_KEY_ESCAPE);
    popover_focus_frame(ui, &theme, &state, options, outside_focus);
    assert(!state.overlay.open && close.count == 2 && close.focus == 1 && cui_focused(ui) == 1);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_NONE && close.count == 2);
    if (!modal && outside_focus == CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER) {
        cui_surface_open(ui, &state, 1);
        popover_focus_frame(ui, &theme, &state, options, outside_focus);
        cui_focus(ui, 20);
        pointer(ui, 580, 380);
        assert(!popover_focus_frame(ui, &theme, &state, options, outside_focus));
        assert(!state.overlay.open && close.count == 3 && close.focus == 0 && cui_focused(ui) == 0);

        cui_surface_open(ui, &state, 1);
        popover_focus_frame(ui, &theme, &state, options, outside_focus);
        cui_focus(ui, 20);
        cui_surface_request_close(ui, &state, CUI_SURFACE_CANCELLED);
        popover_focus_frame(ui, &theme, &state, options, outside_focus);
        assert(!state.overlay.open && close.count == 4 && close.focus == 1 && cui_focused(ui) == 1);
    }
    cui_destroy(ui);
}
static void popover_outside_focus(void) {
    check_popover_outside_focus(CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER, false);
    check_popover_outside_focus(CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER, false);
    check_popover_outside_focus(CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER, true);
}
#ifndef CUI_SURFACE_BASE_ONLY
typedef struct {
    popover_close_observation completed;
    cui_popover_dismiss_request_v1 requests[8];
    size_t count, accept_call;
    bool open;
} controlled_popover;

static bool request_popover_dismissal(void *user, const cui_popover_dismiss_request_v1 *request) {
    controlled_popover *owner = user;
    assert(owner->count < sizeof(owner->requests) / sizeof(owner->requests[0]));
    assert(owner->open && owner->completed.surface->overlay.open);
    assert(request->current_open && !request->requested_open);
    assert(request->event.kind == CUI_COMPONENT_EVENT_REQUEST && request->event.target == 100);
    assert(!(request->event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    owner->requests[owner->count++] = *request;
    if (owner->count != owner->accept_call)
        return false;
    owner->open = request->requested_open;
    return true;
}

static void controlled_popover_closed(void *user, cui_surface_result result) {
    controlled_popover *owner = user;
    assert(!owner->open && owner->count == owner->accept_call);
    assert(owner->requests[owner->count - 1].close_result == result);
    observe_popover_close(&owner->completed, result);
}

static cui_popover_control_result_v1 controlled_popover_frame(cui_context *ui, cui_surface_state *s,
                                                              controlled_popover *owner,
                                                              cui_surface_options options,
                                                              bool inert, bool omit, bool consume,
                                                              bool use_policy) {
    const cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 600, 400, .016f));
    if (consume)
        assert(cui_consume_event(ui, 0));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, &theme, cui_string("Open"), false);
    button(ui, 2, &theme, cui_string("Background"), false);
    cui_begin_box(ui, 901, (cui_box){.inert = inert});
    cui_popover_control_result_v1 result = {0};
    if (!omit) {
        result = cui_popover_begin_controlled_v1(
            ui, &theme, s, cui_string("Account"), cui_string("Profile"), options,
            (cui_popover_position){.mode = CUI_POPOVER_POSITION_ANCHOR, .arrow = true},
            CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER,
            (cui_popover_control_v1){.trigger = 1,
                                     .open = owner->open,
                                     .on_dismiss = use_policy ? request_popover_dismissal : NULL,
                                     .user = owner});
        if (result.accepted_close == CUI_SURFACE_CANCELLED &&
            owner->requests[owner->count - 1].cause == CUI_POPOVER_DISMISS_OUTSIDE_PRESS_V1)
            assert(!cui_event_consumed(ui, owner->requests[owner->count - 1].event.event_index));
        if (result.submitted) {
            button(ui, 20, &theme, cui_string("First action"), false);
            end(ui);
        }
    }
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}

static void popover_controlled_events(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state state;
    assert(ui);
    cui_surface_init(&state, 100, CUI_SURFACE_POPOVER);
    controlled_popover owner = {.completed = {.ui = ui, .surface = &state}, .open = true};
    cui_surface_options options = {.viewport = {0, 0, 600, 400},
                                   .anchor = {100, 100, 30, 30},
                                   .width = 280,
                                   .height = 200,
                                   .on_close = controlled_popover_closed,
                                   .close_user = &owner};
    const cui_theme theme = cui_theme_light();
    assert(!cui_popover_begin_controlled_v1(ui, &theme, &state, cui_string("Account"), (cui_str){0},
                                            options, (cui_popover_position){0},
                                            CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER,
                                            (cui_popover_control_v1){.trigger = 1, .open = true})
                .valid);
    options.decide = decide;
    assert(!controlled_popover_frame(ui, &state, &owner, options, false, false, false, true).valid);
    assert(!state.overlay.open && !owner.count);
    options.decide = NULL;
    cui_popover_control_result_v1 r =
        controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(r.valid && r.submitted && r.open && r.request_count == 0);

    cui_focus(ui, 20);
    key(ui, CUI_KEY_ESCAPE);
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, true, true);
    assert(r.submitted && r.open && !r.request_count && !owner.count);
    key(ui, CUI_KEY_ESCAPE);
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, false);
    assert(r.submitted && r.open && !r.request_count && !owner.count);
    key(ui, CUI_KEY_ESCAPE);
    (void)controlled_popover_frame(ui, &state, &owner, options, false, true, false, true);
    assert(state.overlay.open && !owner.count && !owner.completed.count);

    cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
    r = controlled_popover_frame(ui, &state, &owner, options, true, false, false, true);
    assert(r.submitted && r.open && !r.request_count && !owner.count);
    assert(state.pending_close == CUI_SURFACE_CLOSED);
    (void)controlled_popover_frame(ui, &state, &owner, options, true, true, false, true);
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(r.submitted && r.open && r.request_count == 1 && owner.count == 1);
    assert(owner.requests[0].cause == CUI_POPOVER_DISMISS_REQUEST_V1 &&
           owner.requests[0].event.source == CUI_COMPONENT_EVENT_SOURCE_PROGRAMMATIC &&
           owner.requests[0].event.flags == CUI_COMPONENT_EVENT_HAS_SOURCE);

    cui_focus(ui, 20);
    cui_rect outside = cui_bounds(ui, 2);
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = outside.x + outside.w / 2,
                       .y = outside.y + outside.h / 2,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 17,
                       .pointer_device = 55};
    assert(cui_queue_event(ui, touch));
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(r.submitted && r.open && r.request_count == 1);
    const cui_popover_dismiss_request_v1 outside_request = owner.requests[1];
    assert(outside_request.cause == CUI_POPOVER_DISMISS_OUTSIDE_PRESS_V1 &&
           outside_request.event_type == CUI_EVENT_POINTER_DOWN &&
           outside_request.event.event_index == 0 &&
           outside_request.event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER &&
           outside_request.pointer.type == CUI_POINTER_TOUCH &&
           outside_request.pointer.contact == touch.pointer_id &&
           outside_request.pointer.device == touch.pointer_device &&
           outside_request.pointer.x == touch.x && outside_request.pointer.y == touch.y);
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, touch));
    cui_focus(ui, 20);
    (void)controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);

    cui_focus(ui, 20);
    size_t next = owner.count;
    owner.accept_call = next + 2;
    cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                           .key = CUI_KEY_ESCAPE,
                                           .modifiers = CUI_MOD_SHIFT}));
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(r.valid && !r.submitted && !r.open && r.request_count == 2 &&
           r.accepted_close == CUI_SURFACE_CANCELLED);
    assert(owner.requests[next].cause == CUI_POPOVER_DISMISS_REQUEST_V1);
    const cui_popover_dismiss_request_v1 escape = owner.requests[next + 1];
    assert(escape.cause == CUI_POPOVER_DISMISS_ESCAPE_V1 && escape.key == CUI_KEY_ESCAPE &&
           escape.modifiers == CUI_MOD_SHIFT && escape.event.event_index == 0 &&
           escape.event.frame_sequence &&
           escape.event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(owner.completed.count == 1 && owner.completed.focus == 1);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_NONE && owner.completed.count == 1);

    owner.open = true;
    (void)controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    owner.accept_call = owner.count + 1;
    assert(cui_queue_accessibility_action(ui, cui_surface_part_id(100, 1),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(!r.open && r.request_count == 1 && r.accepted_close == CUI_SURFACE_CLOSED);
    const cui_popover_dismiss_request_v1 ax = owner.requests[owner.count - 1];
    assert(ax.event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY &&
           ax.cause == CUI_POPOVER_DISMISS_CLOSE_BUTTON_V1 &&
           ax.accessibility_action == CUI_ACCESSIBILITY_ACTIVATE);

    owner.open = true;
    (void)controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    owner.accept_call = owner.count + 1;
    cui_focus(ui, 20);
    pointer(ui, touch.x, touch.y);
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(!r.open && r.request_count == 1 && r.accepted_close == CUI_SURFACE_CANCELLED);
    assert(owner.completed.count == 3 && owner.completed.focus == 2);
    r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
    assert(!r.open && !r.submitted && !r.request_count && r.accepted_close == CUI_SURFACE_NONE);

    for (cui_id focus = 2; focus <= 20; focus += 18) {
        owner.open = true;
        (void)controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
        cui_focus(ui, focus);
        cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
        owner.open = false;
        r = controlled_popover_frame(ui, &state, &owner, options, false, false, false, true);
        assert(r.valid && !r.submitted && !r.open && !r.request_count);
        assert(cui_focused(ui) == (focus == 20 ? 1 : 2));
        assert(state.pending_close == CUI_SURFACE_NONE && state.result == CUI_SURFACE_NONE);
    }
    assert(owner.completed.count == 3);
    cui_destroy(ui);
    assert(escape.key == CUI_KEY_ESCAPE && outside_request.pointer.contact == 17);
}
#endif
static const cui_semantic *find_semantic(cui_context *ui, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}
static void popover_link_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                               bool omit_panel, bool omit_trigger) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400, .gap = 8});
    bool opening = !omit_trigger && button(ui, 1, theme, cui_string("Open account"), false);
    if (!omit_trigger) {
        cui_semantic_details details = find_semantic(ui, 1)->details;
        details.description = cui_string("Account options");
        cui_set_semantic_details(ui, 1, details);
    }
    button(ui, 2, theme, cui_string("Another control"), false);
    if (opening)
        cui_surface_open(ui, s, 1);
    bool admitted = !omit_panel && begin(ui, theme, s,
                                         (cui_surface_options){.viewport = {0, 0, 600, 400},
                                                               .anchor = {0, 0, 110, 30},
                                                               .width = 280,
                                                               .height = 200});
    if (admitted) {
        if (opening)
            cui_focus(ui, 20);
        if (button(ui, 20, theme, cui_string("Apply"), false))
            cui_surface_close(ui, s, CUI_SURFACE_ACCEPTED);
        end(ui);
    }
    assert(cui_popover_link_trigger(ui, s, 1, admitted) == !omit_trigger);
    assert(!cui_popover_link_trigger(ui, s, s->overlay.id, admitted));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    const cui_semantic *trigger = find_semantic(ui, 1);
    if (trigger) {
        const size_t index = (size_t)(trigger - cui_semantics(ui, NULL));
        assert(cui_semantic_popup_v1(ui, index) == CUI_SEMANTIC_POPUP_DIALOG);
        assert(cui_semantic_expandable_v1(ui, index));
    } else {
        assert(omit_trigger);
    }
}
typedef enum {
    TRIGGER_READY,
    TRIGGER_DISABLED,
    TRIGGER_OMITTED,
    TRIGGER_INERT,
    TRIGGER_CLIPPED,
    TRIGGER_OCCLUDED
} trigger_fixture;
static bool popover_press_scene(cui_context *ui, const cui_theme *theme, trigger_fixture fixture,
                                unsigned consumed) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    if (consume_first)
        assert(cui_consume_event(ui, 0));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    bool clipped = fixture == TRIGGER_CLIPPED;
    cui_begin_box(
        ui, 901,
        (cui_box){.inert = fixture == TRIGGER_INERT, .clip = clipped, .height = clipped ? 2 : 0});
    if (fixture != TRIGGER_OMITTED)
        button(ui, 1, theme, cui_string("Popover trigger"), fixture == TRIGGER_DISABLED);
    bool pressed = cui_popover_take_secondary_press(ui, 1);
    assert(!cui_popover_take_secondary_press(ui, 1));
    cui_end_box(ui);
    button(ui, 2, theme, cui_string("Another control"), false);
    if (fixture == TRIGGER_OCCLUDED) {
        cui_begin_portal(ui, 902, (cui_box){0}, (cui_rect){0, 0, 160, 40}, 120);
        button(ui, 3, theme, cui_string("In front"), false);
        cui_end_box(ui);
    }
    size_t count;
    cui_frame_events(ui, &count);
    assert(count <= 4);
    for (size_t i = 0; i < count; ++i)
        assert(cui_event_consumed(ui, i) == ((consumed & (1u << i)) != 0));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return pressed;
}
static void popover_pointer_event(cui_context *ui, cui_event_type type, cui_pointer_button which,
                                  float x, float y) {
    assert(cui_queue_event(ui, (cui_event){.type = type, .pointer_button = which, .x = x, .y = y}));
}
static void popover_secondary_trigger(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui && !cui_popover_take_secondary_press(ui, 1));
    assert(!popover_press_scene(ui, &theme, TRIGGER_READY, 0));
    cui_rect trigger = cui_bounds(ui, 1);
    float x = trigger.x + trigger.w / 2, y = trigger.y + trigger.h / 2;
    cui_focus(ui, 2);
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
    popover_pointer_event(ui, CUI_EVENT_POINTER_UP, CUI_POINTER_SECONDARY, x, y);
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, 590, 390);
    assert(popover_press_scene(ui, &theme, TRIGGER_READY, 3));
    assert(cui_focused(ui) == 2);

    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MIDDLE, x, y);
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_PRIMARY, x, y);
    popover_pointer_event(ui, CUI_EVENT_POINTER_UP, CUI_POINTER_PRIMARY, x, y);
    assert(!popover_press_scene(ui, &theme, TRIGGER_READY, 0));
    consume_first = true;
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
    assert(!popover_press_scene(ui, &theme, TRIGGER_READY, 1));
    consume_first = false;

    const trigger_fixture rejected[] = {TRIGGER_DISABLED, TRIGGER_OMITTED, TRIGGER_INERT};
    for (size_t i = 0; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
        popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
        assert(!popover_press_scene(ui, &theme, rejected[i], 0));
        assert(!popover_press_scene(ui, &theme, TRIGGER_READY, 0));
    }
    assert(!popover_press_scene(ui, &theme, TRIGGER_OCCLUDED, 0));
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
    assert(!popover_press_scene(ui, &theme, TRIGGER_OCCLUDED, 0));
    assert(!popover_press_scene(ui, &theme, TRIGGER_CLIPPED, 0));
    popover_pointer_event(ui, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY, x, y);
    assert(!popover_press_scene(ui, &theme, TRIGGER_CLIPPED, 0));
    cui_destroy(ui);
}
static void popover_link_and_focus(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_POPOVER);
    assert(!cui_popover_link_trigger(ui, &state, 1, false));
    popover_link_scene(ui, &theme, &state, false, false);
    assert(!find_semantic(ui, 1)->details.expanded && !find_semantic(ui, 1)->details.controls);
    cui_focus(ui, 1);
    key(ui, CUI_KEY_ENTER);
    popover_link_scene(ui, &theme, &state, false, false);
    const cui_semantic *trigger = find_semantic(ui, 1);
    assert(trigger && trigger->details.expanded && trigger->details.controls == 100 &&
           trigger->details.description.length == 15 && find_semantic(ui, 100));
    assert(cui_focused(ui) == 20 && find_semantic(ui, 20)->focused);
    key(ui, CUI_KEY_ESCAPE);
    popover_link_scene(ui, &theme, &state, false, false);
    assert(!state.overlay.open && cui_focused(ui) == 1 && !find_semantic(ui, 100));
    assert(!find_semantic(ui, 1)->details.expanded && !find_semantic(ui, 1)->details.controls);

    key(ui, CUI_KEY_ENTER);
    popover_link_scene(ui, &theme, &state, false, false);
    key(ui, CUI_KEY_ENTER);
    popover_link_scene(ui, &theme, &state, false, false);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_ACCEPTED);
    assert(cui_focused(ui) == 1 && !find_semantic(ui, 20));
    assert(!find_semantic(ui, 1)->details.expanded && !find_semantic(ui, 1)->details.controls);

    cui_surface_open(ui, &state, 1);
    popover_link_scene(ui, &theme, &state, true, false);
    assert(state.overlay.open && !find_semantic(ui, 100) &&
           !find_semantic(ui, 1)->details.controls);
    popover_link_scene(ui, &theme, &state, false, false);
    assert(find_semantic(ui, 1)->details.controls == 100);
    cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
    popover_link_scene(ui, &theme, &state, false, true);
    assert(!state.overlay.open && !cui_focused(ui) && !find_semantic(ui, 1));
    cui_destroy(ui);
}
static void sheet_events(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme themes[4] = {0};
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    for (unsigned theme = 0; theme < 4; ++theme)
        for (unsigned edge = 0; edge < 4; ++edge) {
            cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
            cui_surface_state s;
            cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
            cui_surface_options o = {.viewport = {0, 0, 600, 400},
                                     .width = 300,
                                     .height = 300,
                                     .edge = (cui_sheet_edge)edge};
            scene(ui, &themes[theme], &s, o, false);
            cui_focus(ui, 1);
            cui_surface_open(ui, &s, 1);
            scene(ui, &themes[theme], &s, o, false);
            cui_rect actual = cui_bounds(ui, 100), expected = cui_surface_geometry(s.kind, o);
            assert(actual.x == expected.x && actual.y == expected.y && actual.w == expected.w &&
                   actual.h == expected.h);
            cui_focus(ui, cui_surface_part_id(100, 1));
            key(ui, CUI_KEY_ENTER);
            scene(ui, &themes[theme], &s, o, false);
            assert(!s.overlay.open && cui_focused(ui) == 1 &&
                   cui_surface_take_result(&s) == CUI_SURFACE_CLOSED);
            cui_surface_open(ui, &s, 1);
            scene(ui, &themes[theme], &s, o, false);
            key(ui, CUI_KEY_ESCAPE);
            scene(ui, &themes[theme], &s, o, false);
            assert(!s.overlay.open && cui_focused(ui) == 1 &&
                   cui_surface_take_result(&s) == CUI_SURFACE_CANCELLED);
            cui_destroy(ui);
        }
}
#ifndef CUI_SURFACE_BASE_ONLY
static void alert_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                        cui_surface_options o) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    cui_alert_dialog(ui, theme, s, cui_string("Delete record?"),
                     cui_string("This change cannot be undone."), cui_string("Delete"),
                     cui_string("Keep"), o);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void styled_confirmation(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (unsigned theme = 0; theme < 4; ++theme) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        cui_surface_state s;
        cui_surface_init(&s, 100, CUI_SURFACE_ALERT);
        cui_surface_options o = {
            .viewport = {0, 0, 600, 400}, .width = 380, .height = 240, .decide = decide};
        alert_scene(ui, &themes[theme], &s, o);
        cui_surface_open(ui, &s, 1);
        alert_scene(ui, &themes[theme], &s, o);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        bool alert = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].id == 100) {
                alert = true;
                assert(nodes[i].role == CUI_ROLE_ALERTDIALOG);
            }
        assert(alert && cui_bounds(ui, cui_surface_part_id(100, 2)).w > 0 &&
               cui_bounds(ui, cui_surface_part_id(100, 3)).w > 0);
        cui_rect panel = cui_bounds(ui, 100), content = cui_bounds(ui, cui_surface_part_id(100, 7));
        assert(fabsf(content.y + content.h / 2 - panel.y - panel.h / 2) < .01f);
        o.height = 80;
        alert_scene(ui, &themes[theme], &s, o);
        alert_scene(ui, &themes[theme], &s, o);
        assert(s.body_maximum > 0);
        cui_rect viewport = cui_bounds(ui, cui_surface_part_id(100, 6));
        content = cui_bounds(ui, cui_surface_part_id(100, 7));
        assert(fabsf(content.y - viewport.y) < .01f);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = viewport.x + 10,
                                               .y = viewport.y + 10,
                                               .dy = -100}));
        alert_scene(ui, &themes[theme], &s, o);
        assert(s.body_scroll == s.body_maximum);
        content = cui_bounds(ui, cui_surface_part_id(100, 7));
        assert(fabsf(content.y + content.h - viewport.y - viewport.h) < .01f);
        o.height = 240;
        alert_scene(ui, &themes[theme], &s, o);
        alert_scene(ui, &themes[theme], &s, o);
        assert(s.body_maximum == 0 && s.body_scroll == 0);
        allow_accept = false;
        decisions = 0;
        cui_focus(ui, cui_surface_part_id(100, 2));
        key(ui, CUI_KEY_ENTER);
        alert_scene(ui, &themes[theme], &s, o);
        assert(s.overlay.open && decisions == 1);
        cui_rect cancel = cui_bounds(ui, cui_surface_part_id(100, 3));
        pointer(ui, cancel.x + cancel.w / 2, cancel.y + cancel.h / 2);
        alert_scene(ui, &themes[theme], &s, o);
        assert(!s.overlay.open && decisions == 2 && cui_focused(ui) == 1 &&
               cui_surface_take_result(&s) == CUI_SURFACE_CANCELLED);
        cui_surface_open(ui, &s, 1);
        alert_scene(ui, &themes[theme], &s, o);
        allow_accept = true;
        cui_focus(ui, cui_surface_part_id(100, 2));
        key(ui, CUI_KEY_ENTER);
        alert_scene(ui, &themes[theme], &s, o);
        assert(!s.overlay.open && cui_surface_take_result(&s) == CUI_SURFACE_ACCEPTED);
        cui_destroy(ui);
    }
}
#endif
static void nested_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *parent,
                         cui_surface_state *child) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    cui_surface_options o = {.viewport = {0, 0, 600, 400}, .width = 400, .height = 300};
    if (begin(ui, theme, parent, o)) {
        button(ui, 20, theme, cui_string("Open child"), false);
        o.width = 300;
        o.height = 260;
        o.layer = 104;
        if (begin(ui, theme, child, o)) {
            button(ui, 30, theme, cui_string("Child action"), false);
            end(ui);
        }
        end(ui);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void nested_surfaces(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state parent, child;
    cui_surface_init(&parent, 100, CUI_SURFACE_DIALOG);
    cui_surface_init(&child, 200, CUI_SURFACE_DIALOG);
    nested_scene(ui, &theme, &parent, &child);
    cui_surface_open(ui, &parent, 1);
    nested_scene(ui, &theme, &parent, &child);
    cui_focus(ui, 20);
    cui_surface_open(ui, &child, 20);
    nested_scene(ui, &theme, &parent, &child);
    cui_focus(ui, 30);
    for (unsigned i = 0; i < 9; ++i)
        key(ui, CUI_KEY_TAB);
    nested_scene(ui, &theme, &parent, &child);
    assert(cui_focused(ui) == 30 || cui_focused(ui) == cui_surface_part_id(200, 1));
    key(ui, CUI_KEY_ESCAPE);
    nested_scene(ui, &theme, &parent, &child);
    assert(parent.overlay.open && !child.overlay.open && cui_focused(ui) == 20);
    key(ui, CUI_KEY_ESCAPE);
    nested_scene(ui, &theme, &parent, &child);
    assert(!parent.overlay.open && cui_focused(ui) == 1);
    cui_destroy(ui);
}
static bool nested_popover_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *parent,
                                 cui_surface_state *child) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    bool activated = false;
    const cui_surface_options parent_options = {.viewport = {0, 0, 600, 400},
                                                .anchor = {48, 40, 40, 20},
                                                .side = CUI_POPUP_BELOW,
                                                .width = 180,
                                                .height = 156,
                                                .hide_close = true};
    if (begin(ui, theme, parent, parent_options)) {
        button(ui, 20, theme, cui_string("Open child"), false);
        const cui_surface_options child_options = {.viewport = {0, 0, 600, 400},
                                                   .anchor = {180, 102, 48, 20},
                                                   .side = CUI_POPUP_RIGHT,
                                                   .width = 164,
                                                   .height = 148,
                                                   .hide_close = true,
                                                   .layer = 104};
        if (begin(ui, theme, child, child_options)) {
            activated = button(ui, 30, theme, cui_string("Child action"), false);
            end(ui);
        }
        end(ui);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return activated;
}

static void nested_popover_pointer(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state parent, child;
    cui_surface_init(&parent, 100, CUI_SURFACE_POPOVER);
    cui_surface_init(&child, 200, CUI_SURFACE_POPOVER);
    nested_popover_scene(ui, &theme, &parent, &child);
    cui_surface_open(ui, &parent, 1);
    nested_popover_scene(ui, &theme, &parent, &child);
    cui_surface_open(ui, &child, 20);
    nested_popover_scene(ui, &theme, &parent, &child);

    const cui_rect panel = cui_bounds(ui, 100), action = cui_bounds(ui, 30);
    assert(action.w > 0 && action.h > 0 && action.x >= panel.x + panel.w);
    pointer(ui, action.x + action.w / 2, action.y + action.h / 2);
    assert(nested_popover_scene(ui, &theme, &parent, &child));
    assert(parent.overlay.open && child.overlay.open && cui_focused(ui) == 30);
    assert(cui_surface_take_result(&parent) == CUI_SURFACE_NONE);

    key(ui, CUI_KEY_ESCAPE);
    nested_popover_scene(ui, &theme, &parent, &child);
    assert(parent.overlay.open && !child.overlay.open && cui_focused(ui) == 20);
    assert(cui_surface_take_result(&child) == CUI_SURFACE_CANCELLED);
    pointer(ui, 560, 36);
    nested_popover_scene(ui, &theme, &parent, &child);
    assert(!parent.overlay.open && cui_focused(ui) == 1);
    assert(cui_surface_take_result(&parent) == CUI_SURFACE_CANCELLED);
    cui_destroy(ui);
}

#ifndef CUI_SURFACE_BASE_ONLY
static void queue_sheet_size(cui_context *ui, cui_id handle, double size) {
    const cui_accessibility_set_value_v1 input = {.version = 1, .value = size};
    assert(cui_queue_accessibility_set_value_v1(ui, handle, sizeof(input), &input));
}
#endif

static void resize_sheets(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme themes[4] = {0};
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    for (unsigned theme = 0; theme < 4; ++theme)
        for (unsigned edge = 0; edge < 4; ++edge) {
            cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
            cui_surface_state s;
            cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
            cui_surface_options o = {.viewport = {0, 0, 600, 400},
                                     .width = 300,
                                     .height = 300,
                                     .sheet_minimum = 160,
                                     .sheet_maximum = 360,
                                     .edge = (cui_sheet_edge)edge};
            bool vertical = edge == CUI_SHEET_TOP || edge == CUI_SHEET_BOTTOM;
            float direction = edge == CUI_SHEET_RIGHT || edge == CUI_SHEET_BOTTOM ? -1 : 1;
            scene(ui, &themes[theme], &s, o, false);
            cui_surface_open(ui, &s, 1);
            scene(ui, &themes[theme], &s, o, false);
            cui_id resize = cui_surface_part_id(100, 5);
#ifdef CUI_SURFACE_BASE_ONLY
            assert(!cui_accessibility_action_supported(ui, resize, CUI_ACCESSIBILITY_SET_VALUE));
#endif
            cui_rect handle = cui_bounds(ui, resize);
            assert(handle.w > 0 && handle.h > 0);
            float x = handle.x + handle.w / 2, y = handle.y + handle.h / 2;
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
            scene(ui, &themes[theme], &s, o, false);
            assert(s.resizing && cui_focused(ui) == resize);
            x += vertical ? 0 : direction * 40;
            y += vertical ? direction * 40 : 0;
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
            scene(ui, &themes[theme], &s, o, false);
            cui_rect bounds = cui_bounds(ui, 100);
            assert(s.sheet_size == 340 && (vertical ? bounds.h : bounds.w) == 340);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
            scene(ui, &themes[theme], &s, o, false);
            assert(!s.resizing);
            key(ui, CUI_KEY_HOME);
            scene(ui, &themes[theme], &s, o, false);
            assert(s.sheet_size == 160);
            key(ui, vertical ? CUI_KEY_DOWN : CUI_KEY_RIGHT);
            scene(ui, &themes[theme], &s, o, false);
            assert(s.sheet_size == (direction > 0 ? 170 : 160));
            key(ui, CUI_KEY_END);
            scene(ui, &themes[theme], &s, o, false);
            assert(s.sheet_size == 360);
            size_t count;
            const cui_semantic *nodes = cui_semantics(ui, &count);
            bool found = false;
            for (size_t i = 0; i < count; ++i)
                if (nodes[i].id == resize) {
                    found = true;
                    assert(nodes[i].value == 360 && nodes[i].details.minimum == 160 &&
                           nodes[i].details.maximum == 360 && nodes[i].details.controls == 100);
                }
            assert(found);
            handle = cui_bounds(ui, resize);
            x = handle.x + handle.w / 2;
            y = handle.y + handle.h / 2;
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                   .x = x,
                                                   .y = y,
                                                   .pointer_button = CUI_POINTER_SECONDARY}));
            scene(ui, &themes[theme], &s, o, false);
            assert(!s.resizing && s.sheet_size == 360);
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
            scene(ui, &themes[theme], &s, o, false);
            assert(s.resizing);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
            scene(ui, &themes[theme], &s, o, false);
            assert(!s.resizing && s.sheet_size == 360);
            o.no_sheet_resize = true;
            key(ui, CUI_KEY_HOME);
            scene(ui, &themes[theme], &s, o, false);
            assert(s.sheet_size == 360 && !s.resizing);
            nodes = cui_semantics(ui, &count);
            for (size_t i = 0; i < count; ++i)
                assert(nodes[i].id != resize);
            cui_destroy(ui);
        }
}

static void sheet_resize_capture_loss(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    const cui_theme theme = cui_theme_light();
#endif
    for (unsigned touch = 0; touch < 2; ++touch) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state sheet;
        cui_surface_init(&sheet, 100, CUI_SURFACE_SHEET);
        const cui_surface_options options = {
            .viewport = {0, 0, 600, 400}, .width = 300, .edge = CUI_SHEET_LEFT};
        const cui_id resize = cui_surface_part_id(100, 5);
        cui_surface_open(ui, &sheet, 1);
        scene(ui, &theme, &sheet, options, false);
        const cui_rect handle = cui_bounds(ui, resize);
        const cui_event press = {.type = CUI_EVENT_POINTER_DOWN,
                                 .x = handle.x + handle.w / 2,
                                 .y = handle.y + handle.h / 2,
                                 .pointer_type = touch ? CUI_POINTER_TOUCH : CUI_POINTER_MOUSE,
                                 .pointer_id = touch ? 7 : 0};
        assert(cui_queue_event(ui, press));
        scene(ui, &theme, &sheet, options, false);
        assert(sheet.resizing && cui_focused(ui) == resize);
        cui_event move = press;
        move.type = CUI_EVENT_POINTER_MOVE;
        move.x += 40;
        assert(cui_queue_event(ui, move));
#ifndef CUI_SURFACE_BASE_ONLY
        queue_sheet_size(ui, resize, 150);
#endif
        scene(ui, &theme, &sheet, options, false);
        assert(sheet.resizing && sheet.sheet_size == 340);

        cui_event release = move;
        release.type = CUI_EVENT_POINTER_UP;
        release.x += 25;
        assert(cui_queue_event(ui, release));
        key(ui, CUI_KEY_SPACE);
        consume_first = true;
        scene(ui, &theme, &sheet, options, false);
        consume_first = false;
        assert(cui_pressed(ui, resize)); /* Space can hold the handle's visual pressed state. */
        assert(!sheet.resizing && sheet.sheet_size == 340 && sheet.overlay.open);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE}));
        scene(ui, &theme, &sheet, options, false);
        assert(!cui_pressed(ui, resize));

        move.type = CUI_EVENT_POINTER_DOWN;
        cui_event next_move = move;
        next_move.type = CUI_EVENT_POINTER_MOVE;
        next_move.x -= 30;
        cui_event next_release = next_move;
        next_release.type = CUI_EVENT_POINTER_UP;
        next_release.x -= 10;
        assert(cui_queue_event(ui, move));
        assert(cui_queue_event(ui, next_move));
        assert(cui_queue_event(ui, next_release));
        scene(ui, &theme, &sheet, options, false);
        assert(!sheet.resizing && sheet.sheet_size == 300 && cui_bounds(ui, 100).w == 300);

        assert(cui_queue_event(ui, press));
        scene(ui, &theme, &sheet, options, false);
        assert(sheet.resizing);
        /* Stop submitting the open Sheet for one frame. Core retires capture
         * without a release for the Sheet's reducer to observe. */
        assert(cui_begin_frame(ui, 600, 400, .016f));
        cui_end_frame(ui);
        assert(!cui_pressed(ui, resize));
        scene(ui, &theme, &sheet, options, false);
        assert(!sheet.resizing && sheet.sheet_size == 300 && sheet.overlay.open);
        cui_destroy(ui);
    }
}

static void sheet_resize_unavailable(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    const cui_theme theme = {0};
#else
    const cui_theme theme = cui_theme_light();
#endif
    for (unsigned vertical = 0; vertical < 2; ++vertical) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state sheet;
        cui_surface_init(&sheet, 100, CUI_SURFACE_SHEET);
        const cui_surface_options adjustable = {.viewport = {0, 0, 600, 400},
                                                .width = 240,
                                                .height = 240,
                                                .edge = vertical ? CUI_SHEET_TOP : CUI_SHEET_LEFT,
                                                .sheet_minimum = 120,
                                                .sheet_maximum = 350};
        const cui_id resize = cui_surface_part_id(100, 5);
        cui_surface_open(ui, &sheet, 1);
        scene(ui, &theme, &sheet, adjustable, false);
        const cui_rect handle = cui_bounds(ui, resize);
        const cui_event press = {.type = CUI_EVENT_POINTER_DOWN,
                                 .x = handle.x + handle.w / 2,
                                 .y = handle.y + handle.h / 2,
                                 .pointer_type = vertical ? CUI_POINTER_TOUCH : CUI_POINTER_MOUSE,
                                 .pointer_id = vertical ? 7 : 0};
        assert(cui_queue_event(ui, press));
        scene(ui, &theme, &sheet, adjustable, false);
        assert(sheet.resizing && cui_focused(ui) == resize);
        cui_event move = press;
        move.type = CUI_EVENT_POINTER_MOVE;
        move.x += vertical ? 0 : 40;
        move.y += vertical ? 40 : 0;
        assert(cui_queue_event(ui, move));
        scene(ui, &theme, &sheet, adjustable, false);
        assert(sheet.resizing && sheet.sheet_size == 280);

        /* The new viewport or explicit options collapse the effective range.
         * Core queued these inputs using last frame's adjustable handle. */
        cui_surface_options fixed = adjustable;
        if (vertical)
            fixed.viewport.h = 120;
        else
            fixed.sheet_maximum = fixed.sheet_minimum;
        move.x += vertical ? 0 : 40;
        move.y += vertical ? 40 : 0;
        assert(cui_queue_event(ui, move));
        key(ui, CUI_KEY_HOME);
        scene(ui, &theme, &sheet, fixed, false);
        assert(sheet.overlay.open && !sheet.resizing && sheet.sheet_size == 280);
        cui_rect fixed_bounds = cui_bounds(ui, 100);
        assert((vertical ? fixed_bounds.h : fixed_bounds.w) == 120);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        size_t index = 0;
        while (index < count && nodes[index].id != resize)
            ++index;
        assert(index < count && nodes[index].disabled && nodes[index].value == 120);

        move.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, move));
        scene(ui, &theme, &sheet, adjustable, false);
        assert(!sheet.resizing && sheet.sheet_size == 280);
        const cui_rect restored = cui_bounds(ui, 100);
        assert((vertical ? restored.h : restored.w) == 280);
        cui_event new_press = press;
        new_press.x += vertical ? 0 : 40;
        new_press.y += vertical ? 40 : 0;
        assert(cui_queue_event(ui, new_press));
        scene(ui, &theme, &sheet, adjustable, false);
        assert(sheet.resizing && cui_focused(ui) == resize);
        key(ui, CUI_KEY_END);
        scene(ui, &theme, &sheet, adjustable, false);
        assert(sheet.sheet_size == 350);
        cui_destroy(ui);
    }
}

#ifndef CUI_SURFACE_BASE_ONLY
typedef struct {
    cui_surface_state *sheet;
    float observed[3];
    unsigned count;
    bool accept;
} sheet_size_at_close;

static bool sheet_observe_size_at_close(void *user, cui_surface_result reason) {
    sheet_size_at_close *p = user;
    assert(reason == CUI_SURFACE_CANCELLED || reason == CUI_SURFACE_CLOSED);
    assert(p->count < sizeof(p->observed) / sizeof(p->observed[0]));
    p->observed[p->count++] = p->sheet->sheet_size;
    return p->accept;
}

static void sheet_numeric_resize_order(void) {
    const cui_theme theme = cui_theme_light();
    for (unsigned edge = 0; edge < 4; ++edge) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state sheet;
        cui_surface_init(&sheet, 100, CUI_SURFACE_SHEET);
        sheet_size_at_close probe = {.sheet = &sheet};
        const cui_surface_options options = {.viewport = {0, 0, 600, 400},
                                             .width = 240,
                                             .height = 240,
                                             .edge = (cui_sheet_edge)edge,
                                             .sheet_minimum = 120,
                                             .sheet_maximum = 350,
                                             .decide = sheet_observe_size_at_close,
                                             .decision_user = &probe};
        const bool vertical = edge == CUI_SHEET_TOP || edge == CUI_SHEET_BOTTOM;
        const cui_id handle = cui_surface_part_id(100, 5);
        cui_surface_open(ui, &sheet, 1);
        scene(ui, &theme, &sheet, options, false);
        assert(cui_accessibility_action_supported(ui, handle, CUI_ACCESSIBILITY_SET_VALUE));
        assert(!cui_accessibility_action_supported(ui, handle, CUI_ACCESSIBILITY_INCREMENT));
        assert(cui_queue_accessibility_action(ui, 20, CUI_ACCESSIBILITY_FOCUS));
        queue_sheet_size(ui, handle, 260.5);
        key(ui, CUI_KEY_ESCAPE);
        queue_sheet_size(ui, handle, 1e100);
        scene(ui, &theme, &sheet, options, false);
        assert(probe.count == 1 && probe.observed[0] == 260.5f);
        assert(sheet.overlay.open && sheet.sheet_size == 350 && cui_focused(ui) == 20);
        const cui_rect bounds = cui_bounds(ui, sheet.overlay.id);
        assert((vertical ? bounds.h : bounds.w) == 350);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        size_t index = 0;
        while (index < count && nodes[index].id != handle)
            ++index;
        assert(index < count && nodes[index].role == CUI_ROLE_SLIDER && nodes[index].value == 350);

        queue_sheet_size(ui, handle, 220);
        queue_sheet_size(ui, handle, 350);
        consume_first = true;
        scene(ui, &theme, &sheet, options, false);
        consume_first = false;
        assert(sheet.sheet_size == 350 && cui_focused(ui) == 20);

        probe.accept = true;
        queue_sheet_size(ui, handle, 210);
        key(ui, CUI_KEY_ESCAPE);
        queue_sheet_size(ui, handle, 310);
        scene(ui, &theme, &sheet, options, false);
        assert(probe.count == 2 && probe.observed[1] == 210 && sheet.sheet_size == 210);
        assert(!sheet.overlay.open && cui_surface_take_result(&sheet) == CUI_SURFACE_CANCELLED);

        cui_surface_open(ui, &sheet, 1);
        scene(ui, &theme, &sheet, options, false);
        queue_sheet_size(ui, handle, 300);
        cui_surface_request_close(ui, &sheet, CUI_SURFACE_CLOSED);
        scene(ui, &theme, &sheet, options, false);
        assert(probe.count == 3 && probe.observed[2] == 210 && sheet.sheet_size == 210);
        assert(!sheet.overlay.open && cui_surface_take_result(&sheet) == CUI_SURFACE_CLOSED);
        cui_destroy(ui);
    }
}

static void sheet_numeric_submit(cui_context *ui, cui_surface_state *sheet,
                                 cui_surface_options options) {
    const cui_theme theme = cui_theme_dark();
    if (cui_sheet_begin_composed_v2(
            ui, &theme, sheet, cui_string("Inspector"), (cui_str){0}, options,
            (cui_sheet_composition_v2){.input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1}))
        cui_surface_end(ui);
}

static void sheet_numeric_resize_admission(void) {
    enum { MATCH, REPARENTED, NEW_AXIS, FIXED, INERT, COVERED, ENTERING, OMITTED, SCOPES_FULL };
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_surface_state sheet;
    cui_surface_init(&sheet, 100, CUI_SURFACE_SHEET);
    const cui_id handle = cui_surface_part_id(100, 5);
    cui_surface_options options = {.viewport = {0, 0, 600, 400}, .width = 240, .height = 240};
    cui_surface_open(ui, &sheet, 1);
    for (unsigned stage = MATCH; stage <= SCOPES_FULL; ++stage) {
        assert(cui_begin_frame(ui, 600, 400, .016f));
        assert(cui_begin_focus_scope(ui, 800, true));
        sheet_numeric_submit(ui, &sheet, options);
        cui_end_focus_scope(ui);
        cui_end_frame(ui);
        const cui_id focus = cui_focused(ui);
        queue_sheet_size(ui, handle, 190.5);

        assert(cui_begin_frame(ui, 600, 400, .016f));
        assert(cui_begin_focus_scope(ui, stage == REPARENTED ? 801 : 800, true));
        cui_surface_options current = options;
        if (stage == NEW_AXIS)
            current.edge = CUI_SHEET_TOP;
        if (stage == FIXED)
            current.sheet_maximum = 120;
        if (stage == INERT)
            cui_begin_box(ui, 0, (cui_box){.inert = true});
        if (stage == COVERED) {
            /* A modal sibling was admitted ahead of the inspector this time. */
            assert(cui_begin_focus_scope(ui, 802, true));
            cui_end_focus_scope(ui);
        }
        if (stage == ENTERING)
            current.sheet_animation_seconds = 10;
        if (stage == SCOPES_FULL) {
            for (cui_id id = 1000; id < 1255; ++id) {
                assert(cui_begin_focus_scope(ui, id, false));
                cui_end_focus_scope(ui);
            }
        }
        if (stage != OMITTED)
            sheet_numeric_submit(ui, &sheet, current);
        if (stage == INERT)
            cui_end_box(ui);
        cui_end_focus_scope(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == (stage == SCOPES_FULL ? CUI_ERROR_CAPACITY : CUI_OK));
        assert(sheet.sheet_size == (stage == MATCH ? 190.5f : 200));
        if (stage == MATCH) {
            assert(cui_focused(ui) == focus);
            sheet.sheet_size = 200;
        }
    }
    cui_destroy(ui);
}
#endif
typedef struct {
    cui_context *ui;
    cui_surface_state *surface;
    unsigned calls;
    cui_surface_result reason;
} close_observer;
static void closed(void *user, cui_surface_result reason) {
    close_observer *observer = user;
    assert(!observer->surface->overlay.open && cui_focused(observer->ui) == 1);
    observer->calls++;
    observer->reason = reason;
}
static void sheet_motion(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    for (unsigned edge = 0; edge < 4; edge++) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_surface_state s;
        cui_surface_init(&s, 100, CUI_SURFACE_SHEET);
        close_observer observer = {.ui = ui, .surface = &s};
        cui_surface_options o = {.viewport = {0, 0, 600, 400},
                                 .width = 200,
                                 .height = 160,
                                 .edge = (cui_sheet_edge)edge,
                                 .sheet_animation_seconds = .064f,
                                 .on_close = closed,
                                 .close_user = &observer};
        scene(ui, &theme, &s, o, false);
        cui_surface_open(ui, &s, 1);
        cui_rect hidden = cui_surface_current_geometry(&s, o);
        assert(edge == CUI_SHEET_LEFT    ? hidden.x + hidden.w <= 0
               : edge == CUI_SHEET_RIGHT ? hidden.x >= 600
               : edge == CUI_SHEET_TOP   ? hidden.y + hidden.h <= 0
                                         : hidden.y >= 400);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_progress > 0 && s.sheet_progress < 1);
        float entering = s.sheet_progress;
        for (unsigned frame = 0; frame < 5; frame++) {
            scene(ui, &theme, &s, o, false);
            assert(s.sheet_progress >= entering);
            entering = s.sheet_progress;
        }
        assert(s.sheet_progress == 1 && s.overlay.open);
        cui_rect settled = cui_surface_current_geometry(&s, o);
        cui_rect expected = cui_surface_geometry(CUI_SURFACE_SHEET, o);
        assert(settled.x == expected.x && settled.y == expected.y);
        cui_surface_request_close(ui, &s, CUI_SURFACE_CLOSED);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_closing && s.overlay.open && observer.calls == 0);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_progress > 0 && s.sheet_progress < 1);
        assert(cui_surface_take_result(&s) == CUI_SURFACE_NONE);
        for (unsigned frame = 0; frame < 5; frame++)
            scene(ui, &theme, &s, o, false);
        assert(!s.overlay.open && !s.sheet_closing && observer.calls == 1);
        assert(cui_surface_take_result(&s) == CUI_SURFACE_CLOSED);
        o.reduced_motion = true;
        scene(ui, &theme, &s, o, false);
        cui_surface_open(ui, &s, 1);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_progress == 1 && !s.sheet_motion_enabled);
        cui_surface_request_close(ui, &s, CUI_SURFACE_CANCELLED);
        scene(ui, &theme, &s, o, false);
        assert(!s.overlay.open && observer.calls == 2);
        o.reduced_motion = false;
        scene(ui, &theme, &s, o, false);
        cui_surface_open(ui, &s, 1);
        for (unsigned frame = 0; frame < 6; frame++)
            scene(ui, &theme, &s, o, false);
        cui_surface_request_close(ui, &s, CUI_SURFACE_CLOSED);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_closing);
        scene(ui, &theme, &s, o, false);
        float reversing = s.sheet_progress;
        assert(reversing > 0 && reversing < 1);
        cui_surface_open(ui, &s, 1);
        assert(!s.sheet_closing && s.sheet_progress == reversing);
        for (unsigned frame = 0; frame < 6; frame++)
            scene(ui, &theme, &s, o, false);
        assert(s.overlay.open && s.sheet_progress == 1 && observer.calls == 2);
        cui_surface_request_close(ui, &s, CUI_SURFACE_CLOSED);
        scene(ui, &theme, &s, o, false);
        assert(s.sheet_closing);
        o.reduced_motion = true;
        scene(ui, &theme, &s, o, false);
        assert(!s.overlay.open && observer.calls == 3);
        cui_destroy(ui);
    }
}
static void requested_close(void) {
#ifdef CUI_SURFACE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state s;
    cui_surface_init(&s, 100, CUI_SURFACE_ALERT);
    close_observer observer = {.ui = ui, .surface = &s};
    cui_surface_options o = {.viewport = {0, 0, 600, 400},
                             .width = 300,
                             .height = 260,
                             .decide = decide,
                             .on_close = closed,
                             .close_user = &observer};
    scene(ui, &theme, &s, o, false);
    cui_surface_open(ui, &s, 1);
    scene(ui, &theme, &s, o, false);
    allow_accept = false;
    decisions = 0;
    cui_surface_request_close(ui, &s, CUI_SURFACE_ACCEPTED);
    assert(cui_last_error(ui) == CUI_OK && s.overlay.open && observer.calls == 0);
    scene(ui, &theme, &s, o, false);
    assert(s.overlay.open && observer.calls == 0 && decisions == 1);
    scene(ui, &theme, &s, o, false);
    assert(decisions == 1); /* A rejected request is consumed, not retried every frame. */
    allow_accept = true;
    cui_surface_request_close(ui, &s, CUI_SURFACE_ACCEPTED);
    scene(ui, &theme, &s, o, false);
    assert(!s.overlay.open && observer.calls == 1 && decisions == 2 &&
           observer.reason == CUI_SURFACE_ACCEPTED);
    scene(ui, &theme, &s, o, false);
    assert(observer.calls == 1);
    cui_surface_init(&s, 100, CUI_SURFACE_DIALOG);
    cui_surface_open(ui, &s, 1);
    scene(ui, &theme, &s, o, false);
    cui_focus(ui, 20);
    key(ui, CUI_KEY_ENTER);
    scene(ui, &theme, &s, o, true);
    assert(observer.calls == 2 && observer.reason == CUI_SURFACE_CLOSED);
    cui_destroy(ui);
}
#ifndef CUI_SURFACE_BASE_ONLY
static void footer_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *s,
                         float height) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 400});
    button(ui, 1, theme, cui_string("Open"), false);
    if (cui_surface_begin(
            ui, theme, s, cui_string("Fixed footer"), cui_string("Long body"),
            (cui_surface_options){.viewport = {0, 0, 600, 400}, .width = 360, .height = 300})) {
        cui_begin_box(ui, 40,
                      (cui_box){.width = -1, .height = height, .background = theme->primary});
        cui_end_box(ui);
        cui_surface_footer_begin(ui, theme);
        if (button(ui, 41, theme, cui_string("Save"), false))
            cui_surface_close(ui, s, CUI_SURFACE_ACCEPTED);
        cui_surface_end(ui);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void fixed_footer(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (unsigned i = 0; i < 4; ++i) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        cui_surface_state s;
        cui_surface_init(&s, 100, CUI_SURFACE_DIALOG);
        footer_scene(ui, &themes[i], &s, 1000);
        cui_surface_open(ui, &s, 1);
        footer_scene(ui, &themes[i], &s, 1000);
        footer_scene(ui, &themes[i], &s,
                     1000); /* Measure the body's previous-frame content extent. */
        cui_rect panel = cui_bounds(ui, 100), footer = cui_bounds(ui, 41);
        cui_rect viewport = cui_bounds(ui, cui_surface_part_id(100, 6));
        assert(s.body_maximum > 500);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = viewport.x + viewport.w / 2,
                                               .y = viewport.y + viewport.h / 2,
                                               .dy = -1}));
        footer_scene(ui, &themes[i], &s, 1000);
        assert(s.body_scroll == 48 && cui_bounds(ui, 41).y == footer.y);
        cui_rect content = cui_bounds(ui, cui_surface_part_id(100, 7));
        assert(fabsf(content.y - (viewport.y - 48)) < .01f);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = viewport.x + viewport.w / 2,
                                               .y = viewport.y + viewport.h / 2,
                                               .dy = -100}));
        footer_scene(ui, &themes[i], &s, 1000);
        assert(s.body_scroll == s.body_maximum && cui_bounds(ui, 41).y == footer.y);
        assert(footer.h > 0 && footer.y >= panel.y && footer.y + footer.h <= panel.y + panel.h);
        for (unsigned settle = 0; settle < 4; ++settle)
            footer_scene(ui, &themes[i], &s, 1000);
        assert(!cui_needs_redraw(ui));
        footer_scene(ui, &themes[i], &s, 100);
        assert(cui_needs_redraw(ui)); /* New measured content schedules its correction frame. */
        for (unsigned settle = 0; settle < 4; ++settle)
            footer_scene(ui, &themes[i], &s, 100);
        assert(s.body_maximum == 0 && s.body_scroll == 0 && !cui_needs_redraw(ui));
        pointer(ui, footer.x + footer.w / 2, footer.y + footer.h / 2);
        footer_scene(ui, &themes[i], &s, 1000);
        assert(!s.overlay.open && cui_focused(ui) == 1 && s.result == CUI_SURFACE_ACCEPTED);
        cui_destroy(ui);
    }
}
static void surface_overlay(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_theme theme = cui_theme_light();
    theme.scrollbar = (cui_scrollbar_style){
        .visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 14, .thumb_radius = 4};
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_DIALOG);
    footer_scene(ui, &theme, &state, 1000);
    cui_surface_open(ui, &state, 1);
    for (unsigned i = 0; i < 4; i++)
        footer_scene(ui, &theme, &state, 1000);
    cui_id bar = cui_scrollbar_id(cui_surface_part_id(100, 6), true);
    cui_rect bounds = cui_bounds(ui, bar), footer = cui_bounds(ui, 41);
    assert(bounds.w == 14 && bounds.h > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = bounds.x + bounds.w / 2,
                                           .y = bounds.y + bounds.h - 2}));
    footer_scene(ui, &theme, &state, 1000);
    assert(state.body_scroll > 0 && cui_bounds(ui, 41).y == footer.y);
    assert(cui_bounds(ui, bar).y == bounds.y && cui_bounds(ui, bar).h == bounds.h);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = bounds.x, .y = bounds.y}));
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    footer_scene(ui, &theme, &state, 1000);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        assert(semantics[i].id != bar);
    float previous = state.body_scroll;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.body_viewport.x + 20,
                                           .y = state.body_viewport.y + 20,
                                           .dy = 1}));
    footer_scene(ui, &theme, &state, 1000);
    assert(state.body_scroll < previous && cui_bounds(ui, 41).y == footer.y);
    cui_destroy(ui);
}
static void surface_skin_resources(void) {
    cui_theme theme = cui_theme_light();
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_DIALOG);
    cui_surface_options options = {
        .viewport = {0, 0, 600, 400}, .width = 300, .height = 200, .hide_close = true};
    cui_context *ui = cui_create((cui_config){.max_resources = 1, .resource_bytes = 1});
    cui_surface_open(ui, &state, 0);
    assert(cui_begin_frame(ui, 600, 400, .016f));
    assert(cui_surface_begin(ui, &theme, &state, cui_string("Legacy"), (cui_str){0}, options));
    cui_surface_end(ui);
    assert(cui_resource_get(ui, 999, 1, 1, NULL, NULL)); /* INHERIT allocated nothing. */
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
    ui = cui_create((cui_config){.max_resources = 1, .resource_bytes = 1});
    theme.scrollbar.visibility = CUI_SCROLLBAR_VISIBLE;
    assert(cui_begin_frame(ui, 600, 400, .016f));
    assert(!cui_surface_begin(ui, &theme, &state, cui_string("Bounded"), (cui_str){0}, options));
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY && state.overlay.open);
    cui_clear_error(ui);
    assert(cui_resource_get(ui, 999, 1, 1, NULL, NULL));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);

    ui = cui_create((cui_config){.max_resources = 1, .resource_bytes = 1});
    assert(ui);
    cui_surface_init(&state, 100, CUI_SURFACE_POPOVER);
    cui_popover_control_v1 control = {.trigger = 1, .open = true};
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_popover_control_result_v1 r = cui_popover_begin_controlled_v1(
        ui, &theme, &state, cui_string("Account"), (cui_str){0}, options, (cui_popover_position){0},
        CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER, control);
    assert(r.valid && !r.submitted && r.open && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    cui_end_frame(ui);
    control.open = false;
    assert(cui_begin_frame(ui, 600, 400, .016f));
    r = cui_popover_begin_controlled_v1(ui, &theme, &state, cui_string("Account"), (cui_str){0},
                                        options, (cui_popover_position){0},
                                        CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER, control);
    assert(r.valid && !r.submitted && !r.open && !r.request_count && cui_last_error(ui) == CUI_OK);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void nested_surface_skins(void) {
    cui_context *ui = cui_create((cui_config){.max_resources = 3});
    cui_theme outer = cui_theme_light(), inner = cui_theme_dark();
    outer.scrollbar.visibility = CUI_SCROLLBAR_VISIBLE;
    cui_surface_state parent, child;
    cui_surface_init(&parent, 100, CUI_SURFACE_DIALOG);
    cui_surface_init(&child, 200, CUI_SURFACE_POPOVER);
    cui_surface_open(ui, &parent, 0);
    cui_surface_open(ui, &child, 0);
    for (unsigned policy = 0; policy < 2; policy++) {
        inner.scrollbar.visibility = policy ? CUI_SCROLLBAR_VISIBLE : CUI_SCROLLBAR_INHERIT;
        for (unsigned frame = 0; frame < 3; frame++) {
            assert(cui_begin_frame(ui, 600, 400, .016f));
            assert(cui_surface_begin(ui, &outer, &parent, cui_string("Parent"), (cui_str){0},
                                     (cui_surface_options){.viewport = {0, 0, 600, 400},
                                                           .width = 400,
                                                           .height = 300,
                                                           .hide_close = true}));
            cui_begin_box(ui, 301, (cui_box){.height = 600});
            cui_end_box(ui);
            assert(cui_surface_begin(ui, &inner, &child, cui_string("Child"), (cui_str){0},
                                     (cui_surface_options){.viewport = {0, 0, 600, 400},
                                                           .anchor = {20, 20, 20, 20},
                                                           .width = 200,
                                                           .height = 150,
                                                           .hide_close = true,
                                                           .layer = 120,
                                                           .no_outside_dismiss = true}));
            cui_begin_box(ui, 302, (cui_box){.height = 500});
            cui_end_box(ui);
            cui_surface_footer_begin(ui, &inner);
            cui_text(ui, cui_string("Child footer"), 14, inner.text);
            cui_surface_end(ui);
            cui_surface_footer_begin(ui, &outer);
            cui_text(ui, cui_string("Parent footer"), 14, outer.text);
            cui_surface_end(ui);
            cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
        }
        assert(cui_bounds(ui, cui_scrollbar_id(cui_surface_part_id(100, 6), true)).w > 0);
        if (policy)
            assert(cui_bounds(ui, cui_scrollbar_id(cui_surface_part_id(200, 6), true)).w > 0);
    }
    cui_destroy(ui);
}
#endif
#ifdef CUI_SURFACE_BASE_ONLY
static void base_scroll_scene(cui_context *ui, cui_surface_state *s) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    if (cui_base_surface_begin(ui, s, cui_string("Scroll body"), (cui_str){0},
                               (cui_surface_options){.viewport = {0, 0, 600, 400}})) {
        cui_begin_portal(ui, s->overlay.id, (cui_box){0}, (cui_rect){0, 0, 300, 300}, 101);
        cui_begin_box(
            ui, cui_surface_part_id(100, 6),
            (cui_box){.width = 300, .height = 200, .clip = true, .offset_y = -s->body_scroll});
        cui_base_surface_submit_body(ui, s);
        cui_begin_box(ui, cui_surface_part_id(100, 7), (cui_box){.width = 300});
        cui_begin_box(ui, 50, (cui_box){.width = 300, .height = 800});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_base_surface_end(ui);
    }
    cui_draw_list list = cui_end_frame(ui);
    for (size_t i = 0; i < list.count; ++i)
        assert(list.commands[i].type == CUI_DRAW_CLIP_PUSH ||
               list.commands[i].type == CUI_DRAW_CLIP_POP);
    assert(cui_last_error(ui) == CUI_OK);
}
static void base_scroll_body(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state s;
    cui_surface_init(&s, 100, CUI_SURFACE_DIALOG);
    cui_surface_open(ui, &s, 0);
    base_scroll_scene(ui, &s);
    base_scroll_scene(ui, &s);
    assert(s.body_maximum == 600);
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 150, .y = 100, .dy = -2}));
    base_scroll_scene(ui, &s);
    assert(s.body_scroll == 96 && cui_bounds(ui, 50).y == -96);
    assert(cui_queue_event(
        ui,
        (cui_event){
            .type = CUI_EVENT_SCROLL, .x = 150, .y = 100, .dy = -3.5f, .scroll_precise = true}));
    base_scroll_scene(ui, &s);
    assert(s.body_scroll == 99.5f && cui_bounds(ui, 50).y == -99.5f);
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 150, .y = 100, .dy = 100}));
    base_scroll_scene(ui, &s);
    assert(s.body_scroll == 0);
    cui_destroy(ui);
}
#endif
static void geometry(void) {
    cui_surface_options o = {.viewport = {10, 20, 600, 400}, .width = 200, .height = 150};
    const cui_rect expected[] = {
        {10, 20, 200, 400}, {410, 20, 200, 400}, {10, 20, 600, 150}, {10, 270, 600, 150}};
    for (unsigned edge = 0; edge < 4; ++edge) {
        o.edge = (cui_sheet_edge)edge;
        cui_rect actual = cui_surface_geometry(CUI_SURFACE_SHEET, o);
        assert(!memcmp(&actual, &expected[edge], sizeof actual));
    }
    o.width = o.height = 10000;
    o.margin = 10;
    cui_rect actual = cui_surface_geometry(CUI_SURFACE_DIALOG, o);
    assert(actual.x == 20 && actual.y == 30 && actual.w == 580 && actual.h == 380);
    o.viewport.w = NAN;
    assert(cui_surface_geometry(CUI_SURFACE_DIALOG, o).w == 0);
}
#ifndef CUI_SURFACE_BASE_ONLY
static cui_size wide_measure(void *user, cui_str text, float size) {
    (void)user;
    return (cui_size){(float)text.length * size * .7f, size * 1.25f};
}
static void alert_wrapped_confirmation(void) {
    cui_context *ui =
        cui_create((cui_config){.width = 600, .height = 400, .measure = wide_measure});
    cui_theme theme = cui_theme_light();
    cui_surface_state state;
    cui_surface_init(&state, 777, CUI_SURFACE_ALERT);
    cui_surface_open(ui, &state, 0);
    cui_surface_options options = {
        .viewport = {0, 0, 600, 400}, .width = 420, .height = 220, .decide = decide};
    decisions = 0;
    allow_accept = false;
    for (unsigned frame = 0; frame < 6; ++frame) {
        if (frame == 2 || frame == 5) {
            cui_rect confirm = cui_bounds(ui, cui_surface_part_id(state.overlay.id, 2));
            pointer(ui, confirm.x + confirm.w / 2, confirm.y + confirm.h / 2);
            allow_accept = frame == 5;
        }
        assert(cui_begin_frame(ui, 600, 400, .016f));
        cui_alert_dialog(ui, &theme, &state, cui_string("Delete workspace?"),
                         cui_string(decisions
                                        ? "Deletion was rejected once. Confirm again to proceed."
                                        : "The first confirmation is deliberately rejected."),
                         cui_string("Delete"), cui_string("Keep workspace"), options);
        cui_end_frame(ui);
        if (frame == 4) {
            cui_rect viewport = state.body_viewport, content = state.body_content;
            cui_rect confirm = cui_bounds(ui, cui_surface_part_id(state.overlay.id, 2));
            assert(content.w <= viewport.w + .1f);
            assert(confirm.x >= viewport.x &&
                   confirm.x + confirm.w <= viewport.x + viewport.w + .1f);
            assert(state.overlay.open && decisions == 1);
        }
    }
    assert(!state.overlay.open && decisions == 2);
    cui_destroy(ui);
}
#endif
#ifndef CUI_SURFACE_BASE_ONLY
typedef struct {
    unsigned calls, activations;
} sheet_heading;

static void submit_sheet_header(cui_context *ui, const cui_theme *theme, void *user) {
    sheet_heading *heading = user;
    heading->calls++;
    heading->activations += cui_button(ui, 10, theme, cui_string("Reset"), false);
}

static bool sheet_header_frame(cui_context *ui, cui_surface_state *state, cui_str title,
                               sheet_heading *heading) {
    const cui_theme theme = cui_theme_light();
    const cui_surface_options options = {
        .viewport = {0, 0, 600, 400}, .edge = CUI_SHEET_RIGHT, .width = 280};
    assert(cui_begin_frame(ui, 600, 400, .016f));
    bool show = cui_sheet_begin_composed_v1(
        ui, &theme, state, title, cui_string("Details"), options,
        (cui_sheet_composition_v1){.header = heading ? submit_sheet_header : NULL,
                                   .header_user = heading});
    if (show) {
        cui_button(ui, 20, &theme, cui_string("Body action"), false);
        cui_surface_end(ui);
    }
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return show;
}

static void compose_sheet_header(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_SHEET);
    sheet_heading heading = {0};
    cui_str title = cui_string("Workspace settings");
    cui_id close = cui_surface_part_id(state.overlay.id, 1);
    cui_id title_part = cui_surface_part_id(state.overlay.id, 4);
    assert(!sheet_header_frame(ui, &state, title, &heading) && heading.calls == 0);
    cui_surface_open(ui, &state, 0);
    assert(sheet_header_frame(ui, &state, title, &heading) && heading.calls == 1);
    const cui_semantic *panel = find_semantic(ui, state.overlay.id);
    assert(panel && panel->role == CUI_ROLE_DIALOG && panel->name.length == title.length &&
           !memcmp(panel->name.data, title.data, title.length) && !panel->details.labelled_by &&
           panel->details.description.length == 7);
    assert(!find_semantic(ui, title_part));
    assert(find_semantic(ui, 10)->role == CUI_ROLE_BUTTON &&
           cui_semantic_parent(ui, 10) == state.overlay.id);
    assert(cui_bounds(ui, 10).y < cui_bounds(ui, 20).y);
    assert(cui_bounds(ui, 10).x + cui_bounds(ui, 10).w <= cui_bounds(ui, close).x);
    pointer_on(ui, 10);
    assert(sheet_header_frame(ui, &state, title, &heading) && heading.calls == 2 &&
           heading.activations == 1 && cui_focused(ui) == 10);
    key(ui, CUI_KEY_ENTER);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_ENTER}));
    assert(sheet_header_frame(ui, &state, title, &heading) && heading.calls == 3 &&
           heading.activations == 2 && cui_focused(ui) == 10);
    key(ui, CUI_KEY_TAB);
    assert(sheet_header_frame(ui, &state, title, &heading) && cui_focused(ui) == close);
    key(ui, CUI_KEY_TAB);
    assert(sheet_header_frame(ui, &state, title, &heading) && cui_focused(ui) == 20);
    assert(cui_surface_take_result(&state) == CUI_SURFACE_NONE);
    pointer_on(ui, close);
    assert(!sheet_header_frame(ui, &state, title, &heading) && heading.calls == 5 &&
           cui_surface_take_result(&state) == CUI_SURFACE_CLOSED);
    cui_surface_open(ui, &state, 0);
    assert(!sheet_header_frame(ui, &state, (cui_str){.length = 1}, &heading) &&
           heading.calls == 5 && state.overlay.open);
    assert(sheet_header_frame(ui, &state, (cui_str){0}, &heading));
    panel = find_semantic(ui, state.overlay.id);
    assert(panel && panel->name.length == 5 && !memcmp(panel->name.data, "Sheet", 5));
    assert(sheet_header_frame(ui, &state, title, NULL));
    assert(find_semantic(ui, title_part)->role == CUI_ROLE_LABEL &&
           find_semantic(ui, state.overlay.id)->details.labelled_by == title_part &&
           !find_semantic(ui, 10));
    cui_destroy(ui);
}

static bool same_color(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static cui_size measure_surface_type(void *user, cui_str text, float size, cui_text_style face) {
    (void)user;
    return (cui_size){text.length * size * (face.family == 2 ? .5f : .4f), 20};
}

static void scoped_surface_header(cui_surface_kind kind) {
    const cui_theme theme = cui_theme_light();
    const cui_str title = cui_string("Workspace notification settings");
    const cui_str description = cui_string("Review the channels that can send updates");
    const cui_str action_label = cui_string("Continue");
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .font_size = 20,
                                       .line_height = 31,
                                       .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}};
    const cui_color accent = {31, 54, 79, 255};
    cui_surface_state state;
    cui_surface_init(&state, 100, kind);
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_surface_type});
    assert(ui);
    cui_surface_open(ui, &state, 0);
    const cui_id title_id = cui_surface_part_id(state.overlay.id, 4);
    const cui_id close_id = cui_surface_part_id(state.overlay.id, 1);
    cui_surface_options options = {.viewport = {0, 0, 650, 500},
                                   .anchor = {20, 0, 20, 28},
                                   .height = 440,
                                   .edge = CUI_SHEET_RIGHT,
                                   .side = CUI_POPUP_BELOW,
                                   .no_sheet_resize = true,
                                   .show_alert_close = true};
    const float widths[] = {480, 210, 480};
    for (size_t frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        options.width = widths[frame];
        if (frame == 1)
            cui_focus(ui, close_id);
        assert(cui_begin_frame(ui, 650, 500, .016f));
        cui_begin_box(ui, 900, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, type));
        bool admitted =
            kind == CUI_SURFACE_SHEET
                ? cui_sheet_begin_v1(ui, &theme, &state, title, description, options,
                                     (cui_sheet_style_v1){.fields = CUI_SHEET_STYLE_FOREGROUND_V1,
                                                          .foreground = accent})
                : cui_surface_begin(ui, &theme, &state, title, description, options);
        assert(admitted);
        assert(!cui_button(ui, 20, &theme, action_label, false));
        cui_surface_end(ui);
        cui_end_box(ui);
        const cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect heading = cui_bounds(ui, title_id), close = cui_bounds(ui, close_id);
        const cui_rect panel = cui_bounds(ui, state.overlay.id), action = cui_bounds(ui, 20);
        assert(heading.x >= panel.x && heading.y == close.y && heading.x + heading.w < close.x &&
               close.x + close.w <= panel.x + panel.w);
        if (frame > 0)
            assert(cui_focused(ui) == close_id);
        unsigned heading_lines = 0, description_lines = 0, action_lines = 0;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *cmd = &list.commands[i];
            if (cmd->type != CUI_DRAW_TEXT || cmd->text_style.family != 2)
                continue;
            assert(cmd->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD && cmd->bounds.h == 31);
            if (cmd->text.length == action_label.length &&
                !memcmp(cmd->text.data, action_label.data, action_label.length)) {
                assert(cmd->font_size == type.font_size);
                ++action_lines;
                continue;
            }
            if (cmd->bounds.y < heading.y + heading.h) {
                assert(fabsf(cmd->font_size - 22) < .01f && cmd->bounds.x == heading.x &&
                       cmd->bounds.x + cmd->bounds.w <= close.x - theme.gap + .1f);
                assert(same_color(cmd->color, kind == CUI_SURFACE_SHEET ? accent : theme.text));
                ++heading_lines;
            } else {
                assert(cmd->font_size == 20 && cmd->bounds.x == heading.x &&
                       cmd->bounds.y + 26 <= action.y + .1f);
                assert(same_color(cmd->color, theme.muted));
                ++description_lines;
            }
        }
        assert(action_lines == 1);
        assert(frame == 1 ? heading_lines > 1 && description_lines > 1
                          : heading_lines == 1 && description_lines == 1);
        const cui_semantic *caption = find_semantic(ui, title_id);
        const cui_semantic *owner = find_semantic(ui, state.overlay.id);
        assert(caption && caption->role == CUI_ROLE_LABEL && caption->name.length == title.length);
        assert(owner && owner->details.labelled_by == title_id &&
               owner->details.description.length == description.length);
    }
    cui_destroy(ui);
}

static cui_draw_list sheet_style_scene(cui_context *ui, cui_surface_state *state,
                                       const cui_sheet_style_v1 *style,
                                       bool *background_activated) {
    const cui_theme theme = cui_theme_light();
    const cui_surface_options options = {
        .viewport = {0, 0, 600, 400}, .edge = CUI_SHEET_RIGHT, .width = 300};
    assert(cui_begin_frame(ui, 600, 400, .016f));
    *background_activated = cui_button(ui, 1, &theme, cui_string("Open"), false);
    bool shown = style ? cui_sheet_begin_v1(ui, &theme, state, cui_string("Title"),
                                            cui_string("Description"), options, *style)
                       : cui_surface_begin(ui, &theme, state, cui_string("Title"),
                                           cui_string("Description"), options);
    if (shown) {
        cui_label(ui, &theme, cui_string("Body"));
        cui_begin_box(ui, 123, (cui_box){.width = -1, .height = 13});
        cui_end_box(ui);
        cui_begin_box(ui, 124, (cui_box){.width = -1, .height = 13});
        cui_end_box(ui);
        cui_surface_end(ui);
    }
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void style_sheet(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_surface_state state;
    cui_surface_init(&state, 100, CUI_SURFACE_SHEET);
    cui_surface_open(ui, &state, 1);
    bool background;
    cui_draw_list draw = sheet_style_scene(ui, &state, NULL, &background);
    size_t default_count = draw.count;
    cui_rect default_body = cui_bounds(ui, 123);
    cui_sheet_style_v1 style = {.padding = NAN}; /* Inactive is ignored. */
    draw = sheet_style_scene(ui, &state, &style, &background);
    assert(draw.count == default_count && cui_bounds(ui, 123).x == default_body.x);

    style = (cui_sheet_style_v1){.fields =
                                     CUI_SHEET_STYLE_BACKGROUND_V1 | CUI_SHEET_STYLE_FOREGROUND_V1 |
                                     CUI_SHEET_STYLE_BORDER_V1 | CUI_SHEET_STYLE_BORDER_WIDTH_V1 |
                                     CUI_SHEET_STYLE_RADIUS_V1 | CUI_SHEET_STYLE_PADDING_V1 |
                                     CUI_SHEET_STYLE_GAP_V1 | CUI_SHEET_STYLE_BACKDROP_V1,
                                 .background = {181, 224, 211, 255},
                                 .foreground = {7, 19, 41, 255},
                                 .border = {236, 127, 123, 255},
                                 .backdrop = {21, 31, 61, 99},
                                 .radius = 17,
                                 .border_width = 2,
                                 .gap = 21,
                                 .padding = 25};
    draw = sheet_style_scene(ui, &state, &style, &background);
    assert(!background && state.overlay.open && state.overlay.modal);
    cui_rect first = cui_bounds(ui, 123), second = cui_bounds(ui, 124);
    assert(first.x == 325 && first.w == 250 && second.y - first.y - first.h == 21);
    bool fill = false, border = false, scrim = false;
    unsigned styled_labels = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type == CUI_DRAW_RECT && same_color(cmd->color, style.background))
            fill |= cmd->bounds.x == 300 && cmd->bounds.w == 300 && cmd->radius == 17;
        if (cmd->type == CUI_DRAW_RECT && same_color(cmd->color, style.backdrop))
            scrim |= cmd->bounds.x == 0 && cmd->bounds.w == 600 && cmd->bounds.h == 400;
        if (cmd->type == CUI_DRAW_BORDER && same_color(cmd->color, style.border))
            border |= cmd->bounds.x == 300 && cmd->stroke == 2;
        if (cmd->type == CUI_DRAW_TEXT && same_color(cmd->color, style.foreground))
            styled_labels++;
    }
    assert(fill && scrim && border && styled_labels == 2);
    size_t backdrop_count = draw.count;
    style.backdrop.a = 0;
    draw = sheet_style_scene(ui, &state, &style, &background);
    assert(draw.count + 1 == backdrop_count && state.overlay.open && state.overlay.modal);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 10, .y = 12}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 10, .y = 12}));
    sheet_style_scene(ui, &state, &style, &background);
    assert(!background && !state.overlay.open &&
           cui_surface_take_result(&state) == CUI_SURFACE_CANCELLED);

    cui_surface_open(ui, &state, 1);
    cui_surface_request_close(ui, &state, CUI_SURFACE_CLOSED);
    style.padding = NAN;
    sheet_style_scene(ui, &state, &style, &background);
    assert(state.overlay.open && state.pending_close == CUI_SURFACE_CLOSED);
    style.padding = 0;
    sheet_style_scene(ui, &state, &style, &background);
    assert(!state.overlay.open && cui_surface_take_result(&state) == CUI_SURFACE_CLOSED);
    cui_destroy(ui);
}

static void alert_fits_measured_content(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_theme t = cui_theme_light();
    cui_surface_state state;
    cui_surface_init(&state, 987, CUI_SURFACE_ALERT);
    cui_surface_open(ui, &state, 0);
    cui_surface_options o = {.viewport = {0, 0, 600, 400}, .width = 420, .margin = 16};
    for (unsigned frame = 0; frame < 4; ++frame) {
        assert(cui_begin_frame(ui, 600, 400, .016f));
        cui_alert_dialog(ui, &t, &state, cui_string("Delete?"), cui_string("This can be undone."),
                         cui_string("Delete"), cui_string("Cancel"), o);
        cui_end_frame(ui);
    }
    cui_rect b = cui_bounds(ui, state.overlay.id);
    assert(b.h < 200 && fabsf(b.h - state.body_content.h - 2 * t.padding) < .2f);
    assert(fabsf(b.y + b.h / 2 - 200) < .2f);
    o.height = 250;
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_alert_dialog(ui, &t, &state, cui_string("Delete?"), cui_string("This can be undone."),
                     cui_string("Delete"), cui_string("Cancel"), o);
    cui_end_frame(ui);
    assert(fabsf(cui_bounds(ui, state.overlay.id).h - 250) < .2f);
    cui_destroy(ui);
}
#endif
typedef struct {
    bool accept;
    unsigned requests;
} nested_escape_owner;

static bool nested_escape_decide(void *user, cui_surface_result result) {
    nested_escape_owner *owner = user;
    assert(result == CUI_SURFACE_CANCELLED);
    owner->requests++;
    return owner->accept;
}

static void nested_escape_scene(cui_context *ui, const cui_theme *theme, cui_surface_state *parent,
                                cui_surface_state *child, nested_escape_owner *owner) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    button(ui, 1, theme, cui_string("Open parent"), false);
    const cui_surface_options parent_options = {
        .viewport = {0, 0, 600, 400}, .width = 400, .height = 260, .hide_close = true};
    if (begin(ui, theme, parent, parent_options)) {
        assert(
            cui_begin_focus_scope_v1(ui, 400, (cui_focus_scope_options_v1){.pass_escape = true}));
        button(ui, 2, theme, cui_string("Open child"), false);
        cui_end_focus_scope(ui);
        const cui_surface_options child_options = {.viewport = {0, 0, 600, 400},
                                                   .anchor = cui_bounds(ui, 2),
                                                   .width = 180,
                                                   .height = 120,
                                                   .hide_close = true,
                                                   .no_outside_dismiss = true,
                                                   .layer = 120,
                                                   .decide = nested_escape_decide,
                                                   .decision_user = owner};
        if (begin(ui, theme, child, child_options)) {
            button(ui, 3, theme, cui_string("Child action"), false);
            end(ui);
        }
        end(ui);
    }
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void nested_escape_routing(void) {
    const cui_surface_kind parents[] = {CUI_SURFACE_DIALOG, CUI_SURFACE_SHEET};
    for (size_t i = 0; i < sizeof parents / sizeof *parents; i++) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_theme theme = {0};
#ifndef CUI_SURFACE_BASE_ONLY
        theme = cui_theme_light();
#endif
        nested_escape_owner owner = {0};
        cui_surface_state parent, child;
        cui_surface_init(&parent, 100, parents[i]);
        cui_surface_init(&child, 200, CUI_SURFACE_POPOVER);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        cui_surface_open(ui, &parent, 1);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        cui_focus(ui, 2);
        cui_surface_open(ui, &child, 2);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        assert(child.overlay.open && cui_focused(ui) == 2);
        key(ui, CUI_KEY_ESCAPE);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        assert(parent.overlay.open && child.overlay.open && owner.requests == 1);
        assert(cui_event_target(ui, 0) == 200 && !cui_event_consumed(ui, 0));

        owner.accept = true;
        key(ui, CUI_KEY_ESCAPE);
        key(ui, CUI_KEY_ESCAPE);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        assert(parent.overlay.open && !child.overlay.open && owner.requests == 2);
        assert(cui_event_target(ui, 0) == 200 && cui_event_target(ui, 1) == 200);
        assert(cui_focused(ui) == 2 && cui_surface_take_result(&child) == CUI_SURFACE_CANCELLED);
        key(ui, CUI_KEY_ESCAPE);
        nested_escape_scene(ui, &theme, &parent, &child, &owner);
        assert(!parent.overlay.open && cui_focused(ui) == 1);
        assert(cui_surface_take_result(&parent) == CUI_SURFACE_CANCELLED);
        cui_destroy(ui);
    }
}

int main(void) {
#ifndef CUI_SURFACE_BASE_ONLY
    style_sheet();
    sheet_accessibility_reveal();
    compose_sheet_header();
    scoped_surface_header(CUI_SURFACE_SHEET);
    scoped_surface_header(CUI_SURFACE_DIALOG);
    scoped_surface_header(CUI_SURFACE_ALERT);
    scoped_surface_header(CUI_SURFACE_POPOVER);
    alert_fits_measured_content();
#endif
#ifndef CUI_SURFACE_BASE_ONLY
    alert_wrapped_confirmation();
#endif
    geometry();
    inset_sheets();
    sheet_focus_reveal();
    nonmodal_sheet();
    trapped_sheet();
    dialog_events();
    confirmation_and_popover();
    popover_outside_focus();
#ifndef CUI_SURFACE_BASE_ONLY
    popover_controlled_events();
#endif
    popover_secondary_trigger();
    popover_link_and_focus();
    sheet_events();
    resize_sheets();
    sheet_resize_capture_loss();
    sheet_resize_unavailable();
#ifndef CUI_SURFACE_BASE_ONLY
    sheet_numeric_resize_order();
    sheet_numeric_resize_admission();
#endif
    nested_surfaces();
    nested_popover_pointer();
    nested_escape_routing();
    requested_close();
    sheet_motion();
#ifndef CUI_SURFACE_BASE_ONLY
    styled_confirmation();
    fixed_footer();
    surface_overlay();
    surface_skin_resources();
    nested_surface_skins();
#else
    base_scroll_body();
#endif
    return 0;
}
