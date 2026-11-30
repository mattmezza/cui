/* SPDX-License-Identifier: MIT */
#include "cui/cui_button_styles.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
static unsigned calls;
static unsigned slot_calls, hover_calls;
static cui_button_group_style_workspace *reentry_workspace;
static const cui_theme *reentry_theme;
static unsigned reentry_calls;
static void reentry(cui_context *ui, void *user) {
    (void)user;
    ++reentry_calls;
    assert(!cui_button_group_ex(ui, 500, reentry_theme, NULL, NULL, 0, reentry_workspace,
                                (cui_button_group_style_options){0}, NULL));
}
static void slot(cui_context *ui, void *user) {
    (void)user;
    ++slot_calls;
    cui_text(ui, cui_string("Slot"), 14, (cui_color){255, 255, 255, 255});
}
static void hover(void *user, bool hovered) {
    (void)user;
    (void)hovered;
    ++hover_calls;
}
static void click(void *user) {
    ++*(unsigned *)user;
}
static bool values[3];
static void change(void *user, const cui_button_group_request *r) {
    (void)user;
    ++calls;
    for (size_t i = 0; i < 3; i++)
        values[i] = false;
    for (size_t i = 0; i < r->selected_count; i++)
        values[r->selected_indices[i]] = true;
}
static cui_draw_list scene(cui_context *ui, cui_button_group_style_workspace *w,
                           const cui_theme *theme, cui_button_group_style_options options,
                           cui_button_group_styled_item *items) {
    assert(cui_begin_frame(ui, 8000, 8000, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = 8000, .height = 8000, .padding = 10});
    cui_button_group_result result;
    assert(cui_button_group_ex(ui, 100, theme, items, values, 3, w, options, &result));
    assert(result.valid);
    cui_end_box(ui);
    return cui_end_frame(ui);
}
static const cui_draw_command *border(cui_draw_list d, cui_rect bounds) {
    for (size_t i = 0; i < d.count; i++)
        if (d.commands[i].bounds.x == bounds.x && d.commands[i].bounds.y == bounds.y &&
            d.commands[i].bounds.w == bounds.w && d.commands[i].bounds.h == bounds.h &&
            d.commands[i].type == CUI_DRAW_BORDER)
            return &d.commands[i];
    return NULL;
}
static void pointer(cui_context *ui, cui_id id) {
    cui_rect b = cui_bounds(ui, id);
    float x = b.x + b.w / 2, y = b.y + b.h / 2;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
}
static cui_draw_list focus_scene(cui_context *ui, const cui_theme *theme,
                                 cui_button_group_style_workspace *w,
                                 cui_button_group_styled_item *items, bool vertical,
                                 cui_button_focus_mode mode) {
    bool selected[3] = {true, false, false};
    assert(cui_begin_frame(ui, 320, 220, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = 320, .height = 220, .padding = 16});
    cui_button_group_result result;
    assert(cui_button_group_focus_ex(
        ui, 100, theme, items, selected, 3, w,
        (cui_button_group_style_options){.behavior = {.vertical = vertical},
                                         .override_variant = true,
                                         .variant = CUI_BUTTON_OUTLINE},
        mode, &result));
    assert(result.valid);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void focus_key(cui_context *ui, cui_key key) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = key}));
}

