/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_software.h"
#include <assert.h>

#define SWITCH_ID 14
#define TRACK_ID cui_switch_track_id(SWITCH_ID)
#define THUMB_ID cui_switch_thumb_id(SWITCH_ID)

typedef struct {
    cui_context *ui;
    cui_software *renderer;
    cui_frame_v2_options frame;
    cui_theme theme;
    cui_switch_options options;
    cui_switch_backgrounds backgrounds;
    cui_switch_background_status status;
    cui_background normal, replacement;
    bool enabled;
    unsigned requests;
} fixture;

static cui_background solid(cui_color color) {
    cui_background brush;
    assert(cui_background_make_solid(cui_background_color_from_srgba8(color), &brush));
    return brush;
}

static void accept(void *user, const cui_component_boolean_request *request) {
    fixture *test = user;
    assert(!request->current && request->requested);
    assert(request->event.target == SWITCH_ID);
    assert(request->event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(!test->enabled);
    test->enabled = request->requested;
    /* The palette and value used for this submission must already be copied. */
    test->normal = test->replacement;
    ++test->requests;
}

static cui_draw_list_v2 frame(fixture *test, bool controlled) {
    assert(cui_begin_frame_v2(test->ui, 200, 80, .016f, &test->frame));
    if (controlled) {
        cui_component_action_result result = cui_switch_events_v2(
            test->ui, SWITCH_ID, &test->theme, (cui_str){0}, test->enabled, NULL, test->options,
            (cui_component_boolean_handler){accept, test}, test->backgrounds, &test->status);
        assert(result.valid && result.submitted && result.request_count == 1);
    } else {
        assert(!cui_switch_ex_v2(test->ui, SWITCH_ID, &test->theme, (cui_str){0}, &test->enabled,
                                 NULL, test->options, test->backgrounds, &test->status));
    }
    cui_draw_list_v2 list;
    assert(cui_end_frame_v2(test->ui, &list));
    return list;
}

static const cui_background_draw_v2 *brush_at(fixture *test, cui_draw_list_v2 list, cui_id id) {
    cui_rect bounds = cui_bounds(test->ui, id);
    assert(bounds.w > 0 && bounds.h > 0);
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind != CUI_DRAW_V2_BACKGROUND)
            continue;
        const cui_background_draw_v2 *paint = &command->payload.background;
        if (paint->bounds.x == bounds.x && paint->bounds.y == bounds.y &&
            paint->bounds.w == bounds.w && paint->bounds.h == bounds.h)
            return paint;
    }
    return NULL;
}

static void expect(fixture *test, cui_draw_list_v2 list, cui_id id, const cui_background *brush) {
    const cui_background_draw_v2 *paint = brush_at(test, list, id);
    if (!brush) {
        assert(!paint);
        return;
    }
    assert(paint && paint->brush.kind == brush->kind);
    cui_color actual, expected;
    float x = paint->bounds.x + paint->bounds.w * .75f;
    float y = paint->bounds.y + paint->bounds.h * .5f;
    assert(cui_background_sample_srgba8(&paint->brush, paint->bounds, x, y, &actual));
    assert(cui_background_sample_srgba8(brush, paint->bounds, x, y, &expected));
    assert(actual.r == expected.r && actual.g == expected.g && actual.b == expected.b &&
           actual.a == expected.a);
}

static void pointer(fixture *test, cui_event_type type, bool inside) {
    cui_rect track = cui_bounds(test->ui, TRACK_ID);
    assert(cui_queue_event(test->ui, (cui_event){.type = type,
                                                 .x = inside ? track.x + track.w / 2 : 190,
                                                 .y = inside ? track.y + track.h / 2 : 70}));
}

