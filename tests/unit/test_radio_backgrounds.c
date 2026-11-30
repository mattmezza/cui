/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_radio_group.h"
#include "cui/cui_software.h"
#include <assert.h>

enum { STANDALONE = 7, STANDALONE_MARK = 8, GROUP = 9, BASIC = 10, PRO = 11, EXPIRED = 12 };
enum { BASIC_MARK = 20, PRO_MARK = 21, EXPIRED_MARK = 22, WIDTH = 200, HEIGHT = 120 };

typedef struct {
    cui_context *ui;
    cui_id selected;
    cui_radio_group_state group;
    cui_radio_group_motion motion;
    cui_background second, replacement;
    unsigned requests, changes;
    bool checked;
} radio_fixture;

static void accept(void *user, cui_id requested) {
    radio_fixture *test = user;
    assert(requested == PRO && test->selected == BASIC);
    test->selected = requested;
    test->second = test->replacement;
    ++test->requests;
}

static void observe(void *user, const cui_selection_change *change) {
    radio_fixture *test = user;
    assert(test->requests == 1 && test->selected == PRO);
    assert(change->previous == BASIC && change->value == PRO && change->item == PRO);
    assert(change->reason == CUI_SELECTION_REASON_NAVIGATION &&
           change->event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    ++test->changes;
}

static void accept_standalone(void *user, const cui_component_boolean_request *request) {
    radio_fixture *test = user;
    assert(!request->current && request->requested && !test->checked);
    assert(request->event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    test->checked = true;
    test->second = test->replacement;
    ++test->requests;
}

static const cui_background_draw_v2 *fill_at(cui_context *ui, const cui_draw_list_v2 *list,
                                             cui_id id) {
    cui_rect box = cui_bounds(ui, id);
    assert(box.w > 0 && box.h > 0);
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command_v2 *command = &list->commands[i];
        if (command->kind != CUI_DRAW_V2_BACKGROUND)
            continue;
        const cui_background_draw_v2 *fill = &command->payload.background;
        if (fill->bounds.x == box.x && fill->bounds.y == box.y && fill->bounds.w == box.w &&
            fill->bounds.h == box.h)
            return fill;
    }
    return NULL;
}

static const cui_semantic *semantic(cui_context *ui, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    assert(false);
    return NULL;
}

int main(void) {
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    cui_frame_v2_options frame = {.size = sizeof frame,
                                  .support = support.draw,
                                  .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    radio_fixture test = {.ui = cui_create((cui_config){0}), .selected = BASIC};
    assert(test.ui);
    const cui_theme theme = cui_theme_light();
    cui_background standard, gradient, transparent;
    assert(cui_background_make_solid((cui_background_color){1, 0, 0, 1}, &standard));
    assert(cui_background_make_solid((cui_background_color){0, 0, 1, 1}, &test.replacement));
    assert(cui_background_make_solid((cui_background_color){0}, &transparent));
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){{1, 0, 0, 1}, 0},
                                      (cui_background_stop){{0, 1, 0, 1}, 1}, &gradient));
    test.second = gradient;
    const cui_background invalid = {.kind = (cui_background_kind)99};
    const cui_radio_group_item items[] = {
        {BASIC, {0}, false}, {PRO, {0}, false}, {EXPIRED, {0}, true}};
    const cui_selection_indicator_parts parts[] = {{BASIC_MARK}, {PRO_MARK}, {EXPIRED_MARK}};
    const cui_state_backgrounds brushes[] = {{.selected = &standard},
                                             {.selected = &test.second, .pressed = &invalid},
                                             {.disabled = &transparent}};
    cui_radio_group_background_workspace workspace;
    const cui_radio_group_backgrounds backgrounds = {brushes, 3, &workspace};
    const cui_radio_group_presentation presentation = {
        .motion = &test.motion, .parts = parts, .part_count = 3};
    const cui_radio_group_options options = {
        .vertical = true, .hide_focus_ring = true, .on_change = accept, .change_user = &test};
    const cui_selection_handler observer = {observe, &test};
    cui_draw_list_v2 list;
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    cui_radio_group_event_result result = cui_radio_group_present_styled_v2(
        test.ui, GROUP, &theme, items, 3, &test.selected, &test.group, options, presentation, NULL,
        0, (cui_radio_group_styles){0}, observer, backgrounds);
    assert(result.legacy.valid && !result.legacy.changed && result.legacy.tab_stop == BASIC);
    assert(cui_end_frame_v2(test.ui, &list));
    assert(fill_at(test.ui, &list, BASIC_MARK)->brush.solid.r == 1);
    assert(!fill_at(test.ui, &list, PRO_MARK));
    assert(fill_at(test.ui, &list, EXPIRED_MARK)->brush.solid.a == 0);
    assert(workspace.rejected_phases[1] == (1u << CUI_STATE_BACKGROUND_PRESSED));

    cui_focus(test.ui, BASIC);
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN}));
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    result = cui_radio_group_present_styled_v2(test.ui, GROUP, &theme, items, 3, &test.selected,
                                               &test.group, options, presentation, NULL, 0,
                                               (cui_radio_group_styles){0}, observer, backgrounds);
    assert(result.legacy.changed && result.legacy.tab_stop == PRO &&
           result.events.change_count == 1);
    assert(test.requests == 1 && test.changes == 1 && cui_focused(test.ui) == PRO);
    assert(cui_end_frame_v2(test.ui, &list));
    assert(!semantic(test.ui, BASIC)->checked && semantic(test.ui, PRO)->checked);
    assert(!fill_at(test.ui, &list, BASIC_MARK));
    const cui_background_draw_v2 *paint = fill_at(test.ui, &list, PRO_MARK);
    assert(paint && paint->brush.kind == CUI_BACKGROUND_LINEAR);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned x = (unsigned)(paint->bounds.x + paint->bounds.w * .73f);
    const unsigned y = (unsigned)(paint->bounds.y + paint->bounds.h * .26f);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    assert(x < WIDTH && y < HEIGHT && pixels[(y * WIDTH + x) * 4 + 1] > 140);
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    result = cui_radio_group_present_styled_v2(test.ui, GROUP, &theme, items, 3, &test.selected,
                                               &test.group, options, presentation, NULL, 0,
                                               (cui_radio_group_styles){0}, observer, backgrounds);
    assert(result.legacy.valid && !result.legacy.changed && cui_end_frame_v2(test.ui, &list));
    assert(fill_at(test.ui, &list, PRO_MARK)->brush.solid.b == 1);

    frame.required_features = 0;
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    result = cui_radio_group_present_styled_v2(test.ui, GROUP, &theme, items, 3, &test.selected,
                                               &test.group, options, presentation, NULL, 0,
                                               (cui_radio_group_styles){0}, observer, backgrounds);
    assert(result.legacy.valid && cui_end_frame_v2(test.ui, &list));
    assert(!fill_at(test.ui, &list, PRO_MARK) && !workspace.rejected_phases[1]);

    cui_radio_presentation single = {.parts = {STANDALONE_MARK}};
    const cui_state_backgrounds single_brushes = {.normal = &test.second, .selected = &standard};
    const cui_component_boolean_handler handler = {accept_standalone, &test};
    frame.required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS;
    test.second = gradient;
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    (void)cui_radio_events_v2(test.ui, STANDALONE, &theme, (cui_str){0}, test.checked,
                              (cui_radio_options){0}, single, (cui_radio_styles){0}, handler,
                              single_brushes, NULL);
    assert(cui_end_frame_v2(test.ui, &list));
    assert(
        cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                             .accessibility_target = STANDALONE,
                                             .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
    assert(cui_begin_frame_v2(test.ui, WIDTH, HEIGHT, .016f, &frame));
    cui_component_action_result action = cui_radio_events_v2(
        test.ui, STANDALONE, &theme, (cui_str){0}, test.checked, (cui_radio_options){0}, single,
        (cui_radio_styles){0}, handler, single_brushes, NULL);
    assert(action.request_count == 1 && test.requests == 2 && test.checked);
    assert(cui_end_frame_v2(test.ui, &list));
    assert(!semantic(test.ui, STANDALONE)->checked);
    assert(fill_at(test.ui, &list, STANDALONE_MARK)->brush.kind == CUI_BACKGROUND_LINEAR);
    cui_software_destroy(renderer);
    cui_destroy(test.ui);
    return 0;
}