static void focus_paint(cui_button_group_style_workspace *w, bool vertical) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128, .max_commands = 128});
    assert(ui);
    cui_theme theme = cui_theme_light();
    theme.focus = (cui_color){37, 104, 215, 255};
    unsigned clicked = 0;
    cui_button_group_styled_item items[] = {
        {.id = 10, .label = {"One", 3}},
        {.id = 11, .label = {"Two", 3}},
        {.id = 12, .label = {"Three", 5}, .options = {.on_click = click, .action_user = &clicked}},
    };
    focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_LEGACY);
    cui_rect boxes[3];
    for (size_t i = 0; i < 3; ++i)
        boxes[i] = cui_bounds(ui, items[i].id);

    for (size_t i = 0; i < 3; ++i) {
        focus_key(ui, CUI_KEY_TAB);
        cui_draw_list draw = focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_VARIANT);
        assert(cui_focused(ui) == items[i].id);
        const cui_draw_command *edge = border(draw, boxes[i]);
        assert(edge && edge->custom_border_edges && edge->color.r == theme.focus.r &&
               edge->color.b == theme.focus.b);
        assert(edge->border_edges.left == (vertical || i == 0 ? 1 : 0));
        assert(edge->border_edges.top == (!vertical || i == 0 ? 1 : 0));
        assert(edge->border_edges.right == 1 && edge->border_edges.bottom == 1);

        cui_rect ring_bounds = {boxes[i].x - 3, boxes[i].y - 3, boxes[i].w + 6, boxes[i].h + 6};
        assert(!border(draw, ring_bounds));
        draw = focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_OUTER_RING);
        const cui_draw_command *ring = border(draw, ring_bounds);
        assert(ring && ring->stroke == 3 && ring->color.r == theme.focus.r &&
               ring->color.b == theme.focus.b && ring->color.a == 127);
        for (size_t j = 0; j < 3; ++j)
            assert(border(draw, boxes[j])); /* Focus paint leaves all three frames in place. */

        draw = focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_LEGACY);
        edge = border(draw, boxes[i]);
        assert(edge && edge->border_edges.right == 2 && edge->border_edges.bottom == 2);
    }
    focus_key(ui, CUI_KEY_ENTER);
    focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_OUTER_RING);
    assert(clicked == 1);
    items[2].options.hide_focus_ring = true;
    cui_draw_list hidden = focus_scene(ui, &theme, w, items, vertical, CUI_BUTTON_FOCUS_OUTER_RING);
    assert(cui_focused(ui) == items[2].id);
    const cui_draw_command *edge = border(hidden, boxes[2]);
    assert(edge && edge->border_edges.right == 1 && edge->color.b != theme.focus.b);
    assert(!border(hidden,
                   (cui_rect){boxes[2].x - 3, boxes[2].y - 3, boxes[2].w + 6, boxes[2].h + 6}));

    assert(cui_begin_frame(ui, 320, 220, .016f));
    bool selected[3] = {true, false, false};
    cui_button_group_result rejected = {.valid = true};
    assert(!cui_button_group_focus_ex(ui, 100, &theme, items, selected, 3, w,
                                      (cui_button_group_style_options){0},
                                      (cui_button_focus_mode)99, &rejected));
    assert(!rejected.valid && !cui_end_frame(ui).count && clicked == 1 && selected[0]);
    cui_destroy(ui);
}

