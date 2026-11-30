/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_software.h"
#include <assert.h>

#define CUI_BRIDGE_BUILD 1
#define CUI_BRIDGE_WITH_SDL 1
#include "../../src/bridge/cui_bridge.c"

static cui_draw_list rendered;

static bool capture_draw(cui_software *renderer, const cui_draw_list *draw, cui_color clear) {
    (void)renderer;
    (void)clear;
    rendered = *draw;
    return true;
}

#define CUI_BRIDGE_TEST_RENDER capture_draw
#include "../fixtures/bridge_step_software.h"

static cui_bridge_node create_node(cui_bridge_app *app, cui_bridge_node parent,
                                   cui_bridge_kind kind, const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_app *create(cui_bridge_node *root) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 600,
                                        .height = 480,
                                        .max_nodes = 12};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    *root = create_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    return app;
}

static cui_bridge_node create_plot(cui_bridge_app *app, cui_bridge_node parent) {
    cui_bridge_node plot = create_node(app, parent, CUI_BRIDGE_PLOT, "Samples");
    assert(cui_bridge_set_visual_size(app, plot, 200, 100) == CUI_BRIDGE_OK);
    return plot;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(app->event_count == 0);
}

static cui_bridge_plot_viewport_v1 configuration(void) {
    return (cui_bridge_plot_viewport_v1){.struct_size = sizeof(cui_bridge_plot_viewport_v1),
                                         .schema_version = 1,
                                         .x = {CUI_PLOT_LINEAR, 0, 100, false},
                                         .y = {CUI_PLOT_LINEAR, 0, 50, true},
                                         .navigation = cui_plot_viewport_defaults()};
}

static bool near(double a, double b) {
    return fabs(a - b) < .001;
}

static cui_bridge_plot_scales_v1 scales(cui_bridge_app *app, cui_bridge_node plot) {
    cui_bridge_plot_scales_v1 result;
    assert(cui_bridge_plot_get_scales_v1(app, plot, &result) == CUI_BRIDGE_OK);
    return result;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node plot) {
    cui_bridge_rect result;
    assert(cui_bridge_node_bounds(app, plot, &result) == CUI_BRIDGE_OK);
    return result;
}

static bool has_dot(cui_bridge_rect area, double x, double y) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 6 && cmd->bounds.h == 6 &&
            near(cmd->bounds.x + 3 - area.x, x) && near(cmd->bounds.y + 3 - area.y, y))
            return true;
    }
    return false;
}

static const cui_semantic *plot_semantic(cui_bridge_app *app, cui_bridge_node plot) {
    cui_id id = bridge_node(app, plot)->id;
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}

