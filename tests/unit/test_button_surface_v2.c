/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "cui/cui_button_styles.h"
#include "cui/cui_software.h"
#include <assert.h>
#include <math.h>

enum { WIDTH = 180, HEIGHT = 96, BUTTON = 10 };
typedef struct {
    cui_background *change_on_click;
    unsigned clicks, typed;
} activation_log;

static void click(void *user) {
    activation_log *log = user;
    ++log->clicks;
    if (log->change_on_click)
        log->change_on_click->kind = CUI_BACKGROUND_SOLID;
}
static void typed_click(void *user, const cui_button_click_event *event) {
    activation_log *log = user;
    assert(event->origin == CUI_BUTTON_CLICK_POINTER && log->clicks == log->typed + 1);
    ++log->typed;
}
static cui_background solid(cui_color color) {
    cui_background brush;
    assert(cui_background_make_solid(cui_background_color_from_srgba8(color), &brush));
    return brush;
}
static void style(void *user, const cui_button_style_info *info,
                  const cui_button_surface_paint *paint, cui_button_surface_patch *out) {
    (void)user;
    (void)paint;
    assert(info->phase == CUI_BUTTON_STYLE_INSTANCE);
    out->fields =
        CUI_BUTTON_PAINT_BACKGROUND | CUI_BUTTON_PAINT_RADIUS | CUI_BUTTON_SURFACE_SHADOWS;
    out->value.paint.root.background = (cui_color){80, 80, 80, 255};
    out->value.paint.root.radius = 6;
    out->value.shadow_count = 1;
    assert(cui_box_shadow_from_css(0, 2, 4, 0, (cui_color){0, 0, 0, 100}, CUI_BOX_SHADOW_DROP,
                                   &out->value.shadows[0]));
}

static bool button(cui_context *ui, cui_button_options options,
                   cui_button_surface_v2_options surface, cui_button_surface_status *status) {
    cui_theme theme = cui_theme_light();
    cui_begin_box(ui, 90, (cui_box){.width = WIDTH, .height = HEIGHT, .padding = 16});
    bool clicked =
        cui_button_surface_ex_v2(ui, BUTTON, &theme, (cui_str){0}, options, surface, status);
    cui_end_box(ui);
    return clicked;
}

static cui_draw_list_v2 frame(cui_context *ui, cui_frame_v2_options frame_options,
                              cui_button_options options, cui_button_surface_v2_options surface,
                              cui_button_surface_status *status, bool clicked) {
    assert(!cui_frame_backgrounds_enabled(ui));
    assert(cui_begin_frame_v2(ui, WIDTH, HEIGHT, .016f, &frame_options));
    assert(cui_frame_backgrounds_enabled(ui) == (frame_options.required_features != 0));
    assert(button(ui, options, surface, status) == clicked);
    cui_draw_list_v2 list;
    assert(cui_end_frame_v2(ui, &list));
    assert(!cui_frame_backgrounds_enabled(ui));
    return list;
}

static const cui_background_draw_v2 *fill(const cui_draw_list_v2 *list) {
    const cui_background_draw_v2 *found = NULL;
    for (size_t i = 0; i < list->count; ++i)
        if (list->commands[i].kind == CUI_DRAW_V2_BACKGROUND) {
            assert(!found);
            found = &list->commands[i].payload.background;
        }
    return found;
}
static cui_color sampled_fill(const cui_draw_list_v2 *list) {
    const cui_background_draw_v2 *background = fill(list);
    assert(background && background->brush.kind == CUI_BACKGROUND_SOLID);
    cui_color color;
    assert(cui_background_sample_srgba8(&background->brush, background->bounds,
                                        background->bounds.x, background->bounds.y, &color));
    return color;
}
static void point(cui_context *ui, cui_event_type type) {
    cui_rect b = cui_bounds(ui, BUTTON);
    assert(b.w > 0 && b.h > 0);
    assert(cui_queue_event(ui, (cui_event){.type = type, .x = b.x + 10, .y = b.y + 10}));
}