typedef struct {
    cui_id id;
    unsigned phases;
    bool selected;
} surface_log;
static void surface_layer(void *user, const cui_button_style_info *info,
                          const cui_button_surface_paint *current, cui_button_surface_patch *out) {
    surface_log *log = user;
    unsigned phase = 1u << info->phase;
    assert(info->id == log->id && !(log->phases & phase) && !out->fields);
    log->phases |= phase;
    log->selected = info->selected;
    if (info->phase == CUI_BUTTON_STYLE_INSTANCE) {
        out->fields = CUI_BUTTON_PAINT_RADIUS;
        out->value.paint.root.radius = 9;
    } else if (info->phase == CUI_BUTTON_STYLE_ACTIVE) {
        out->fields = CUI_BUTTON_PAINT_RADIUS;
        out->value.paint.root.radius = NAN;
    } else if (info->phase == CUI_BUTTON_STYLE_FOCUS) {
        assert(current->paint.root.custom_border_edges &&
               current->paint.root.corner_radii.top_left == 9);
        out->fields = CUI_BUTTON_PAINT_CORNERS;
        out->value.paint.root.custom_corners = true;
        out->value.paint.root.corner_radii = (cui_corner_radii){2, 4, 6, 8};
    } else {
        out->fields = CUI_BUTTON_PAINT_BACKGROUND | CUI_BUTTON_SURFACE_SHADOWS;
        out->value.paint.root.background = (cui_color){147, 31, 86, 255};
        out->value.shadow_count = 1;
        assert(cui_box_shadow_from_css(1, 2, 4, 0, (cui_color){50, 0, 40, 100}, CUI_BOX_SHADOW_DROP,
                                       out->value.shadows));
    }
}
static cui_draw_list surface_group_frame(cui_context *ui, cui_button_group_surface_workspace *w,
                                         const cui_button_group_styled_item *items,
                                         const cui_button_surface_styles *styles, bool vertical,
                                         cui_box parent, cui_button_group_result *result) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 320, 240, .016f));
    cui_begin_box(ui, 1, parent);
    assert(cui_button_group_surface_ex(
        ui, 100, &theme, items, values, 3, styles, w,
        (cui_button_group_style_options){.behavior = {.vertical = vertical, .on_change = change},
                                         .override_variant = true,
                                         .variant = CUI_BUTTON_OUTLINE},
        CUI_BUTTON_FOCUS_VARIANT, result));
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && result->valid);
    return draw;
}
static void surface_group(bool vertical) {
    cui_button_group_surface_workspace *w = calloc(1, sizeof *w);
    cui_context *ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256});
    assert(w && ui);
    cui_button_group_styled_item items[] = {{.id = 10, .label = {"Day", 3}},
                                            {.id = 11, .label = {"Week", 4}},
                                            {.id = 12, .label = {"Month", 5}}};
    cui_button_surface_styles styles[3];
    surface_log logs[3] = {{.id = 10}, {.id = 11}, {.id = 12}};
    for (size_t i = 0; i < 3; ++i)
        styles[i] =
            (cui_button_surface_styles){surface_layer, surface_layer, surface_layer, surface_layer,
                                        surface_layer, surface_layer, &logs[i]};
    cui_box parent = {.padding = 16};
    cui_button_group_result result;
    values[0] = true;
    values[1] = values[2] = false;
    w->status[0].rejected_phases = 63;
    surface_group_frame(ui, w, items, NULL, vertical, parent, &result);
    assert(!w->status[0].rejected_phases);
    cui_rect boxes[3];
    for (size_t i = 0; i < 3; ++i)
        boxes[i] = cui_bounds(ui, items[i].id);

    focus_key(ui, CUI_KEY_TAB);
    cui_draw_list draw = surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(cui_focused(ui) == 10 && logs[0].selected && !logs[1].selected);
    unsigned instance = 1u << CUI_BUTTON_STYLE_INSTANCE;
    unsigned chosen = 1u << CUI_BUTTON_STYLE_SELECTED;
    assert(logs[0].phases == (instance | chosen | (1u << CUI_BUTTON_STYLE_FOCUS)));
    assert(logs[1].phases == instance && logs[2].phases == instance);
    const cui_draw_command *first = border(draw, boxes[0]);
    const cui_draw_command *middle = border(draw, boxes[1]);
    const cui_draw_command *last = border(draw, boxes[2]);
    assert(first && middle && last && !w->status[0].rejected_phases);
    assert(first->corner_radii.top_left == 2 && first->corner_radii.bottom_right == 0);
    assert(first->corner_radii.top_right == (vertical ? 4 : 0));
    assert(first->corner_radii.bottom_left == (vertical ? 0 : 6));
    assert(middle->corner_radii.top_left == 0 && middle->corner_radii.bottom_right == 0);
    assert(last->corner_radii.bottom_right == 9 && last->corner_radii.top_left == 0);
    assert(middle->border_edges.left == (vertical ? 1 : 0) &&
           middle->border_edges.top == (vertical ? 0 : 1));
    size_t drop = SIZE_MAX, fill = SIZE_MAX;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *c = &draw.commands[i];
        if (c->type == CUI_DRAW_DROP_SHADOW) {
            assert(drop == SIZE_MAX && c->shadow.caster.x == boxes[0].x &&
                   c->shadow.caster.y == boxes[0].y && c->shadow.radii.top_left == 2 &&
                   c->shadow.radii.bottom_right == 0);
            drop = i;
        }
        if (c->type == CUI_DRAW_RECT && c->color.r == 147 && c->color.g == 31)
            fill = i;
    }
    assert(drop < fill && fill < draw.count);

    cui_event mouse = {.type = CUI_EVENT_POINTER_MOVE,
                       .x = boxes[1].x + boxes[1].w / 2,
                       .y = boxes[1].y + boxes[1].h / 2};
    assert(cui_queue_event(ui, mouse));
    for (size_t i = 0; i < 3; ++i)
        logs[i].phases = 0;
    surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(logs[1].phases == (instance | (1u << CUI_BUTTON_STYLE_HOVER)));
    mouse.type = CUI_EVENT_POINTER_DOWN;
    assert(cui_queue_event(ui, mouse));
    for (size_t i = 0; i < 3; ++i)
        logs[i].phases = 0;
    surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    unsigned active = 1u << CUI_BUTTON_STYLE_ACTIVE;
    assert(logs[1].phases == (instance | active) && w->status[1].rejected_phases == active);

    mouse.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, mouse));
    calls = 0;
    for (size_t i = 0; i < 3; ++i)
        logs[i].phases = 0;
    surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(calls == 1 && result.accepted_activations == 1 && result.callbacks == 1);
    assert(logs[1].selected && logs[1].phases == (instance | chosen) &&
           !w->status[1].rejected_phases && !logs[0].selected);
    for (size_t i = 0; i < 3; ++i) {
        cui_rect bounds = cui_bounds(ui, items[i].id);
        assert(boxes[i].x == bounds.x && boxes[i].y == bounds.y && boxes[i].w == bounds.w &&
               boxes[i].h == bounds.h);
    }

    items[0].options.loading = true;
    items[1].options.disabled = true;
    pointer(ui, 10);
    pointer(ui, 11);
    for (size_t i = 0; i < 3; ++i)
        logs[i].phases = 0;
    surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(!result.accepted_activations && calls == 1 && logs[0].phases == instance);
    assert(logs[1].phases == (instance | chosen | (1u << CUI_BUTTON_STYLE_DISABLED)));
    for (size_t i = 0; i < 3; ++i)
        logs[i].phases = 0;
    parent.layout_only = true;
    draw = surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(!draw.count && !logs[0].phases && !logs[1].phases && !logs[2].phases);
    parent.layout_only = false;
    parent.inert = true;
    draw = surface_group_frame(ui, w, items, styles, vertical, parent, &result);
    assert(draw.count && logs[0].phases == instance && !result.accepted_activations && calls == 1);
    free(w);
    cui_destroy(ui);
}