static void test_projection_and_owner_actions(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node plot = create_plot(app, root);
    cui_bridge_plot_scales_v1 unused;
    assert(cui_bridge_plot_get_scales_v1(app, plot, &unused) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_point samples[] = {{25, 10}, {160, 30}, {0, 15}};
    assert(cui_bridge_plot_set_points(app, plot, samples, 3) == CUI_BRIDGE_OK);
    step(app);
    assert(has_dot(bounds(app, plot), 25, 10));
    assert(has_dot(bounds(app, plot), 160, 30));

    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.x_limit = (cui_plot_viewport_limit){.min_span = 20};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    samples[0].x = -9;
    config.x.maximum = 999;
    step(app);
    cui_bridge_rect area = bounds(app, plot);
    const cui_semantic *sem = plot_semantic(app, plot);
    assert(sem && sem->role == CUI_ROLE_IMAGE && sem->details.gesture_pan &&
           sem->details.gesture_zoom && sem->details.no_focus);
    assert(sem->name.length == 7 && !memcmp(sem->name.data, "Samples", 7));
    assert(has_dot(area, 50, 80) && !has_dot(area, 160, 30));
    cui_bridge_plot_point copied;
    assert(cui_bridge_plot_get_point(app, plot, 0, &copied) == CUI_BRIDGE_OK && copied.x == 25);
    cui_bridge_plot_scales_v1 current = scales(app, plot);
    assert(current.x.domain_max == 100 && current.x.range_end == 200);
    assert(current.y.range_start == 100 && current.y.range_end == 0);

    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 10, (cui_plot_point){.25, .5}) ==
           CUI_BRIDGE_OK);
    current = scales(app, plot);
    assert(near(current.x.domain_max - current.x.domain_min, 20));
    double value;
    assert(cui_plot_inverse(&current.x, 50, &value) == CUI_PLOT_OK && near(value, 25));
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 2, (cui_plot_point){1.01, .5}) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    config.schema_version = 2;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    config.schema_version = 1;
    config.navigation.x_limit = (cui_plot_viewport_limit){.min_span = 20, .max_span = 10};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(scales(app, plot).x.domain_min == current.x.domain_min);
    assert(cui_bridge_plot_set_points(app, plot, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(scales(app, plot).x.domain_min == current.x.domain_min);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    assert(scales(app, plot).x.domain_max == 100);

    config = configuration();
    config.x = (cui_bridge_plot_axis_v1){CUI_PLOT_LOG10, 1, 1000, false};
    const cui_bridge_plot_point log_samples[] = {{0, 15}, {10, 25}};
    assert(cui_bridge_plot_set_points(app, plot, log_samples, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    step(app);
    assert(has_dot(bounds(app, plot), 200.0 / 3, 50));
    assert(!has_dot(bounds(app, plot), 0, 70));

    assert(cui_bridge_plot_configure_viewport_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(has_dot(bounds(app, plot), 10, 25));
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(app, plot) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void scroll(cui_bridge_app *app, cui_bridge_rect area, uint32_t mods) {
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = area.x + 50,
                                                .y = area.y + 50,
                                                .dy = 100,
                                                .scroll_precise = true,
                                                .modifiers = mods}));
    step(app);
}

static void pointer(cui_bridge_app *app, cui_bridge_rect area, cui_event_type type, float x,
                    uintptr_t contact) {
    assert(cui_queue_event(
        app->ui, (cui_event){.type = type,
                             .x = area.x + x,
                             .y = area.y + 50,
                             .modifiers = contact ? 0 : CUI_MOD_SHIFT,
                             .pointer_type = contact ? CUI_POINTER_TOUCH : CUI_POINTER_MOUSE,
                             .pointer_id = contact}));
    step(app);
}

static void test_input_and_retirement(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node plot = create_plot(app, root);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = bounds(app, plot);
    scroll(app, area, 0);
    assert(!cui_event_consumed(app->ui, 0) && scales(app, plot).x.domain_min == 0);

    assert(cui_bridge_set_visual_size(app, plot, 400, 100) == CUI_BRIDGE_OK);
    scroll(app, area, CUI_MOD_CTRL);
    cui_plot_scale current = scales(app, plot).x;
    double anchor;
    assert(cui_event_consumed(app->ui, 0) && current.range_end == 400);
    assert(cui_plot_inverse(&current, 100, &anchor) == CUI_PLOT_OK && near(anchor, 25));
    assert(near(current.domain_max - current.domain_min, 100 / exp(.2)));
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    step(app);
    area = bounds(app, plot);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 0);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 450, 0);
    assert(near(scales(app, plot).x.domain_min, -100));

    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 80, 0);
    assert(near(scales(app, plot).x.domain_min, -100));
    pointer(app, area, CUI_EVENT_POINTER_UP, 80, 0);

    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    step(app);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 40, 1);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 140, 2);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 240, 2);
    current = scales(app, plot).x;
    assert(near(current.domain_max - current.domain_min, 50));
    pointer(app, area, CUI_EVENT_CANCEL, 40, 1);
    pointer(app, area, CUI_EVENT_CANCEL, 240, 2);

    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_OK);
    scroll(app, area, CUI_MOD_CTRL);
    assert(!cui_event_consumed(app->ui, 0) && scales(app, plot).x.domain_min == current.domain_min);
    assert(cui_bridge_set_disabled(app, plot, 0) == CUI_BRIDGE_OK);
    step(app);

    cui_bridge_node dialog = create_node(app, root, CUI_BRIDGE_DIALOG, "Other");
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    scroll(app, area, CUI_MOD_CTRL);
    assert(scales(app, plot).x.domain_min == current.domain_min);
    cui_bridge_destroy(app);
}

static void test_omitted_plot_requires_new_gesture(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node dialog = create_node(app, root, CUI_BRIDGE_DIALOG, "Requests");
    cui_bridge_node plot = create_plot(app, dialog);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    step(app);
    assert(!plot_semantic(app, plot));

    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = bounds(app, plot);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 0);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 70, 0);
    assert(near(scales(app, plot).x.domain_min, -10));

    assert(cui_bridge_set_open(app, dialog, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex close;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &close, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(close.type == CUI_BRIDGE_EVENT_CLOSE && close.node.slot == dialog.slot);
    assert(app->event_count == 0 && !plot_semantic(app, plot));
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    area = bounds(app, plot);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 80, 0);
    assert(near(scales(app, plot).x.domain_min, -10));
    pointer(app, area, CUI_EVENT_POINTER_UP, 80, 0);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 80, 0);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 100, 0);
    assert(near(scales(app, plot).x.domain_min, -20));
    cui_bridge_destroy(app);
}

int main(void) {
    test_projection_and_owner_actions();
    test_input_and_retirement();
    test_omitted_plot_requires_new_gesture();
    return 0;
}