int main(void) {
    cui_context *ui = cui_create((cui_config){0});
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(ui && renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    cui_frame_v2_options v2 = {.size = sizeof v2,
                               .support = support.draw,
                               .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_background gradient;
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){{1, 0, 0, 1}, 0},
                                      (cui_background_stop){{0, 0, 1, 1}, 1}, &gradient));
    cui_background hover = solid((cui_color){40, 110, 60, 255});
    cui_background pressed = solid((cui_color){120, 45, 40, 255});
    cui_background selected = gradient;
    cui_background disabled = solid((cui_color){0, 0, 0, 0});
    cui_background focused = solid((cui_color){170, 80, 30, 255});
    const cui_button_surface_v2_options surface = {
        .styles.instance = style,
        .focus_mode = CUI_BUTTON_FOCUS_OUTER_RING,
        .backgrounds = {&gradient, &hover, &pressed, &selected, &disabled, &focused}};
    activation_log log = {0};
    cui_button_options options = {.width = 120,
                                  .height = 36,
                                  .prevent_pointer_focus = true,
                                  .accessibility_label = CUI_STR("Save"),
                                  .on_click = click,
                                  .on_click_event = typed_click,
                                  .action_user = &log};
    cui_button_surface_status status;
    cui_draw_list_v2 list = frame(ui, v2, options, surface, &status, false);
    const cui_background_draw_v2 *background = fill(&list);
    assert(background && background->brush.kind == CUI_BACKGROUND_LINEAR);
    assert(background->radii.top_left == 6 && background->opacity == 1);
    assert(list.commands[0].kind == CUI_DRAW_DROP_SHADOW && !status.rejected_phases);
    assert(cui_software_render_v2(renderer, &list, (cui_color){235, 235, 235, 255}, NULL) ==
           CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    unsigned y = (unsigned)(background->bounds.y + 18);
    unsigned x = (unsigned)background->bounds.x;
    assert(pixels[(y * WIDTH + x + 6) * 4] > 230);
    assert(pixels[(y * WIDTH + x + 113) * 4 + 2] > 230);

    point(ui, CUI_EVENT_POINTER_MOVE);
    list = frame(ui, v2, options, surface, &status, false);
    assert(sampled_fill(&list).g == 110);
    point(ui, CUI_EVENT_POINTER_DOWN);
    list = frame(ui, v2, options, surface, &status, false);
    assert(sampled_fill(&list).r == 120);
    point(ui, CUI_EVENT_POINTER_UP);
    options.selected = true;
    log.change_on_click = &selected;
    list = frame(ui, v2, options, surface, &status, true);
    assert(log.clicks == 1 && log.typed == 1 && selected.kind == CUI_BACKGROUND_SOLID);
    assert(fill(&list)->brush.kind == CUI_BACKGROUND_LINEAR); /* Before callback write. */
    options.selected = false;
    options.open = true;
    list = frame(ui, v2, options, surface, &status, false);
    assert(sampled_fill(&list).a == 0); /* Next submission sees the change. */
    options.open = false;

    options.loading = true;
    list = frame(ui, v2, options, surface, &status, false);
    assert(fill(&list)->brush.kind == CUI_BACKGROUND_LINEAR && fill(&list)->opacity == .8f);
    options.disabled = true;
    point(ui, CUI_EVENT_POINTER_DOWN);
    point(ui, CUI_EVENT_POINTER_UP);
    list = frame(ui, v2, options, surface, &status, false);
    assert(sampled_fill(&list).a == 0 && fill(&list)->opacity == 1);
    cui_button_surface_v2_options no_disabled = surface;
    no_disabled.backgrounds.disabled = NULL;
    list = frame(ui, v2, options, no_disabled, &status, false);
    assert(!fill(&list) && log.clicks == 1);
    options.disabled = options.loading = false;
    (void)frame(ui, v2, options, surface, &status, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    list = frame(ui, v2, options, surface, &status, false);
    assert(cui_focused(ui) == BUTTON && sampled_fill(&list).r == 170);
    options.hide_focus_ring = true;
    hover.solid.a = NAN;
    list = frame(ui, v2, options, surface, &status, false);
    assert(status.rejected_phases == (1u << CUI_BUTTON_STYLE_HOVER));
    assert(fill(&list)->brush.kind == CUI_BACKGROUND_LINEAR);

    v2.required_features = 0;
    list = frame(ui, v2, options, surface, &status, false);
    assert(!fill(&list));
    assert(cui_begin_frame(ui, WIDTH, HEIGHT, .016f));
    assert(!cui_frame_backgrounds_enabled(ui));
    assert(!button(ui, options, surface, &status));
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && log.typed == 1);
    cui_software_destroy(renderer);
    cui_destroy(ui);
    return 0;
}