static cui_draw_list wrap_frame(cui_context *ui, cui_button_group_surface_v2_workspace *workspace,
                                const cui_button_group_styled_item items[3], float width,
                                bool passive) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, width, 240, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = width, .height = 240});
    cui_button_group_result result;
    bool submitted = cui_button_group_wrap_ex(
        ui, 100, &theme, items, values, 3, workspace,
        (cui_button_group_style_options){
            .behavior = {.on_change = change,
                         .activation_policy = CUI_BUTTON_GROUP_ALL_ACTIVATIONS},
            .override_variant = true,
            .variant = CUI_BUTTON_OUTLINE,
            .box = {.padding = 8, .gap = 6, .inert = passive}},
        90, (cui_button_group_surface_v2_options){0}, &result);
    assert(submitted && result.valid);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void wrap_group(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256});
    cui_button_group_surface_v2_workspace *workspace = calloc(1, sizeof *workspace);
    assert(ui && workspace);
    cui_button_group_styled_item items[] = {
        {.id = 10, .label = {"Day", 3}},
        {.id = 11, .label = {"Week", 4}, .options = {.width = 70}},
        {.id = 12, .label = {"Month", 5}, .options = {.content = slot}},
    };
    values[0] = true;
    values[1] = values[2] = false;
    calls = slot_calls = 0;
    cui_draw_list draw = wrap_frame(ui, workspace, items, 176, false);
    cui_rect day = cui_bounds(ui, 10), week = cui_bounds(ui, 11), month = cui_bounds(ui, 12);
    assert(day.w == 90 && week.w == 70 && month.w == 90);
    assert(day.y == week.y && week.x == day.x + day.w);
    assert(month.x == day.x && month.y == day.y + day.h + 6);
    const cui_draw_command *first = border(draw, day), *second = border(draw, week),
                           *single = border(draw, month);
    assert(first && first->corner_radii.top_left > 0 && !first->corner_radii.top_right);
    assert(second && !second->corner_radii.top_left && second->corner_radii.top_right > 0);
    assert(single && single->border_edges.left > 0 && single->border_edges.right > 0 &&
           single->corner_radii.top_left > 0 && single->corner_radii.top_right > 0 &&
           single->corner_radii.bottom_left > 0 && single->corner_radii.bottom_right > 0);
    assert(calls == 0 && slot_calls == 1);
    assert(cui_semantic_parent(ui, 10) == 100 && cui_semantic_parent(ui, 12) == 100);
    cui_focus(ui, 11);
    focus_key(ui, CUI_KEY_TAB);
    wrap_frame(ui, workspace, items, 176, false);
    assert(cui_focused(ui) == 12 && calls == 0 && slot_calls == 2);
    pointer(ui, 12);
    wrap_frame(ui, workspace, items, 320, false);
    assert(calls == 1 && slot_calls == 3 && values[2]);
    assert(cui_focused(ui) == 12 && cui_bounds(ui, 12).y == cui_bounds(ui, 10).y);
    focus_key(ui, CUI_KEY_ENTER);
    wrap_frame(ui, workspace, items, 80, false);
    assert(calls == 2 && slot_calls == 4 && values[2] && cui_focused(ui) == 12);
    assert(cui_bounds(ui, 10).w == 64 && cui_bounds(ui, 11).y > cui_bounds(ui, 10).y &&
           cui_bounds(ui, 12).y > cui_bounds(ui, 11).y);
    wrap_frame(ui, workspace, items, 80, true);
    assert(calls == 2 && slot_calls == 5);
    size_t semantics = 0;
    (void)cui_semantics(ui, &semantics);
    assert(semantics == 0);
    free(workspace);
    cui_destroy(ui);
}

