/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_components.h"
#include "cui/cui_software.h"
#include <assert.h>

enum { CHECK = 11, INDICATOR = 12, WIDTH = 200, HEIGHT = 90 };

typedef struct {
    cui_context *ui;
    cui_frame_v2_options frame;
    cui_theme theme;
    cui_check_state value;
    cui_checkbox_indicator_v2_options indicator;
    cui_checkbox_options options;
    cui_background selected, replacement;
    unsigned rejected, requests;
} checkbox_fixture;

static void accept(void *user, const cui_component_check_request *request) {
    checkbox_fixture *test = user;
    assert(request->current == CUI_CHECK_MIXED && request->requested == CUI_CHECK_CHECKED);
    assert(request->event.target == CHECK);
    assert(request->event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    test->value = request->requested;
    test->selected = test->replacement;
    ++test->requests;
}

static cui_draw_list_v2 submit(checkbox_fixture *test, bool controlled) {
    assert(cui_begin_frame_v2(test->ui, WIDTH, HEIGHT, .016f, &test->frame));
    if (controlled) {
        cui_component_action_result result = cui_checkbox_events_v2(
            test->ui, CHECK, &test->theme, (cui_str){0}, test->value, test->options,
            (cui_component_check_handler){accept, test}, test->indicator, &test->rejected);
        assert(result.valid && result.submitted && result.request_count == 1);
    } else {
        (void)cui_checkbox_ex_v2(test->ui, CHECK, &test->theme, (cui_str){0}, &test->value,
                                 test->options, test->indicator, &test->rejected);
    }
    cui_draw_list_v2 list;
    assert(cui_end_frame_v2(test->ui, &list) && cui_last_error(test->ui) == CUI_OK);
    return list;
}

static const cui_background_draw_v2 *only_fill(cui_draw_list_v2 list) {
    const cui_background_draw_v2 *fill = NULL;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind == CUI_DRAW_V2_BACKGROUND) {
            assert(!fill);
            fill = &command->payload.background;
        }
    }
    return fill;
}

static const cui_background_draw_v2 *expect_solid(cui_draw_list_v2 list, float r, float g, float b,
                                                  float a) {
    const cui_background_draw_v2 *fill = only_fill(list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID);
    const cui_background_color pixel = fill->brush.solid;
    assert(pixel.r == r && pixel.g == g && pixel.b == b && pixel.a == a);
    return fill;
}

static cui_background solid(float r, float g, float b, float a) {
    cui_background brush;
    assert(cui_background_make_solid((cui_background_color){r, g, b, a}, &brush));
    return brush;
}

static void pointer(checkbox_fixture *test, cui_event_type type, bool inside) {
    const cui_rect bounds = cui_bounds(test->ui, CHECK);
    assert(cui_queue_event(test->ui, (cui_event){.type = type,
                                                 .x = inside ? bounds.x + bounds.w / 2 : 190,
                                                 .y = inside ? bounds.y + bounds.h / 2 : 80}));
}

int main(void) {
    cui_software *software = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(software && cui_software_query_v2(software, &support) == CUI_OK);
    checkbox_fixture test = {
        .ui = cui_create((cui_config){0}),
        .theme = cui_theme_light(),
        .frame = {.size = sizeof test.frame,
                  .support = support.draw,
                  .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS},
        .indicator.parts = {INDICATOR},
        .selected = solid(0, 1, 0, 1),
        .replacement = solid(0, 0, 1, 1),
        .options = {.hide_focus_ring = true, .accessibility_label = CUI_STR("Notifications")}};
    assert(test.ui);
    const cui_background red = solid(1, 0, 0, 1), blue = solid(0, 0, 1, 1);
    const cui_background clear = solid(0, 0, 0, 0);
    const cui_background invalid = {.kind = (cui_background_kind)99};
    cui_background hover;
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){{1, 0, 0, 1}, 0},
                                      (cui_background_stop){{0, 0, 1, 1}, 1}, &hover));
    test.indicator.backgrounds = (cui_state_backgrounds){.normal = &red,
                                                         .hovered = &hover,
                                                         .pressed = &blue,
                                                         .selected = &test.selected,
                                                         .disabled = &clear,
                                                         .focused = &invalid};
    cui_draw_list_v2 list = submit(&test, false);
    const cui_background_draw_v2 *fill = expect_solid(list, 1, 0, 0, 1);
    cui_rect bounds = cui_bounds(test.ui, INDICATOR);
    assert(fill->bounds.x == bounds.x && fill->bounds.y == bounds.y && fill->bounds.w == bounds.w &&
           fill->bounds.h == bounds.h);
    assert(test.rejected == (1u << CUI_STATE_BACKGROUND_FOCUSED));

    pointer(&test, CUI_EVENT_POINTER_MOVE, true);
    list = submit(&test, false);
    fill = only_fill(list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR);
    assert(cui_software_render_v2(software, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned char *pixels = cui_software_pixels(software, NULL, NULL);
    const unsigned x = (unsigned)(bounds.x + bounds.w * .75f);
    const unsigned y = (unsigned)(bounds.y + bounds.h * .5f);
    assert(x < WIDTH && y < HEIGHT && pixels[(y * WIDTH + x) * 4 + 2] > 150);
    pointer(&test, CUI_EVENT_POINTER_DOWN, true);
    expect_solid(submit(&test, false), 0, 0, 1, 1);
    pointer(&test, CUI_EVENT_POINTER_UP, true);
    expect_solid(submit(&test, false), 0, 1, 0, 1);
    assert(test.value == CUI_CHECK_CHECKED);

    test.value = CUI_CHECK_MIXED;
    test.indicator.parts = (cui_selection_indicator_parts){0};
    expect_solid(submit(&test, false), 0, 1, 0, 1);
    assert(
        cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                             .accessibility_target = CHECK,
                                             .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
    expect_solid(submit(&test, true), 0, 1, 0, 1);
    size_t count;
    const cui_semantic *nodes = cui_semantics(test.ui, &count);
    assert(count == 1 && nodes[0].role == CUI_ROLE_CHECKBOX &&
           nodes[0].value == (float)CUI_CHECK_MIXED);
    assert(test.value == CUI_CHECK_CHECKED && test.requests == 1);
    expect_solid(submit(&test, false), 0, 0, 1, 1);

    test.indicator.backgrounds.focused = &red;
    test.options.hide_focus_ring = false;
    pointer(&test, CUI_EVENT_POINTER_MOVE, false);
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    expect_solid(submit(&test, false), 1, 0, 0, 1);
    test.options.disabled = true;
    expect_solid(submit(&test, false), 0, 0, 0, 0);
    test.options.disabled = false;
    test.frame.required_features = 0;
    assert(!only_fill(submit(&test, false)) && !test.rejected);
    assert(cui_begin_frame(test.ui, WIDTH, HEIGHT, .016f));
    assert(!cui_checkbox_ex_v2(test.ui, CHECK, &test.theme, (cui_str){0}, &test.value, test.options,
                               test.indicator, &test.rejected));
    assert(cui_end_frame(test.ui).count > 0 && cui_last_error(test.ui) == CUI_OK);
    cui_software_destroy(software);
    cui_destroy(test.ui);
    return 0;
}