int main(void) {
    fixture test = {
        .ui = cui_create((cui_config){0}),
        .renderer = cui_software_create(200, 80, NULL),
        .theme = cui_theme_light(),
        .options = {.accessibility_label = CUI_STR("Notifications"), .hide_focus_ring = true}};
    assert(test.ui && test.renderer);
    cui_software_v2_info support = {.size = sizeof support};
    assert(cui_software_query_v2(test.renderer, &support) == CUI_OK);
    test.frame = (cui_frame_v2_options){.size = sizeof test.frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_background red = solid((cui_color){255, 20, 12, 255});
    cui_background blue = solid((cui_color){9, 30, 255, 255});
    cui_background green = solid((cui_color){10, 205, 18, 255});
    cui_background transparent = solid((cui_color){0});
    cui_background invalid = {.kind = (cui_background_kind)99};
    test.normal = red;
    test.replacement = green;
    cui_background gradient;
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){blue.solid, 0},
                                      (cui_background_stop){green.solid, 1}, &gradient));
    test.backgrounds = (cui_switch_backgrounds){
        .track = {.normal = &test.normal,
                  .hovered = &gradient,
                  .pressed = &blue,
                  .selected = &green,
                  .focused = &blue},
        .thumb = {.normal = &blue, .hovered = &invalid, .disabled = &transparent}};
    cui_draw_list_v2 list = frame(&test, false);
    expect(&test, list, TRACK_ID, &red);
    expect(&test, list, THUMB_ID, &blue);
    assert(test.status.track_rejected_phases == 0);
    assert(test.status.thumb_rejected_phases == (1u << CUI_STATE_BACKGROUND_HOVERED));

    pointer(&test, CUI_EVENT_POINTER_MOVE, true);
    list = frame(&test, false);
    expect(&test, list, TRACK_ID, &gradient);
    expect(&test, list, THUMB_ID, &blue);
    assert(cui_software_render_v2(test.renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    unsigned width, height;
    const unsigned char *pixels = cui_software_pixels(test.renderer, &width, &height);
    cui_rect track = cui_bounds(test.ui, TRACK_ID);
    unsigned x = (unsigned)(track.x + track.w * .75f), y = (unsigned)(track.y + track.h * .5f);
    assert(x < width && y < height);
    assert(pixels[(y * width + x) * 4 + 1] > 100);

    pointer(&test, CUI_EVENT_POINTER_DOWN, true);
    list = frame(&test, false);
    expect(&test, list, TRACK_ID, &blue);
    pointer(&test, CUI_EVENT_CANCEL, false);
    pointer(&test, CUI_EVENT_POINTER_MOVE, false);
    (void)frame(&test, false);
    assert(
        cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                             .accessibility_target = SWITCH_ID,
                                             .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
    list = frame(&test, true);
    expect(&test, list, TRACK_ID, &red);
    size_t semantic_count;
    const cui_semantic *nodes = cui_semantics(test.ui, &semantic_count);
    assert(semantic_count == 1 && nodes[0].role == CUI_ROLE_SWITCH && !nodes[0].checked);
    assert(test.enabled && test.requests == 1);

    list = frame(&test, false);
    expect(&test, list, TRACK_ID, &green);
    expect(&test, list, THUMB_ID, &blue);
    test.options.hide_focus_ring = false;
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    list = frame(&test, false);
    assert(cui_interaction_state(test.ui, SWITCH_ID).focus_visible);
    expect(&test, list, TRACK_ID, &blue);

    test.options.disabled = true;
    list = frame(&test, false);
    expect(&test, list, TRACK_ID, NULL);
    expect(&test, list, THUMB_ID, &transparent);
    test.options.disabled = false;

    test.frame.required_features = 0;
    list = frame(&test, false);
    expect(&test, list, TRACK_ID, NULL);
    expect(&test, list, THUMB_ID, NULL);
    assert(cui_begin_frame(test.ui, 200, 80, .016f));
    assert(!cui_switch_ex_v2(test.ui, SWITCH_ID, &test.theme, (cui_str){0}, &test.enabled, NULL,
                             test.options, test.backgrounds, &test.status));
    cui_draw_list fallback = cui_end_frame(test.ui);
    assert(cui_last_error(test.ui) == CUI_OK && fallback.count > 0);
    track = cui_bounds(test.ui, TRACK_ID);
    bool theme_track = false;
    for (size_t i = 0; i < fallback.count; ++i) {
        const cui_draw_command *command = &fallback.commands[i];
        if (command->type == CUI_DRAW_RECT && command->bounds.x == track.x &&
            command->bounds.y == track.y && command->bounds.w == track.w &&
            command->bounds.h == track.h) {
            cui_color color = command->color, primary = test.theme.primary;
            theme_track = color.r == primary.r && color.g == primary.g && color.b == primary.b &&
                          color.a == primary.a;
        }
    }
    assert(theme_track);

    cui_software_destroy(test.renderer);
    cui_destroy(test.ui);
    return 0;
}