int main(void) {
    cui_button_group_style_workspace *w = calloc(1, sizeof *w);
    assert(w);
    focus_paint(w, false);
    focus_paint(w, true);
    surface_group(false);
    surface_group(true);
    wrap_group();
    cui_button_group_styled_item items[3] = {{.id = 10, .label = {"One", 3}},
                                             {.id = 11, .label = {"Two", 3}},
                                             {.id = 12, .label = {"Three", 5}}};
    for (unsigned size = 0; size < 18; size++)
        for (unsigned compact = 0; compact < 2; compact++)
            for (unsigned vertical = 0; vertical < 2; vertical++)
                for (unsigned variant = 0; variant <= CUI_BUTTON_CUSTOM; variant++) {
                    values[0] = values[2] = true;
                    values[1] = false;
                    /* Three children need bounded fixture capacity, not default application arenas.
                     */
                    cui_context *ui = cui_create((cui_config){
                        .max_elements = 128, .max_commands = 512, .frame_bytes = 16384});
                    assert(ui);
                    cui_theme theme = cui_theme_light();
                    if (compact)
                        theme.font_size = 14;
                    cui_button_group_style_options o = {
                        .behavior = {.vertical = vertical},
                        .override_size = true,
                        .size = (cui_control_size)(size < 4 ? size : 0),
                        .override_variant = true,
                        .variant = (cui_button_variant)variant,
                        .design_size = size < 4 ? CUI_DESIGN_INHERIT : (cui_design_size)(size - 3)};
                    cui_draw_list d = scene(ui, w, &theme, o, items);
                    cui_rect boxes[3];
                    for (size_t i = 0; i < 3; i++) {
                        boxes[i] = cui_bounds(ui, 10 + i);
                        assert(boxes[i].w > 0 && boxes[i].h > 0);
                    }
                    for (size_t i = 1; i < 3; i++) {
                        assert(fabsf((vertical ? boxes[i].y : boxes[i].x) -
                                     (vertical ? boxes[i - 1].y + boxes[i - 1].h
                                               : boxes[i - 1].x + boxes[i - 1].w)) < .01f);
                    }
                    if (variant != CUI_BUTTON_GHOST && variant != CUI_BUTTON_LINK &&
                        variant != CUI_BUTTON_TEXT) {
                        for (size_t i = 0; i < 3; i++) {
                            const cui_draw_command *b = border(d, boxes[i]);
                            assert(b && b->custom_corners && b->custom_border_edges);
                            assert(b->border_edges.left == (vertical || i == 0 ? 1 : 0));
                            assert(b->border_edges.top == (!vertical || i == 0 ? 1 : 0));
                            assert(b->border_edges.right == 1 && b->border_edges.bottom == 1);
                            assert((b->corner_radii.top_left > 0) == (i == 0));
                            assert((b->corner_radii.bottom_right > 0) == (i == 2));
                            assert((b->corner_radii.top_right > 0) == (vertical ? i == 0 : i == 2));
                            assert((b->corner_radii.bottom_left > 0) ==
                                   (vertical ? i == 2 : i == 0));
                        }
                    }
                    for (size_t i = 0; i < d.count; i++)
                        if (d.commands[i].type == CUI_DRAW_TEXT) {
                            cui_rect b = d.commands[i].bounds;
                            bool contained = false;
                            for (size_t j = 0; j < 3; j++)
                                contained |= b.x >= boxes[j].x - .01f && b.y >= boxes[j].y - .01f &&
                                             b.x + b.w <= boxes[j].x + boxes[j].w + .01f &&
                                             b.y + b.h <= boxes[j].y + boxes[j].h + .01f;
                            assert(contained);
                        }
                    assert(cui_last_error(ui) == CUI_OK);
                    cui_destroy(ui);
                }
    cui_context *ui =
        cui_create((cui_config){.max_elements = 128, .max_commands = 512, .frame_bytes = 16384});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_button_group_style_options o = {.behavior = {.on_change = change}};
    values[0] = values[2] = false;
    values[1] = true;
    items[0].options = (cui_button_options){.size = CUI_CONTROL_XSMALL,
                                            .icon = {"check", 5},
                                            .custom_cursor = true,
                                            .cursor = CUI_CURSOR_CROSSHAIR};
    items[1].options = (cui_button_options){.size = CUI_CONTROL_LARGE, .loading = true};
    items[2].options = (cui_button_options){.disabled = true};
    scene(ui, w, &theme, o, items);
    scene(ui, w, &theme, o, items);
    assert(cui_bounds(ui, 10).h < cui_bounds(ui, 11).h);
    calls = 0;
    pointer(ui, 11);
    pointer(ui, 12);
    scene(ui, w, &theme, o, items);
    assert(!calls);
    pointer(ui, 10);
    pointer(ui, 10);
    cui_draw_list selected_draw = scene(ui, w, &theme, o, items);
    assert(calls == 2 && values[0]);
    cui_rect first_bounds = cui_bounds(ui, 10);
    bool active_paint = false;
    for (size_t i = 0; i < selected_draw.count; i++) {
        const cui_draw_command *c = &selected_draw.commands[i];
        if (c->type == CUI_DRAW_RECT && c->bounds.x == first_bounds.x &&
            c->bounds.y == first_bounds.y)
            active_paint |= c->color.r == theme.buttons[CUI_THEME_BUTTON_PRIMARY].active.r &&
                            c->color.g == theme.buttons[CUI_THEME_BUTTON_PRIMARY].active.g &&
                            c->color.b == theme.buttons[CUI_THEME_BUTTON_PRIMARY].active.b;
    }
    assert(active_paint); /* Already-registered first sibling paints final accepted model. */
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_CROSSHAIR);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == 10)
            assert(sem[i].checked && sem[i].value == 1);
    /* Standalone Button callback multiplicity retains its any-activation bool. */
    assert(cui_begin_frame(ui, 300, 100, 0));
    cui_button_ex(ui, 50, &theme, cui_string("Standalone"),
                  (cui_button_options){.on_click = click, .action_user = &calls});
    cui_end_frame(ui);
    calls = 0;
    pointer(ui, 50);
    pointer(ui, 50);
    assert(cui_begin_frame(ui, 300, 100, 0));
    assert(cui_button_ex(ui, 50, &theme, cui_string("Standalone"),
                         (cui_button_options){.on_click = click, .action_user = &calls}));
    assert(calls == 2);
    cui_end_frame(ui);
    cui_destroy(ui);
    /* Styled passive layout/paint participates without semantics or lifecycle callbacks. */
    ui = cui_create((cui_config){.max_elements = 128, .max_commands = 512, .frame_bytes = 16384});
    assert(ui);
    cui_button_state states[3] = {{0}};
    for (size_t i = 0; i < 3; i++)
        items[i].options = (cui_button_options){.state = &states[i],
                                                .on_hover = hover,
                                                .on_click = click,
                                                .action_user = &calls,
                                                .rounding = CUI_BUTTON_ROUNDED_CUSTOM,
                                                .radius = 0};
    items[2].options.leading_content = slot;
    items[2].options.children = slot;
    o = (cui_button_group_style_options){.behavior = {.on_change = change}};
    scene(ui, w, &theme, o, items);
    cui_rect expected[3];
    for (size_t i = 0; i < 3; i++)
        expected[i] = cui_bounds(ui, 10 + i);
    for (unsigned ancestor = 0; ancestor < 2; ancestor++)
        for (unsigned layout = 0; layout < 2; layout++) {
            for (size_t i = 0; i < 3; i++)
                states[i] = (cui_button_state){0};
            calls = hover_calls = slot_calls = 0;
            bool before[3] = {values[0], values[1], values[2]};
            assert(cui_begin_frame(ui, 8000, 8000, 0));
            cui_begin_box(ui, 1,
                          (cui_box){.width = 8000,
                                    .height = 8000,
                                    .padding = 10,
                                    .inert = ancestor && !layout,
                                    .layout_only = ancestor && layout});
            assert(cui_frame_is_submitting(ui));
            o.box = (cui_box){.inert = !ancestor && !layout, .layout_only = !ancestor && layout};
            cui_button_group_result r;
            assert(cui_button_group_ex(ui, 100, &theme, items, values, 3, w, o, &r));
            assert(r.valid && !r.callbacks && !r.accepted_activations);
            cui_end_box(ui);
            cui_draw_list passive_draw = cui_end_frame(ui);
            size_t semantic_count;
            cui_semantics(ui, &semantic_count);
            assert(!semantic_count);
            assert(!calls && !hover_calls && slot_calls == 2);
            for (size_t i = 0; i < 3; i++) {
                cui_rect b = cui_bounds(ui, 10 + i);
                assert(b.w == expected[i].w && b.h == expected[i].h);
                assert(!states[i].initialized && values[i] == before[i]);
            }
            assert(layout ? !passive_draw.count : passive_draw.count > 0);
        }
    o.box = (cui_box){0};
    scene(ui, w, &theme, o, items);
    for (size_t i = 0; i < 3; i++)
        assert(states[i].initialized);
    pointer(ui, 10);
    calls = 0;
    scene(ui, w, &theme, o, items);
    assert(calls == 1);
    /* Custom paint callbacks cannot overwrite an in-progress descriptor snapshot. */
    reentry_workspace = w;
    reentry_theme = &theme;
    items[0].options.children = reentry;
    items[0].options.children_user = NULL;
    scene(ui, w, &theme, o, items);
    assert(reentry_calls == 1 && !w->composing);
    items[0].options.children = NULL;
    /* One child retains explicit zero rounding instead of inheriting group corners. */
    assert(cui_begin_frame(ui, 300, 100, 0));
    cui_button_group_result single;
    assert(cui_button_group_ex(ui, 100, &theme, items, values, 1, w, o, &single));
    cui_draw_list single_draw = cui_end_frame(ui);
    const cui_draw_command *single_border = border(single_draw, cui_bounds(ui, 10));
    assert(single_border && single_border->radius == 0 &&
           single_border->corner_radii.top_left == 0 &&
           single_border->corner_radii.top_right == 0 &&
           single_border->corner_radii.bottom_left == 0 &&
           single_border->corner_radii.bottom_right == 0);
    cui_destroy(ui);
    free(w);
}
