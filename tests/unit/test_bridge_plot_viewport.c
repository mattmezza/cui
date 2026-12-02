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

static cui_bridge_app *create(cui_bridge_node *root, uint32_t event_capacity) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 600,
                                        .height = 480,
                                        .max_nodes = 12,
                                        .max_events = event_capacity};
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
    cui_bridge_app *app = create(&root, 0);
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

static void queue_pointer(cui_bridge_app *app, cui_bridge_rect area, cui_event_type type, float x,
                          float y, cui_pointer_type pointer_type, uint64_t pointer_id,
                          uint32_t modifiers) {
    assert(cui_queue_event(app->ui, (cui_event){.type = type,
                                                .x = area.x + x,
                                                .y = area.y + y,
                                                .pointer_type = pointer_type,
                                                .pointer_id = pointer_id,
                                                .modifiers = modifiers}));
}

static void pointer(cui_bridge_app *app, cui_bridge_rect area, cui_event_type type, float x,
                    uint64_t contact) {
    queue_pointer(app, area, type, x, 50, contact ? CUI_POINTER_TOUCH : CUI_POINTER_MOUSE, contact,
                  contact ? 0 : CUI_MOD_SHIFT);
    step(app);
}

static void test_input_and_retirement(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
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
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node dialog = create_node(app, root, CUI_BRIDGE_DIALOG, "Requests");
    cui_bridge_node plot = create_plot(app, dialog);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point points[] = {{25, 25}};
    assert(cui_bridge_plot_set_points(app, plot, points, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    cui_id id = bridge_node(app, plot)->id;
    step(app);
    assert(!plot_semantic(app, plot));
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_rect absent;
    assert(cui_bridge_plot_get_viewport_bounds_v1(app, plot, &absent) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    cui_bridge_rect area = bounds(app, plot);
    pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 0);
    pointer(app, area, CUI_EVENT_POINTER_MOVE, 70, 0);
    assert(near(scales(app, plot).x.domain_min, -10));

    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, dialog, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex close;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &close, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(close.type == CUI_BRIDGE_EVENT_CLOSE && close.node.slot == dialog.slot);
    assert(app->event_count == 0 && !plot_semantic(app, plot));
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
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

static void tap(cui_bridge_app *app, cui_bridge_rect area, float x, float y,
                cui_pointer_type pointer_type, unsigned modifiers) {
    const uint64_t contact = pointer_type == CUI_POINTER_TOUCH ? 23 : 0;
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, x, y, pointer_type, contact, modifiers);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, x, y, pointer_type, contact, modifiers);
}

static cui_bridge_status poll_point(cui_bridge_app *app, cui_bridge_collection_notification_v1 *out,
                                    char *text, uint32_t capacity, uint32_t *required) {
    uint32_t selection;
    return cui_bridge_poll_collection_notification_v2(
        app, sizeof *out, CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2, out, text, capacity, required,
        NULL, 0, &selection, NULL);
}

static uint64_t expect_point_source(cui_bridge_app *app, cui_bridge_node plot, uint16_t index,
                                    double x, double y, uint8_t source, uint8_t pointer,
                                    uint16_t event_index) {
    cui_bridge_collection_notification_v1 out;
    char text[1] = {'!'};
    uint32_t required;
    assert(poll_point(app, &out, NULL, 0, &required) == CUI_BRIDGE_CAPACITY && required == 1);
    assert(poll_point(app, &out, text, sizeof text, &required) == CUI_BRIDGE_OK);
    const cui_bridge_notification_v1 *event = &out.notification;
    assert(!text[0] && event->text_length == 0 && event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           event->node.slot == plot.slot && event->node.generation == plot.generation &&
           event->node_kind == CUI_BRIDGE_PLOT &&
           event->frame_sequence == event->legacy.frame_sequence &&
           event->payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION);
    const cui_bridge_plot_activation_notice_v1 *point = &event->payload.plot_activation;
    assert(point->point_index == index && point->x == x && point->y == y &&
           point->event_index == event_index && point->pointer_type == pointer &&
           point->source == source && point->reserved == 0 &&
           point->flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    return event->frame_sequence;
}

static uint64_t expect_point(cui_bridge_app *app, cui_bridge_node plot, uint16_t index, double x,
                             double y, uint8_t pointer, uint16_t event_index) {
    return expect_point_source(app, plot, index, x, y, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                               pointer, event_index);
}

static void prepare_picking(cui_bridge_app *app, cui_bridge_node plot, bool with_navigation) {
    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.enabled = with_navigation;
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 33) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, NAN) == CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_bridge_plot_point points[] = {{25, 25}, {75, 25}, {25, 25}, {101, 25}};
    assert(cui_bridge_plot_set_points(app, plot, points, 4) == CUI_BRIDGE_OK);
    step(app);
}

static void test_pick_order_and_ownership(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    cui_bridge_node button = create_node(app, root, CUI_BRIDGE_BUTTON, "Refresh");
    prepare_picking(app, plot, false);
    cui_bridge_rect area = bounds(app, plot);
    tap(app, area, 51, 50, CUI_POINTER_MOUSE, 0);
    tap(app, area, 152, 50, CUI_POINTER_PEN, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_event_consumed(app->ui, 1) && !cui_event_consumed(app->ui, 3));
    expect_point(app, plot, 2, 25, 25, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_point(app, plot, 1, 75, 25, CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1, 3);
    assert(app->event_count == 0);

    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 2, 25, 25, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(app->event_count == 0);

    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 50, CUI_POINTER_MOUSE, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 150, 50, CUI_POINTER_MOUSE, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 30, 50, CUI_POINTER_MOUSE, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 50, 50, CUI_POINTER_MOUSE, 0, 0);
    tap(app, area, 56, 56, CUI_POINTER_MOUSE, 0);
    tap(app, area, 199, 50, CUI_POINTER_MOUSE, 0);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, plot)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(app);

    tap(app, area, 50, 50, CUI_POINTER_MOUSE, 0);
    cui_bridge_rect button_bounds = bounds(app, button);
    tap(app, button_bounds, button_bounds.width / 2, button_bounds.height / 2, CUI_POINTER_MOUSE,
        0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(app->event_count == 2);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_OK && legacy.node.slot == button.slot);
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_EMPTY);

    tap(app, area, 50, 50, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && app->event_count == 1);
    assert(cui_bridge_node_remove(app, plot) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 discarded;
    char text[1];
    uint32_t required;
    assert(poll_point(app, &discarded, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_pick_geometry_and_capacity(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 1);
    cui_bridge_node plot = create_plot(app, root);
    prepare_picking(app, plot, true);
    cui_bridge_rect area = bounds(app, plot);
    tap(app, area, 50, 50, CUI_POINTER_MOUSE, CUI_MOD_SHIFT);
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 50, CUI_POINTER_TOUCH, 1, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 65, 50, CUI_POINTER_TOUCH, 1, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 50, 50, CUI_POINTER_TOUCH, 1, 0);
    step(app);

    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_set_visual_size(app, plot, 400, 100) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point next[] = {{40, 25}};
    assert(cui_bridge_plot_set_points(app, plot, next, 1) == CUI_BRIDGE_OK);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = area.x + 150,
                                                .y = area.y + 50,
                                                .dy = 100,
                                                .scroll_precise = true,
                                                .modifiers = CUI_MOD_CTRL}));
    tap(app, area, 50, 50, CUI_POINTER_MOUSE, 0);
    tap(app, area, 150, 50, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(scales(app, plot).x.domain_min > 0 && app->event_count == 1);
    uint64_t capture_frame = app->last_core_frame;
    const cui_bridge_plot_point restored[] = {{25, 25}};
    assert(cui_bridge_plot_set_points(app, plot, restored, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(expect_point(app, plot, 2, 25, 25, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2) ==
           capture_frame);
    assert(app->event_count == 0);
    area = bounds(app, plot);
    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_OK);
    tap(app, area, 100, 50, CUI_POINTER_MOUSE, 0);
    step(app);
    assert(cui_bridge_set_disabled(app, plot, 0) == CUI_BRIDGE_OK);
    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    tap(app, area, 100, 50, CUI_POINTER_MOUSE, 0);
    step(app);
    tap(app, area, 100, 50, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 25, 25, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 0) == CUI_BRIDGE_OK);
    tap(app, area, 100, 50, CUI_POINTER_MOUSE, 0);
    step(app);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    step(app);

    cui_bridge_node modal = create_node(app, root, CUI_BRIDGE_DIALOG, "Cover");
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    step(app);
    tap(app, area, 100, 50, CUI_POINTER_MOUSE, 0);
    /* The outside click may dismiss the modal, but cannot activate the Plot. */
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 record;
    char text[32];
    uint32_t required;
    cui_bridge_status status = poll_point(app, &record, text, sizeof text, &required);
    if (status == CUI_BRIDGE_OK) {
        assert(record.notification.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
               record.notification.node.slot == modal.slot);
        status = poll_point(app, &record, text, sizeof text, &required);
    }
    assert(status == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static bool same_color(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool same_rect(cui_rect a, cui_rect b) {
    return near(a.x, b.x) && near(a.y, b.y) && near(a.w, b.w) && near(a.h, b.h);
}

static size_t check_axis_label(const char *number, cui_color color, cui_bridge_rect outer,
                               cui_bridge_rect area, bool horizontal, bool opposite) {
    size_t found = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type != CUI_DRAW_TEXT || !same_color(cmd->color, color))
            continue;
        cui_rect b = cmd->bounds;
        assert(b.x >= outer.x && b.y >= outer.y && b.x + b.w <= outer.x + outer.width &&
               b.y + b.h <= outer.y + outer.height);
        bool in_gutter = horizontal ? (opposite ? b.y + b.h <= area.y : b.y >= area.y + area.height)
                                    : (opposite ? b.x >= area.x + area.width : b.x + b.w <= area.x);
        if (!in_gutter)
            continue;
        if (horizontal) {
            /* Absolute elements can share a Z layer; compare geometry independently of order. */
            float next = b.x + b.w;
            for (size_t j = 0; j < rendered.count; ++j) {
                const cui_draw_command *other = &rendered.commands[j];
                if (j == i || other->type != CUI_DRAW_TEXT || !same_color(other->color, color))
                    continue;
                if (other->bounds.y == b.y)
                    assert(other->bounds.x >= next || other->bounds.x + other->bounds.w <= b.x);
            }
        }
        if (cmd->text.length == strlen(number) &&
            !memcmp(cmd->text.data, number, cmd->text.length)) {
            found++;
        }
    }
    return found;
}

static size_t find_axis_stroke(cui_rect rect, cui_color color) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_RECT && same_color(cmd->color, color) &&
            same_rect(cmd->bounds, rect))
            return i;
    }
    return SIZE_MAX;
}

static cui_bridge_rect data_bounds(cui_bridge_app *app, cui_bridge_node plot) {
    cui_bridge_rect area;
    assert(cui_bridge_plot_get_viewport_bounds_v1(app, plot, &area) == CUI_BRIDGE_OK);
    return area;
}

static void check_grid_clip_and_order(cui_bridge_rect area, size_t grid_line,
                                      const cui_theme *theme) {
    assert(grid_line != SIZE_MAX);
    size_t depth = 0;
    size_t area_depth = SIZE_MAX;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_CLIP_PUSH) {
            ++depth;
            if (same_rect(cmd->bounds, (cui_rect){area.x, area.y, area.width, area.height}))
                area_depth = depth;
        } else if (cmd->type == CUI_DRAW_CLIP_POP) {
            if (area_depth == depth)
                area_depth = SIZE_MAX;
            --depth;
        } else if (i == grid_line) {
            assert(area_depth != SIZE_MAX);
        } else if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 6 && cmd->bounds.h == 6 &&
                   same_color(cmd->color, theme->primary)) {
            assert(area_depth != SIZE_MAX && i > grid_line);
            return;
        }
    }
    assert(false);
}

static void test_numeric_axes_share_the_viewport(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const uint32_t all = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1 |
                         CUI_BRIDGE_PLOT_AXIS_GRID_V1;
    const cui_color line = {34, 62, 192, 255}, label = {188, 81, 24, 255},
                    grid = {56, 166, 93, 255};
    cui_bridge_plot_axes_v1 axes = {.struct_size = sizeof axes,
                                    .schema_version = 1,
                                    .x_flags = all,
                                    .y_flags = all,
                                    .x_ticks = 5,
                                    .y_ticks = 3,
                                    .custom_colors = true,
                                    .line = line,
                                    .label = label,
                                    .grid = grid};
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    config.y.maximum = 40;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    cui_bridge_rect pending = {1, 2, 3, 4};
    assert(cui_bridge_plot_get_viewport_bounds_v1(app, plot, &pending) == CUI_BRIDGE_INVALID_STATE);
    assert(pending.x == 1 && pending.y == 2 && pending.width == 3 && pending.height == 4);
    const cui_bridge_plot_point sample[] = {{50, 20}};
    assert(cui_bridge_plot_set_points(app, plot, sample, 1) == CUI_BRIDGE_OK);
    axes.y_gutter = NAN;
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);

    cui_bridge_rect area = data_bounds(app, plot);
    cui_bridge_rect outer = bounds(app, plot);
    assert(outer.width == 200 && outer.height == 100);
    assert(area.x == outer.x + 48 && area.y == outer.y && area.width == 152 && area.height == 76);
    const cui_semantic *sem = plot_semantic(app, plot);
    assert(sem && same_rect(sem->bounds, (cui_rect){area.x, area.y, area.width, area.height}));
    assert(has_dot(area, 76, 38));
    const cui_rect vertical_grid = {area.x + 75.5f, area.y, 1, area.height};
    check_grid_clip_and_order(area, find_axis_stroke(vertical_grid, grid), &app->theme);
    assert(find_axis_stroke((cui_rect){area.x, area.y + 37.5f, area.width, 1}, grid) != SIZE_MAX);
    assert(find_axis_stroke((cui_rect){area.x, area.y + 75.5f, area.width, 1}, line) != SIZE_MAX);
    assert(find_axis_stroke((cui_rect){area.x - .5f, area.y, 1, area.height}, line) != SIZE_MAX);
    assert(check_axis_label("50", label, outer, area, true, false) == 1);
    assert(check_axis_label("20", label, outer, area, false, false) == 1);

    tap(app, area, 76, 38, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 50, 20, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = outer.x + 5,
                                                .y = outer.y + 30,
                                                .dy = 100,
                                                .scroll_precise = true,
                                                .modifiers = CUI_MOD_CTRL}));
    step(app);
    assert(!cui_event_consumed(app->ui, 0) && scales(app, plot).x.domain_min == 0);

    axes.y_gutter = 0;
    axes.x_at_top = axes.y_at_right = true;
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, plot, 240, 140) == CUI_BRIDGE_OK);
    pending = data_bounds(app, plot);
    assert(pending.x == area.x && pending.y == area.y && pending.width == area.width &&
           pending.height == area.height);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = area.x + 76,
                                                .y = area.y + 38,
                                                .dy = 100,
                                                .scroll_precise = true,
                                                .modifiers = CUI_MOD_CTRL}));
    tap(app, area, 76, 38, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 50, 20, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    cui_bridge_plot_scales_v1 view = scales(app, plot);
    double value;
    assert(cui_event_consumed(app->ui, 0) && view.x.range_end == 192 && view.y.range_start == 116);
    assert(cui_plot_inverse(&view.x, 96, &value) == CUI_PLOT_OK && near(value, 50));
    assert(cui_plot_inverse(&view.y, 58, &value) == CUI_PLOT_OK && near(value, 20));

    config.x = (cui_bridge_plot_axis_v1){CUI_PLOT_LOG10, 1, 1000, true};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point log_sample[] = {{10, 20}};
    assert(cui_bridge_plot_set_points(app, plot, log_sample, 1) == CUI_BRIDGE_OK);
    step(app);
    outer = bounds(app, plot);
    area = data_bounds(app, plot);
    assert(area.x == outer.x && area.y == outer.y + 24 && area.width == 192 && area.height == 116);
    assert(has_dot(area, 128, 58));
    assert(check_axis_label("10", label, outer, area, true, true) == 1);
    assert(check_axis_label("20", label, outer, area, false, true) == 1);

    assert(cui_bridge_set_visual_size(app, plot, 28, 22) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    assert(area.width == 14 && area.height == 11);
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_TEXT)
            assert(cmd->bounds.x >= area.x + area.width && cmd->bounds.y >= outer.y);
    }

    assert(cui_bridge_plot_configure_axes_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    assert(area.width == 28 && area.height == 22);
    assert(scales(app, plot).x.range_start == 28);
    cui_bridge_destroy(app);
}

static void plot_key(cui_bridge_app *app, cui_event_type type, cui_key key, unsigned modifiers,
                     bool repeat) {
    assert(cui_queue_event(
        app->ui, (cui_event){.type = type, .key = key, .modifiers = modifiers, .repeat = repeat}));
}

static cui_id plot_id(cui_bridge_app *app, cui_bridge_node plot) {
    return bridge_node(app, plot)->id;
}

static void expect_browse_render(cui_bridge_app *app, cui_bridge_node plot, const char *description,
                                 bool focused, bool ring) {
    const cui_semantic *sem = plot_semantic(app, plot);
    assert(sem && sem->role == CUI_ROLE_IMAGE && sem->details.focusable &&
           sem->details.no_pointer_focus && sem->focused == focused);
    assert(sem->details.description.length == strlen(description) &&
           !memcmp(sem->details.description.data, description, strlen(description)));
    bool outline = false, marker = false, label = false;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_BORDER && same_color(cmd->color, app->theme.focus)) {
            outline |= same_rect(cmd->bounds, sem->bounds);
            marker |= cmd->bounds.w == 12 && cmd->bounds.h == 12 && cmd->radius == 6;
        }
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length >= 12 &&
            !memcmp(cmd->text.data, description, 12))
            label = true;
    }
    assert(outline == focused && label == focused && marker == ring);
}

static const cui_bridge_plot_point browse_points[] = {{25, 10}, {75, 30}, {150, 40}};

static void prepare_browsing(cui_bridge_app *app, cui_bridge_node plot) {
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, browse_points, 3) == CUI_BRIDGE_OK);
}

static void test_point_navigation(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    cui_bridge_node after = create_node(app, root, CUI_BRIDGE_BUTTON, "After");
    prepare_browsing(app, plot);
    step(app);
    cui_id id = plot_id(app, plot);
    assert(cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_rect area = data_bounds(app, plot);
    tap(app, area, 50, 80, CUI_POINTER_MOUSE, 0);
    step(app);
    assert(cui_focused(app->ui) != id); /* Browsing is independent of pointer picking. */

    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_TAB, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_DOWN, 0, true);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_SPACE, 0, false);
    plot_key(app, CUI_EVENT_KEY_UP, CUI_KEY_SPACE, 0, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_event_consumed(app->ui, 1) && cui_event_consumed(app->ui, 3));
    assert(!cui_event_consumed(app->ui, 2) && !cui_event_consumed(app->ui, 5));
    expect_point_source(app, plot, 1, 75, 30, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    expect_point_source(app, plot, 2, 150, 40, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 5);
    assert(app->event_count == 0);
    expect_browse_render(app, plot, "Point 3 of 3, X 150, Y 40, outside view", true, false);
    assert(scales(app, plot).x.domain_max == 100);

    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_HOME, CUI_MOD_CTRL, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, true);
    step(app);
    assert(cui_event_consumed(app->ui, 0) && !cui_event_consumed(app->ui, 1));
    expect_browse_render(app, plot, "Point 3 of 3, X 150, Y 40, outside view", true, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_TAB, 0, false);
    step(app);
    assert(cui_focused(app->ui) == plot_id(app, after));
    expect_browse_render(app, plot, "Point 3 of 3, X 150, Y 40, outside view", false, false);

    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_HOME, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_DOWN, 0, false);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point_source(app, plot, 1, 75, 30, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 3);
    expect_browse_render(app, plot, "Point 2 of 3, X 75, Y 30", true, true);
    assert(app->event_count == 0);

    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_plot_set_points(app, plot, browse_points, 3) == CUI_BRIDGE_OK);
    tap(app, area, 50, 80, CUI_POINTER_MOUSE, 0);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 25, 10, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_point_source(app, plot, 1, 75, 30, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    assert(app->event_count == 0);

    const cui_bridge_plot_point changed[] = {{10, 15}};
    assert(cui_bridge_plot_set_points(app, plot, changed, 1) == CUI_BRIDGE_OK);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    tap(app, area, 150, 40, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 75, 30, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    assert(app->event_count == 0);
    expect_browse_render(app, plot, "Point 1 of 1, X 10, Y 15", true, true);

    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_OK);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_set_disabled(app, plot, 0) == CUI_BRIDGE_OK);
    step(app);

    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    step(app);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point_source(app, plot, 0, 10, 15, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 0);
    assert(app->event_count == 0);

    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_plot_set_points(app, plot, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    /* The gesture/pointer target still advertises Activate with no point to report. */
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 0) == CUI_BRIDGE_OK);
    cui_bridge_plot_viewport_v1 passive = configuration();
    passive.navigation.enabled = false;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &passive) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_plot_set_points(app, plot, changed, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    cui_bridge_destroy(app);
}

static void test_point_navigation_queue_capacity(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 1);
    cui_bridge_node plot = create_plot(app, root);
    prepare_browsing(app, plot);
    step(app);

    cui_id id = plot_id(app, plot);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_END, 0, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(cui_event_consumed(app->ui, 4));
    expect_point_source(app, plot, 0, 25, 10, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 1);
    assert(app->event_count == 0);
    step(app); /* A successful step rearms activation while keeping the cursor. */
    expect_browse_render(app, plot, "Point 3 of 3, X 150, Y 40, outside view", true, false);
    cui_bridge_destroy(app);
}

static void expect_hover(cui_bridge_app *app, cui_bridge_rect area, const char *label, float x,
                         float y) {
    const cui_draw_command *badge = NULL, *marker = NULL;
    size_t dot_index = SIZE_MAX, marker_index = SIZE_MAX;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length > 2 && !memcmp(cmd->text.data, "X ", 2))
            badge = cmd;
        if (cmd->type == CUI_DRAW_BORDER && cmd->radius == 6 && cmd->stroke == 2 &&
            cmd->bounds.w == 12 && cmd->bounds.h == 12 &&
            same_color(cmd->color, app->theme.focus)) {
            marker = cmd;
            marker_index = i;
        }
        if (cmd->type == CUI_DRAW_RECT &&
            same_rect(cmd->bounds, (cui_rect){area.x + x - 3, area.y + y - 3, 6, 6}))
            dot_index = i;
    }
    if (!label) {
        assert(!badge && !marker);
        return;
    }
    assert(marker && dot_index < marker_index);
    assert(same_rect(marker->bounds, (cui_rect){area.x + x - 6, area.y + y - 6, 12, 12}));
    if (!label[0]) {
        assert(!badge);
        return;
    }
    assert(badge && badge->text.length == strlen(label) &&
           !memcmp(badge->text.data, label, badge->text.length));
    const cui_rect b = badge->bounds;
    assert(b.x >= area.x && b.y >= area.y && b.x + b.w <= area.x + area.width &&
           b.y + b.h <= area.y + area.height);
}

static void test_current_hover(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 12) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point points[] = {{25, 25}, {35, 25}, {5, 25}, {101, 25}};
    assert(cui_bridge_plot_set_points(app, plot, points, 4) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 60, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, NULL, 0, 0);

    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, -1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 33) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, NAN) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app); /* Enabling hover sees the existing pointer in the same step. */
    expect_hover(app, area, "X 35  Y 25", 70, 50); /* Exact tie goes to the last dot. */
    const cui_semantic *sem = plot_semantic(app, plot);
    assert(sem && !sem->details.focusable && cui_focused(app->ui) != sem->id);

    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 57, 50, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(!cui_event_consumed(app->ui, 0));
    expect_hover(app, area, "X 25  Y 25", 50, 50);
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 50, CUI_POINTER_MOUSE, 0, CUI_MOD_SHIFT);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 50, 50, CUI_POINTER_MOUSE, 0, CUI_MOD_SHIFT);
    step(app);
    expect_hover(app, area, "X 25  Y 25", 50, 50);
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 50, CUI_POINTER_TOUCH, 1, 0);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 50, 50, CUI_POINTER_TOUCH, 1, 0);
    step(app);
    expect_hover(app, area, NULL, 0, 0);

    assert(cui_bridge_set_visual_size(app, plot, 400, 100) == CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 100, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    area = data_bounds(app, plot);
    expect_hover(app, area, "X 25  Y 25", 100, 50);
    cui_bridge_plot_point replacement[] = {{26, 25}, {101, 25}, {5, 25}};
    assert(cui_bridge_plot_set_points(app, plot, replacement, 3) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 26  Y 25", 104, 50);
    replacement[0].x = 60;
    assert(cui_bridge_plot_set_points(app, plot, replacement, 3) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 399, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, NULL, 0, 0); /* Nearby value is outside the numeric domain. */

    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 20, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, "X 5  Y 25", 20, 50);
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 2, (cui_plot_point){0, .5}) ==
           CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 40, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, "X 5  Y 25", 40, 50);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 20, 50, CUI_POINTER_MOUSE, 0, 0);
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 12, 0, 1, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 5  Y 25", 32, 50);
    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    assert(cui_bridge_set_disabled(app, plot, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 5  Y 25", 32, 50);

    cui_bridge_node dialog = create_node(app, root, CUI_BRIDGE_DIALOG, "Other view");
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    assert(cui_bridge_set_open(app, dialog, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex closed;
    char close_text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &closed, close_text, sizeof close_text, &required) ==
               CUI_BRIDGE_OK &&
           closed.type == CUI_BRIDGE_EVENT_CLOSE && !app->event_count);
    expect_hover(app, area, "X 5  Y 25", 32, 50);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_POINTER_LEAVE}));
    step(app);
    expect_hover(app, area, NULL, 0, 0);

    const cui_bridge_plot_axes_v1 axes = {
        .struct_size = sizeof axes, .schema_version = 1, .y_flags = CUI_BRIDGE_PLOT_AXIS_LABELS_V1};
    const cui_bridge_plot_point edge[] = {{0, 25}};
    assert(cui_bridge_plot_set_points(app, plot, edge, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, -2, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, NULL, 0, 0); /* Passive gutter, two pixels from the dot. */
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 2, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, "X 0  Y 25", 0, 50);

    assert(cui_bridge_plot_configure_axes_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, plot, 30, 30) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 2, 15, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    expect_hover(app, area, "", 0, 15);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, NULL, 0, 0);
    cui_bridge_destroy(app);
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node plot;
    cui_bridge_plot_tooltip_info_v1 hit;
    unsigned calls;
    bool fail, invalid_row, empty;
} plot_tooltip_probe;

static bool build_plot_tooltip(const cui_bridge_plot_tooltip_info_v1 *hit,
                               cui_chart_tooltip_builder *builder, void *user) {
    plot_tooltip_probe *probe = user;
    probe->hit = *hit;
    if (++probe->calls == 1) {
        assert(cui_bridge_plot_set_tooltip_v1(probe->app, probe->plot, NULL) ==
               CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_node_remove(probe->app, probe->plot) == CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_step(probe->app, .016f) == CUI_BRIDGE_INVALID_STATE);
        cui_bridge_destroy(probe->app);
    }
    if (probe->fail)
        return false;
    if (probe->invalid_row) {
        assert(!cui_bridge_chart_tooltip_add_row_v1(builder, NULL));
        return true;
    }
    if (probe->empty)
        return true;
    char value[32];
    snprintf(value, sizeof value, "%.1f ms", hit->point.x);
    const cui_chart_tooltip_row row = {.label = cui_string("Latency"),
                                       .value = cui_string(value),
                                       .swatch = {115, 65, 180, 255},
                                       .has_swatch = true};
    bool built = cui_bridge_chart_tooltip_set_title_v1(builder, cui_string("Sample details")) &&
                 cui_bridge_chart_tooltip_add_row_v1(builder, &row);
    memset(value, '!', sizeof value);
    return built;
}

static const cui_draw_command *plot_tooltip_text(const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == length &&
            !memcmp(cmd->text.data, text, length))
            return cmd;
    }
    return NULL;
}

static const cui_draw_command *plot_tooltip_panel(cui_color color) {
    for (size_t i = 0; i < rendered.count; ++i)
        if (rendered.commands[i].type == CUI_DRAW_RECT &&
            same_color(rendered.commands[i].color, color))
            return &rendered.commands[i];
    return NULL;
}

static void test_custom_hover_tooltip(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    plot_tooltip_probe probe = {.app = app, .plot = plot};
    const cui_color background = {19, 37, 61, 255};
    cui_chart_tooltip_style style;
    assert(cui_chart_tooltip_style_project(&app->theme, 16, 16, &style));
    style.background = background;
    const cui_chart_tooltip_style original_style = style;
    cui_bridge_plot_tooltip_v1 tooltip = {.struct_size = sizeof tooltip,
                                          .schema_version = 1,
                                          .build = build_plot_tooltip,
                                          .user = &probe,
                                          .style = &style};
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_set_tooltip_v1(app, root, &tooltip) == CUI_BRIDGE_INVALID_STATE);
    const cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_OK);
    style.font_size = NAN;
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_INVALID_ARGUMENT);
    tooltip.style = &original_style;
    tooltip.struct_size--;
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_INVALID_ARGUMENT);
    tooltip.struct_size++;
    const cui_bridge_plot_point points[] = {{25, 25}, {35, 25}};
    assert(cui_bridge_plot_set_points(app, plot, points, 2) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 60, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    assert(probe.calls == 0);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 12) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 1 && probe.hit.point_index == 1 && probe.hit.point.x == 35 &&
           probe.hit.point.y == 25 && probe.hit.pointer_type == CUI_POINTER_MOUSE &&
           near(probe.hit.position.x, area.x + 70) && near(probe.hit.position.y, area.y + 50));
    expect_hover(app, area, "", 70, 50);
    const cui_draw_command *panel = plot_tooltip_panel(background);
    assert(panel && plot_tooltip_text("Sample details") && plot_tooltip_text("Latency") &&
           plot_tooltip_text("35.0 ms"));
    assert(panel->bounds.x >= area.x && panel->bounds.y >= area.y &&
           panel->bounds.x + panel->bounds.w <= area.x + area.width &&
           panel->bounds.y + panel->bounds.h <= area.y + area.height);

    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 54, 50, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(probe.calls == 2 && probe.hit.point_index == 0 &&
           probe.hit.pointer_type == CUI_POINTER_PEN && plot_tooltip_text("25.0 ms"));
    assert(!cui_event_consumed(app->ui, 0));
    assert(cui_bridge_set_disabled(app, plot, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 2 && !plot_tooltip_panel(background));
    assert(cui_bridge_set_disabled(app, plot, 0) == CUI_BRIDGE_OK);
    cui_bridge_node dialog = create_node(app, root, CUI_BRIDGE_DIALOG, "Other view");
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 2 && !plot_tooltip_text("Sample details"));
    assert(cui_bridge_node_remove(app, dialog) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point replacement[] = {{26, 25}, {35, 25}};
    assert(cui_bridge_plot_set_points(app, plot, replacement, 2) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 3 && probe.hit.point.x == 26 && plot_tooltip_text("26.0 ms"));

    probe.fail = true;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(probe.calls == 4 && !app->event_count);
    probe.fail = false;
    probe.invalid_row = true;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(probe.calls == 5 && !app->event_count);
    probe.invalid_row = false;
    probe.empty = true;
    step(app);
    expect_hover(app, area, "", 52, 50);
    assert(probe.calls == 6 && !plot_tooltip_panel(background));

    cui_bridge_plot_tooltip_v1 styled_stock = {
        .struct_size = sizeof styled_stock, .schema_version = 1, .style = &original_style};
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &styled_stock) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 26  Y 25", 52, 50);
    assert(probe.calls == 6 && plot_tooltip_panel(background));
    style = original_style;
    style.appearance = CUI_CHART_TOOLTIP_BARE;
    styled_stock.style = &style;
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &styled_stock) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 26  Y 25", 52, 50);
    assert(!plot_tooltip_panel(background));
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 26  Y 25", 52, 50);
    assert(!plot_tooltip_panel(background));

    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 12) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, area, "X 26  Y 25", 52, 50);
    assert(probe.calls == 6);
    assert(cui_bridge_node_remove(app, plot) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_STALE_HANDLE);
    step(app);
    assert(probe.calls == 6 && !plot_tooltip_text("Sample details"));
    cui_bridge_destroy(app);
}

static bool build_all_tooltip_rows(const cui_bridge_plot_tooltip_info_v1 *hit,
                                   cui_chart_tooltip_builder *builder, void *user) {
    (void)hit;
    unsigned count = *(const unsigned *)user;
    const cui_chart_tooltip_row row = {.label = {"Metric", 6},
                                       .value = {"42", 2},
                                       .swatch = {5, 73, 137, 255},
                                       .has_swatch = true};
    assert(cui_bridge_chart_tooltip_set_title_v1(builder, cui_string("Full tooltip")));
    for (unsigned i = 0; i < count; ++i)
        assert(cui_bridge_chart_tooltip_add_row_v1(builder, &row) == (i < 32U));
    return true;
}

static void test_full_tooltip_budget(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_bridge_plot_viewport_v1 config = configuration();
    const cui_bridge_plot_point point = {25, 25};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, &point, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, plot, 200, 420) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 8) == CUI_BRIDGE_OK);
    cui_chart_tooltip_style style;
    assert(cui_chart_tooltip_style_project(&app->theme, 12, 10, &style));
    style.row_gap = 0;
    style.shadow_count = CUI_DROP_SHADOW_MAX;
    for (size_t i = 1; i < style.shadow_count; ++i)
        style.shadows[i] = style.shadows[0];
    unsigned rows = 32;
    const cui_bridge_plot_tooltip_v1 tooltip = {.struct_size = sizeof tooltip,
                                                .schema_version = 1,
                                                .build = build_all_tooltip_rows,
                                                .user = &rows,
                                                .style = &style};
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, &tooltip) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 50, 210, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    unsigned swatches = 0;
    for (size_t i = 0; i < rendered.count; ++i)
        if (rendered.commands[i].type == CUI_DRAW_RECT &&
            same_color(rendered.commands[i].color, (cui_color){5, 73, 137, 255}))
            ++swatches;
    assert(swatches == 32 && plot_tooltip_text("Full tooltip"));
    rows = 33;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(cui_bridge_plot_set_tooltip_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(!plot_tooltip_text("Full tooltip"));
    expect_hover(app, area, "X 25  Y 25", 50, 210);
    cui_bridge_destroy(app);
}

static void test_scoped_axis_typography(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    const cui_bridge_node plot = create_plot(app, root);
    const cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_axis_tick_v1 ticks[] = {{25, "North"}, {50, "Center"}};
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1, ticks, 2) ==
           CUI_BRIDGE_OK);
    const cui_color scoped_color = {35, 75, 125, 255}, explicit_color = {40, 60, 90, 255};
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .family = 7,
        .font_size = 22,
        .line_height = 28,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .color_rgba = 0x234b7dff};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    cui_bridge_plot_axes_v1 axes = {.struct_size = sizeof axes,
                                    .schema_version = 1,
                                    .x_flags = CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
                                    .x_gutter = 38};
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    const float widths[] = {360, 140, 360, 360};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        assert(cui_bridge_set_visual_size(app, plot, widths[i], 150) == CUI_BRIDGE_OK);
        if (i == 2) {
            axes.label_size = 13;
            axes.custom_colors = true;
            axes.label = explicit_color;
            assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
        }
        if (i == 3)
            assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
        step(app);
        const cui_bridge_rect outer = bounds(app, plot), area = data_bounds(app, plot);
        assert(outer.width == widths[i] && area.width == outer.width && area.height == 112);
        const cui_color color = i < 2 ? scoped_color : explicit_color;
        assert(check_axis_label("North", color, outer, area, true, false) == 1);
        assert(check_axis_label("Center", color, outer, area, true, false) == (i != 1));
        const cui_draw_command *label = plot_tooltip_text("North");
        assert(label && label->font_size == (i < 2 ? 22 : 13));
        assert(label->text_style.family == (i < 3 ? 7u : 0u));
        assert(label->text_style.weight == (i < 3 ? CUI_TEXT_WEIGHT_BOLD : CUI_TEXT_WEIGHT_NORMAL));
    }
    cui_bridge_destroy(app);
}

static void test_authored_axis_ticks(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    assert(cui_bridge_set_visual_size(app, plot, 260, 170) == CUI_BRIDGE_OK);
    char month[] = "M\xc3\xa4r";
    cui_bridge_plot_axis_tick_v1 x[] = {
        {0, ""}, {25, month}, {50, NULL}, {90, "Oct"}, {120, "Offscreen"}};
    const cui_bridge_plot_axis_tick_v1 y[] = {{10, "Low"}, {40, "High"}};
    const uint32_t x_axis = CUI_BRIDGE_PLOT_X_AXIS_V1, y_axis = CUI_BRIDGE_PLOT_Y_AXIS_V1;
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, x, 5) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, x, 5) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, y_axis, y, 2) == CUI_BRIDGE_OK);
    month[0] = 'X';
    x[1].value = 33;
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, 2, x, 5) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, NULL, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_axis_ticks_v1(
               app, plot, x_axis, x, CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1 + 1) == CUI_BRIDGE_CAPACITY);
    const cui_bridge_plot_axis_tick_v1 invalid[] = {{1, "First"}, {1, "Duplicate"}};
    const cui_bridge_plot_axis_tick_v1 nan_tick = {NAN, "Invalid"};
    const cui_bridge_plot_axis_tick_v1 bad_utf8 = {3, "\xc0\x80"};
    const cui_bridge_plot_axis_tick_v1 two_lines = {3, "Two\nlines"};
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, invalid, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, &nan_tick, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, &bad_utf8, 1) ==
           CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, &two_lines, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    char overlong[CUI_BRIDGE_PLOT_MAX_AXIS_LABEL_BYTES_V1 + 2];
    memset(overlong, 'z', sizeof overlong - 1);
    overlong[sizeof overlong - 1] = 0;
    const cui_bridge_plot_axis_tick_v1 long_tick = {3, overlong};
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, &long_tick, 1) ==
           CUI_BRIDGE_CAPACITY);

    const uint32_t flags = CUI_BRIDGE_PLOT_AXIS_LABELS_V1 | CUI_BRIDGE_PLOT_AXIS_GRID_V1;
    const cui_color text = {10, 20, 30, 255}, grid = {30, 20, 10, 255};
    const cui_bridge_plot_axes_v1 axes = {.struct_size = sizeof axes,
                                          .schema_version = 1,
                                          .x_flags = flags,
                                          .y_flags = flags,
                                          .x_gutter = 30,
                                          .y_gutter = 44,
                                          .x_at_top = true,
                                          .y_at_right = true,
                                          .custom_colors = true,
                                          .label = text,
                                          .grid = grid};
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point sample[] = {{50, 25}};
    assert(cui_bridge_plot_set_points(app, plot, sample, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect outer = bounds(app, plot), area = data_bounds(app, plot);
    assert(area.width == 216 && area.height == 140);
    assert(check_axis_label("M\xc3\xa4r", text, outer, area, true, true) == 1);
    assert(check_axis_label("50", text, outer, area, true, true) == 1);
    assert(check_axis_label("0", text, outer, area, true, true) == 0);
    assert(check_axis_label("Oct", text, outer, area, true, true) == 1);
    assert(check_axis_label("Offscreen", text, outer, area, true, true) == 0);
    assert(check_axis_label("High", text, outer, area, false, true) == 1);
    assert(find_axis_stroke((cui_rect){area.x - .5f, area.y, 1, area.height}, grid) != SIZE_MAX);
    assert(find_axis_stroke((cui_rect){area.x + 53.5f, area.y, 1, area.height}, grid) != SIZE_MAX);
    assert(find_axis_stroke((cui_rect){area.x, area.y + 27.5f, area.width, 1}, grid) != SIZE_MAX);

    assert(cui_bridge_set_visual_size(app, plot, 320, 170) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect expanded = data_bounds(app, plot);
    assert(expanded.width == 276);
    assert(find_axis_stroke((cui_rect){expanded.x + 68.5f, expanded.y, 1, expanded.height}, grid) !=
           SIZE_MAX);
    assert(cui_bridge_set_visual_size(app, plot, 260, 170) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 2, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(check_axis_label("Oct", text, outer, area, true, true) == 0);
    assert(check_axis_label("M\xc3\xa4r", text, outer, area, true, true) == 1);
    assert(find_axis_stroke((cui_rect){area.x - .5f, area.y, 1, area.height}, grid) != SIZE_MAX);
    tap(app, area, 108, 70, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 50, 25, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    assert(!app->event_count);

    config.x.reversed = true;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(check_axis_label("M\xc3\xa4r", text, outer, area, true, true) == 1);
    assert(find_axis_stroke((cui_rect){area.x + 161.5f, area.y, 1, area.height}, grid) != SIZE_MAX);
    assert(check_axis_label("High", text, outer, area, false, true) == 1);

    const cui_bridge_plot_axis_tick_v1 log_ticks[] = {
        {0, "Zero"}, {1, "One"}, {10, "Ten"}, {100, "Hundred"}};
    config.x.kind = CUI_PLOT_LOG10;
    config.x.minimum = 1;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, log_ticks, 4) == CUI_BRIDGE_OK);
    step(app);
    assert(check_axis_label("Ten", text, outer, area, true, true) == 1);
    assert(check_axis_label("Zero", text, outer, area, true, true) == 0);
    assert(find_axis_stroke((cui_rect){area.x + 107.5f, area.y, 1, area.height}, grid) != SIZE_MAX);
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(check_axis_label("10", text, outer, area, true, true) == 1);
    assert(check_axis_label("Ten", text, outer, area, true, true) == 0);
    assert(check_axis_label("High", text, outer, area, false, true) == 1);

    cui_bridge_plot_axis_tick_v1 dense[CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1];
    overlong[CUI_BRIDGE_PLOT_MAX_AXIS_LABEL_BYTES_V1] = 0;
    for (uint32_t i = 0; i < CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1; ++i)
        dense[i] = (cui_bridge_plot_axis_tick_v1){1 + i, i ? "" : overlong};
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, dense,
                                             CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1) == CUI_BRIDGE_OK);
    step(app);
    size_t vertical_grid_count = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 1 && cmd->bounds.h == area.height &&
            same_color(cmd->color, grid))
            ++vertical_grid_count;
    }
    assert(vertical_grid_count == CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1);

    assert(cui_bridge_plot_configure_viewport_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(check_axis_label("High", text, outer, area, false, true) == 0);
    cui_bridge_destroy(app);
}

static void test_category_axes(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const uint32_t x_axis = CUI_BRIDGE_PLOT_X_AXIS_V1, y_axis = CUI_BRIDGE_PLOT_Y_AXIS_V1;
    char north[] = "N\xc3\xb8rth";
    const char *names[] = {north, "Central", ""};
    const char *levels[] = {"Low", "Medium", "High"};
    cui_bridge_plot_categories_v1 bands = {.struct_size = sizeof bands,
                                           .schema_version = 1,
                                           .kind = CUI_BRIDGE_PLOT_CATEGORY_BAND_V1,
                                           .count = 3,
                                           .labels_utf8 = names,
                                           .padding_inner = .2,
                                           .padding_outer = .3};
    const cui_bridge_plot_categories_v1 points = {.struct_size = sizeof points,
                                                  .schema_version = 1,
                                                  .kind = CUI_BRIDGE_PLOT_CATEGORY_POINT_V1,
                                                  .count = 3,
                                                  .labels_utf8 = levels};
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &bands) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_axis_tick_v1 numeric_tick = {50, "Numeric X"};
    assert(cui_bridge_plot_set_axis_ticks_v1(app, plot, x_axis, &numeric_tick, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 2, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    const cui_bridge_plot_scales_v1 numeric = scales(app, plot);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &bands) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &points) == CUI_BRIDGE_OK);
    north[0] = 'X';
    names[1] = "Changed after copy";
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, 2, &bands) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_plot_categories_v1 invalid = bands;
    invalid.count = CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1 + 1;
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &invalid) ==
           CUI_BRIDGE_CAPACITY);
    invalid = bands;
    invalid.padding_outer = 1.6;
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    invalid = points;
    invalid.padding_inner = .1;
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    const char *bad_names[] = {"Valid", "\xc0\x80", "Invalid UTF-8"};
    invalid = bands;
    invalid.labels_utf8 = bad_names;
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &invalid) ==
           CUI_BRIDGE_INVALID_UTF8);

    const uint32_t flags = CUI_BRIDGE_PLOT_AXIS_LABELS_V1 | CUI_BRIDGE_PLOT_AXIS_GRID_V1;
    const cui_color text = {10, 20, 30, 255}, grid = {30, 20, 10, 255};
    const cui_bridge_plot_axes_v1 axes = {.struct_size = sizeof axes,
                                          .schema_version = 1,
                                          .x_flags = flags,
                                          .y_flags = flags,
                                          .x_gutter = 28,
                                          .y_gutter = 56,
                                          .custom_colors = true,
                                          .label = text,
                                          .grid = grid};
    assert(cui_bridge_set_visual_size(app, plot, 280, 190) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point samples[] = {{0, 1}, {1, 0}, {2, 1}, {1.5, 1}, {3, 1}, {1, -1}};
    assert(cui_bridge_plot_set_points(app, plot, samples, sizeof samples / sizeof samples[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect outer = bounds(app, plot);
    cui_bridge_rect area = data_bounds(app, plot);
    const cui_bridge_plot_scales_v1 categories = scales(app, plot);
    assert(categories.x.domain_min == -.5 && categories.x.domain_max == 2.5 &&
           categories.y.domain_min == 0 && categories.y.domain_max == 2 &&
           categories.y.range_start == area.height && categories.y.range_end == 0);
    const float px = .7f / 3 * area.width, py = area.height / 2;
    assert(has_dot(area, px, py) && has_dot(area, .82 * area.width, py));
    unsigned dots = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        dots += cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 6 && cmd->bounds.h == 6;
    }
    assert(dots == 3);
    assert(check_axis_label("N\xc3\xb8rth", text, outer, area, true, false) == 1);
    assert(check_axis_label("Central", text, outer, area, true, false) == 1);
    assert(check_axis_label("2", text, outer, area, true, false) == 0);
    assert(check_axis_label("Numeric X", text, outer, area, true, false) == 0);
    assert(check_axis_label("High", text, outer, area, false, false) == 1);
    assert(find_axis_stroke((cui_rect){area.x + px - .5f, area.y, 1, area.height}, grid) !=
           SIZE_MAX);
    expect_browse_render(app, plot, "Point 1 of 6, X N\xc3\xb8rth, Y Medium", false, false);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, px, py, CUI_POINTER_PEN, 0, 0);
    step(app);
    expect_hover(app, area, "X N\xc3\xb8rth  Y Medium", px, py);
    tap(app, area, px, py, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 0, 1, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    cui_bridge_plot_point unprojected;
    assert(cui_bridge_plot_get_point(app, plot, 3, &unprojected) == CUI_BRIDGE_OK &&
           unprojected.x == 1.5 && unprojected.y == 1);

    scroll(app, area, CUI_MOD_CTRL);
    cui_bridge_plot_scales_v1 zoomed = scales(app, plot);
    assert(zoomed.x.domain_max - zoomed.x.domain_min < 3 &&
           zoomed.y.domain_max - zoomed.y.domain_min < 2);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, plot, 340, 210) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    assert(has_dot(area, .7 / 3 * area.width, area.height / 2));

    tap(app, area, .7f / 3 * area.width, area.height / 2, CUI_POINTER_MOUSE, 0);
    cui_bridge_plot_categories_v1 single = points;
    single.count = 1;
    single.labels_utf8 = NULL;
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &single) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_get_viewport_bounds_v1(app, plot, &area) == CUI_BRIDGE_INVALID_STATE);
    step(app); /* Replacing an axis retires the previous hit/gesture geometry. */
    area = data_bounds(app, plot);
    assert(has_dot(area, area.width / 2, area.height / 2));
    assert(check_axis_label("0", text, bounds(app, plot), area, true, false) == 1);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, NULL) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_plot_scales_v1 restored = scales(app, plot);
    assert(near(restored.x.domain_min, numeric.x.domain_min) &&
           near(restored.x.domain_max, numeric.x.domain_max) && restored.y.domain_max == 2);
    assert(check_axis_label("Numeric X", text, bounds(app, plot), data_bounds(app, plot), true,
                            false) == 1);
    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    assert(scales(app, plot).x.domain_min == 0 && scales(app, plot).x.domain_max == 100);

    config.y.kind = CUI_PLOT_LOG10;
    config.y.minimum = 1;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &points) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    assert(!plot_tooltip_text("Medium"));
    cui_bridge_destroy(app);
}

static void test_bar_picking(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color teal = {21, 148, 127, 255};
    cui_bridge_plot_bars_v1 bars = {.struct_size = sizeof bars,
                                    .schema_version = 1,
                                    .baseline = 10,
                                    .thickness = 20,
                                    .corner_radius = 3,
                                    .fill = teal};
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point samples[] = {{25, 15}, {25, 30}, {75, -25}, {101, 75}, {50, 10}};
    assert(cui_bridge_plot_set_points(app, plot, samples, sizeof samples / sizeof samples[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_OK);
    bars.thickness = NAN;
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    const cui_rect second = {area.x + 40, area.y + 40, 20, 40};
    size_t bar = find_axis_stroke(second, teal);
    assert(bar != SIZE_MAX && rendered.commands[bar].radius == 3);
    assert(find_axis_stroke((cui_rect){area.x + 140, area.y + 80, 20, 20}, teal) != SIZE_MAX);
    assert(find_axis_stroke((cui_rect){area.x + 192, area.y, 8, 80}, teal) != SIZE_MAX);
    assert(!has_dot(area, 50, 40));

    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 50, 75, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(plot_tooltip_text("X 25  Y 30"));
    tap(app, area, 50, 75, CUI_POINTER_TOUCH, 42);
    tap(app, area, 196, 50, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 25, 30, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    expect_point(app, plot, 3, 101, 75, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 3);
    assert(!app->event_count);
    tap(app, area, 39, 50, CUI_POINTER_MOUSE, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_DOWN, 50, 75, CUI_POINTER_MOUSE, 0, 0);
    queue_pointer(app, area, CUI_EVENT_POINTER_UP, 195, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);

    const cui_id id = bridge_node(app, plot)->id;
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, 0, false);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point_source(app, plot, 1, 25, 30, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    assert(!app->event_count);

    tap(app, area, 50, 75, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_plot_set_bars_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 25, 30, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    assert(has_dot(area, 50, 40) && !app->event_count);
    tap(app, area, 50, 75, CUI_POINTER_MOUSE, 0);
    step(app);
    cui_bridge_destroy(app);
}

static void test_bar_band_and_log_scales(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color blue = {30, 50, 170, 255};
    const uint32_t x_axis = CUI_BRIDGE_PLOT_X_AXIS_V1, y_axis = CUI_BRIDGE_PLOT_Y_AXIS_V1;
    cui_bridge_plot_bars_v1 bars = {.struct_size = sizeof bars, .schema_version = 1, .fill = blue};
    cui_bridge_plot_categories_v1 bands = {.struct_size = sizeof bands,
                                           .schema_version = 1,
                                           .kind = CUI_BRIDGE_PLOT_CATEGORY_BAND_V1,
                                           .count = 4,
                                           .padding_inner = .2,
                                           .padding_outer = .3};
    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.zoom_y = false;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, x_axis, &bands) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &bands) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_bridge_plot_point columns[] = {{0, 25}, {1, 35}, {2.5, 40}};
    assert(cui_bridge_plot_set_points(app, plot, columns, sizeof columns / sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    assert(find_axis_stroke((cui_rect){area.x + 15, area.y + 50, 40, 50}, blue) != SIZE_MAX);
    assert(cui_bridge_set_visual_size(app, plot, 400, 100) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    assert(find_axis_stroke((cui_rect){area.x + 30, area.y + 50, 80, 50}, blue) != SIZE_MAX);
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 2, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(find_axis_stroke((cui_rect){area.x, area.y + 50, 20, 50}, blue) != SIZE_MAX);

    bars.horizontal = true;
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_INVALID_ARGUMENT);
    config.x.reversed = true;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &bands) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point rows[] = {{25, 0}, {20, 1}, {-30, 2}};
    assert(cui_bridge_plot_set_points(app, plot, rows, sizeof rows / sizeof rows[0]) ==
           CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    assert(find_axis_stroke((cui_rect){area.x + 300, area.y + 72.5f, 100, 20}, blue) != SIZE_MAX);

    config.x.kind = CUI_PLOT_LOG10;
    config.x.minimum = 1;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(scales(app, plot).x.kind == CUI_PLOT_LINEAR && scales(app, plot).y.domain_min == -.5);
    bars.baseline = 1;
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, y_axis, &bands) == CUI_BRIDGE_OK);
    step(app);
    const float left = 400 * (1 - (float)log10(25) / 2);
    assert(find_axis_stroke((cui_rect){area.x + left, area.y + 72.5f, 400 - left, 20}, blue) !=
           SIZE_MAX);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(has_dot(area, 25, 0));
    cui_bridge_destroy(app);
}

static cui_color plot_pixel(cui_bridge_rect area, int x, int y) {
    unsigned width, height;
    const unsigned char *pixels = cui_software_pixels(software, &width, &height);
    x += (int)area.x;
    y += (int)area.y;
    assert(x >= 0 && y >= 0 && (unsigned)x < width && (unsigned)y < height);
    const unsigned char *p = pixels + 4 * ((size_t)y * width + (unsigned)x);
    return (cui_color){p[0], p[1], p[2], p[3]};
}

static void render_plot_pixels(void) {
    /* This fixture has no font provider. Retain the real paint and clips. */
    cui_draw_command *commands = malloc(rendered.count * sizeof *commands);
    assert(commands);
    cui_draw_list shapes = rendered;
    shapes.commands = commands;
    shapes.count = 0;
    for (size_t i = 0; i < rendered.count; ++i)
        if (rendered.commands[i].type != CUI_DRAW_TEXT)
            commands[shapes.count++] = rendered.commands[i];
    assert(cui_software_render(software, &shapes, (cui_color){0, 0, 0, 255}));
    free(commands);
}

static bool same_plot_rgb(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static void test_connected_line(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color red = {255, 0, 0, 255};
    cui_bridge_plot_connected_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .stroke = red,
        .stroke_width = 4,
    };
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.zoom_y = false;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .y_flags = CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
    };
    assert(cui_bridge_plot_configure_axes_v1(app, plot, &axes) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point crossing[] = {{-10, 25}, {110, 25}};
    assert(cui_bridge_plot_set_points(app, plot, crossing, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    style.stroke_width = NAN;
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 4) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    for (int x = 0; x < (int)area.width; ++x)
        assert(same_plot_rgb(plot_pixel(area, x, 50), red));
    assert(!same_plot_rgb(plot_pixel(area, -1, 50), red));
    assert(!same_plot_rgb(plot_pixel(area, (int)area.width, 50), red));
    tap(app, area, 70, 50, CUI_POINTER_TOUCH, 42);
    step(app); /* Stroke pixels alone have no source point. */
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 20, 0, 2, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 70, 50), red));

    assert(cui_bridge_plot_reset_viewport_v1(app, plot) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point samples[] = {{25, 10}, {50, 25}, {75, 35}};
    assert(cui_bridge_plot_set_points(app, plot, samples, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, area.width / 2, 50, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(plot_tooltip_text("X 50  Y 25"));
    tap(app, area, area.width / 2, 50, CUI_POINTER_TOUCH, 42);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 50, 25, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(!app->event_count);
    tap(app, area, area.width / 2, 50, CUI_POINTER_TOUCH, 42);
    const cui_bridge_plot_point moved[] = {{10, 10}, {20, 20}, {30, 30}};
    assert(cui_bridge_plot_set_points(app, plot, moved, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 50, 25, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(!app->event_count);

    const cui_id id = bridge_node(app, plot)->id;
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, 0, false);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point_source(app, plot, 1, 20, 20, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    assert(!app->event_count);
    cui_bridge_destroy(app);
}

static void test_connected_area(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color red = {255, 0, 0, 255};
    const cui_color blue = {0, 0, 255, 128};
    const cui_color surface = app->theme.surface;
    cui_bridge_plot_viewport_v1 config = configuration();
    const cui_bridge_plot_connected_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .area = true,
        .baseline = 25,
        .stroke = red,
        .fill = blue,
    };
    const cui_bridge_plot_point samples[] = {{-50, 100}, {50, 25}, {150, -50}};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, samples, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point revisits[] = {{0, 10}, {60, 35}, {25, 20}};
    assert(cui_bridge_plot_set_points(app, plot, revisits, 3) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_plot_point point;
    assert(cui_bridge_plot_get_point(app, plot, 2, &point) == CUI_BRIDGE_OK && point.x == 150);
    step(app);
    cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    const cui_color blended = plot_pixel(area, 40, 30);
    assert(!same_plot_rgb(blended, surface) && !same_plot_rgb(blended, blue));
    assert(same_plot_rgb(plot_pixel(area, 0, 30), blended));
    assert(same_plot_rgb(plot_pixel(area, 40, 70), surface));
    assert(same_plot_rgb(plot_pixel(area, 160, 70), blended));
    assert(same_plot_rgb(plot_pixel(area, 160, 30), surface));
    assert(same_plot_rgb(plot_pixel(area, 199, 70), blended));
    assert(same_plot_rgb(plot_pixel(area, 100, 50), red)); /* Stroke above the fill. */
    assert(!has_dot(area, 100, 50));
    config.x.reversed = true;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, plot, 300, 160) == CUI_BRIDGE_OK);
    step(app);
    area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 60, 110), blended));
    assert(same_plot_rgb(plot_pixel(area, 240, 110), surface));
    assert(same_plot_rgb(plot_pixel(area, 240, 50), blended));

    const cui_bridge_plot_point steps[] = {{2, 10}, {1, 35}, {0, 15}};
    const cui_bridge_plot_categories_v1 categories = {.struct_size = sizeof categories,
                                                      .schema_version = 1,
                                                      .kind = CUI_BRIDGE_PLOT_CATEGORY_POINT_V1,
                                                      .count = 3};
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, CUI_BRIDGE_PLOT_Y_AXIS_V1,
                                                  &categories) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1,
                                                  &categories) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, steps, 3) == CUI_BRIDGE_OK);
    cui_bridge_plot_connected_v1 stepped = style;
    stepped.curve = CUI_PLOT_CURVE_STEP_AFTER;
    stepped.show_dots = true;
    assert(cui_bridge_plot_set_connected_v1(app, plot, &stepped) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 65, 128), red));
    assert(same_plot_rgb(plot_pixel(area, 149, 105), red));
    assert(same_plot_rgb(plot_pixel(area, 210, 48), red));
    assert(same_plot_rgb(plot_pixel(area, 65, 105), blended));
    assert(same_plot_rgb(plot_pixel(area, 210, 65), blended));
    assert(has_dot(area, 150, 48));

    config.y.kind = CUI_PLOT_LOG10;
    config.y.minimum = 1;
    config.y.maximum = 100;
    cui_bridge_plot_connected_v1 invalid = stepped;
    invalid.baseline = 0;
    assert(cui_bridge_plot_set_connected_v1(app, plot, &invalid) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(scales(app, plot).x.domain_max == 2);
    assert(cui_bridge_plot_set_connected_v1(app, plot, &stepped) == CUI_BRIDGE_OK);

    assert(cui_bridge_plot_set_bars_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 65, 128), red));
    const cui_bridge_plot_bars_v1 bars = {.struct_size = sizeof bars, .schema_version = 1};
    assert(cui_bridge_plot_set_bars_v1(app, plot, &bars) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_connected_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(!same_plot_rgb(plot_pixel(area, 65, 128), red));
    assert(!has_dot(area, 150, 48));
    cui_bridge_destroy(app);
}

static void test_connected_natural_line(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color red = {255, 0, 0, 255};
    const cui_color surface = app->theme.surface;
    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.zoom_y = false;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_point samples[] = {{0, 0}, {25, 40}, {75, 40}, {100, 0}};
    assert(cui_bridge_plot_set_points(app, plot, samples, 4) == CUI_BRIDGE_OK);
    cui_bridge_plot_connected_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .stroke_width = 4,
        .stroke = red,
    };
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 4) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 100, 20), red));
    assert(same_plot_rgb(plot_pixel(area, 100, 10), surface));

    style.curve = CUI_PLOT_CURVE_NATURAL;
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 100, 10), red));
    assert(same_plot_rgb(plot_pixel(area, 100, 20), surface));
    assert(!has_dot(area, 50, 20));
    tap(app, area, 100, 10, CUI_POINTER_TOUCH, 42);
    step(app); /* An interpolated point has no source record. */
    tap(app, area, 50, 20, CUI_POINTER_TOUCH, 42);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 1, 25, 40, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(!app->event_count);

    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 4, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 0, 11), red));
    assert(same_plot_rgb(plot_pixel(area, 100, 10), red));
    assert(same_plot_rgb(plot_pixel(area, 199, 11), red));
    assert(!same_plot_rgb(plot_pixel(area, 200, 11), red));

    const cui_bridge_plot_point wide[] = {{-16384, 25}, {16384, 25}};
    assert(cui_bridge_plot_set_points(app, plot, wide, 2) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 0, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 199, 50), red));

    /* A near-horizontal projected chord needs no subdivisions even when
     * the two finite endpoints fall many orders of magnitude outside. */
    config.x.maximum = 1e-40;
    const cui_bridge_plot_point diagonal[] = {{-1, 10}, {1, 40}};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, diagonal, 2) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 0, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 199, 50), red));
    cui_bridge_destroy(app);
}

static void test_connected_natural_fold(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color surface = app->theme.surface;
    cui_bridge_plot_viewport_v1 config = configuration();
    config.navigation.zoom_y = false;
    const cui_bridge_plot_connected_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .curve = CUI_PLOT_CURVE_NATURAL,
        .area = true,
        .baseline = 25,
        .stroke_width = .5f,
        .fill = {0, 0, 255, 128},
        .stroke = {255, 0, 0, 255},
    };
    const cui_bridge_plot_point samples[] = {{0, 10}, {49, 10}, {50, 40}, {100, 40}};
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, samples, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    const cui_color blended = plot_pixel(area, 40, 65);
    assert(!same_plot_rgb(blended, surface) && !same_plot_rgb(blended, style.fill));
    assert(same_plot_rgb(plot_pixel(area, 160, 35), blended));

    /* At x=97.5 the folded curve crosses y≈22, 45, 80. The baseline
     * closes at 50. Fill only between paired crossings, once each. */
    assert(same_plot_rgb(plot_pixel(area, 97, 30), blended));
    assert(same_plot_rgb(plot_pixel(area, 97, 47), surface));
    assert(same_plot_rgb(plot_pixel(area, 97, 65), blended));
    assert(same_plot_rgb(plot_pixel(area, 97, 90), surface));
    /* At x=101.5 the middle crossing has moved below the baseline. */
    assert(same_plot_rgb(plot_pixel(area, 101, 35), blended));
    assert(same_plot_rgb(plot_pixel(area, 101, 54), surface));
    assert(same_plot_rgb(plot_pixel(area, 101, 68), blended));

    config.x.reversed = true;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 102, 30), blended));
    assert(same_plot_rgb(plot_pixel(area, 102, 47), surface));
    assert(same_plot_rgb(plot_pixel(area, 102, 65), blended));
    assert(cui_bridge_plot_transform_viewport_v1(app, plot, 0, 0, 8, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 119, 30), blended));
    assert(same_plot_rgb(plot_pixel(area, 119, 47), surface));
    assert(same_plot_rgb(plot_pixel(area, 119, 65), blended));
    assert(same_plot_rgb(plot_pixel(area, 0, 35), blended));
    assert(same_plot_rgb(plot_pixel(area, 199, 65), blended));
    assert(!same_plot_rgb(plot_pixel(area, 200, 65), blended));
    cui_bridge_destroy(app);
}

static void test_connected_missing_segments(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    const cui_color red = {255, 0, 0, 255};
    cui_bridge_plot_viewport_v1 config = configuration();
    config.y.kind = CUI_PLOT_LOG10;
    config.y.minimum = 1;
    config.y.maximum = 100;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    cui_bridge_plot_connected_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .area = true,
        .baseline = 1,
        .stroke = red,
    };
    const cui_bridge_plot_point samples[] = {{10, 10}, {30, 10}, {50, 0}, {70, 10}, {90, 10}};
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, samples, 5) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 40, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 160, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 100, 50), app->theme.surface));
    assert(same_plot_rgb(plot_pixel(area, 100, 75), app->theme.surface));
    style.curve = CUI_PLOT_CURVE_NATURAL;
    assert(cui_bridge_plot_set_connected_v1(app, plot, &style) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 40, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 160, 50), red));
    assert(same_plot_rgb(plot_pixel(area, 100, 50), app->theme.surface));
    assert(same_plot_rgb(plot_pixel(area, 100, 75), app->theme.surface));
    assert(cui_bridge_plot_set_points(app, plot, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 40, 50), app->theme.surface));
    cui_bridge_destroy(app);
}

static void expect_series_activation(cui_bridge_app *app, cui_bridge_node plot, uint8_t series,
                                     uint16_t key, double x, double y, uint8_t source,
                                     uint8_t pointer, uint16_t event_index) {
    cui_bridge_collection_notification_v1 out;
    uint32_t needed, selection;
    const uint64_t mask =
        CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2 | CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2;
    assert(cui_bridge_poll_collection_notification_v2(app, sizeof out, mask, &out, NULL, 0, &needed,
                                                      NULL, 0, &selection,
                                                      NULL) == CUI_BRIDGE_CAPACITY);
    assert(needed == 1 && selection == 0);
    char text[1] = {'!'};
    assert(cui_bridge_poll_collection_notification_v2(app, sizeof out, mask, &out, text,
                                                      sizeof text, &needed, NULL, 0, &selection,
                                                      NULL) == CUI_BRIDGE_OK);
    assert(!text[0] && needed == 1);
    const cui_bridge_notification_v1 *event = &out.notification;
    assert(event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event->node_kind == CUI_BRIDGE_PLOT &&
           event->payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_SERIES_ACTIVATION &&
           event->node.slot == plot.slot && event->node.generation == plot.generation &&
           (event->flags & CUI_BRIDGE_NOTIFY_HAS_FRAME));
    const cui_bridge_plot_series_activation_notice_v1 hit = event->payload.plot_series_activation;
    assert(hit.series_key == series && hit.point_key == key && hit.x == x && hit.y == y);
    assert(hit.source == source && hit.pointer_type == pointer && hit.event_index == event_index);
    assert(hit.flags == (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(!app->event_count);
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node plot;
    cui_bridge_plot_tooltip_info_v1 datum;
    uint16_t point_key;
    uint8_t series_key;
    unsigned calls;
} series_tooltip_probe;

static bool test_series_tooltip(const cui_bridge_plot_series_tooltip_info_v1 *hit,
                                cui_chart_tooltip_builder *builder, void *user) {
    series_tooltip_probe *probe = user;
    ++probe->calls;
    probe->series_key = hit->series_key;
    probe->point_key = hit->point_key;
    probe->datum = hit->datum;
    assert(cui_bridge_plot_set_series_visible_v1(probe->app, probe->plot, hit->series_key, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    return cui_bridge_chart_tooltip_set_title_v1(builder, cui_string(hit->series_label_utf8));
}

static void test_plot_series(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    cui_bridge_node plot = create_plot(app, root);
    cui_bridge_plot_viewport_v1 config = configuration();
    const cui_color blue = {10, 70, 180, 255}, red = {220, 20, 45, 255};
    const cui_color orange = {240, 98, 30, 255}, green = {60, 170, 55, 255};
    cui_bridge_plot_bars_v1 bars = {
        .struct_size = sizeof bars,
        .schema_version = 1,
        .thickness = 18,
        .fill = blue,
    };
    const cui_bridge_plot_connected_v1 line = {
        .struct_size = sizeof line,
        .schema_version = 1,
        .stroke_width = 4,
        .stroke = red,
    };
    const cui_bridge_plot_connected_v1 filled = {
        .struct_size = sizeof filled,
        .schema_version = 1,
        .curve = CUI_PLOT_CURVE_NATURAL,
        .area = true,
        .baseline = 40,
        .fill = green,
    };
    const cui_bridge_plot_series_point_v1 volume[] = {{{25, 35}, 40000}};
    const cui_bridge_plot_series_point_v1 rates[] = {{{50, 15}, 601}, {{95, 15}, 602}};
    cui_bridge_plot_series_point_v1 observations[] = {{{25, 25}, 501}, {{85, 10}, 502}};
    cui_bridge_plot_series_point_v1 thresholds[] = {{{65, 48}, 501}, {{95, 48}, 502}};
    char observations_title[] = "Observations";
    cui_bridge_plot_series_v1 series[] = {
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 7,
         .label_utf8 = "Volume",
         .points = volume,
         .count = 1,
         .bars = &bars},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 6,
         .label_utf8 = "Rate",
         .points = rates,
         .count = 2,
         .connected = &line},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 220,
         .label_utf8 = observations_title,
         .points = observations,
         .count = 2,
         .dot_fill = orange},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 3,
         .label_utf8 = "Threshold",
         .points = thresholds,
         .count = 2,
         .connected = &filled},
    };
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_points(app, plot, NULL, 0) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_set_bars_v1(app, plot, NULL) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_set_connected_v1(app, plot, NULL) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_point_navigation_v1(app, plot, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 65), blue));
    assert(same_plot_rgb(plot_pixel(area, 50, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 150, 70), red));
    assert(same_plot_rgb(plot_pixel(area, 155, 10), green));

    /* A rejected refresh leaves the previous copied series and paint intact. */
    const uint8_t saved_key = series[2].key;
    series[2].key = series[0].key;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_INVALID_ARGUMENT);
    series[2].key = saved_key;
    observations[1].key = observations[0].key;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_INVALID_ARGUMENT);
    observations[1].key = 502;
    const uint32_t total = series[2].count;
    series[2].count = CUI_BRIDGE_PLOT_MAX_SERIES_POINTS_V1;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_CAPACITY);
    series[2].count = total;
    config.y.kind = CUI_PLOT_LOG10;
    config.y.minimum = 1;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(scales(app, plot).y.domain_min == 0 && scales(app, plot).y.kind == CUI_PLOT_LINEAR);
    const cui_bridge_plot_categories_v1 categories = {.struct_size = sizeof categories,
                                                      .schema_version = 1,
                                                      .kind = CUI_BRIDGE_PLOT_CATEGORY_POINT_V1,
                                                      .count = 3};
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, CUI_BRIDGE_PLOT_Y_AXIS_V1,
                                                  &categories) == CUI_BRIDGE_INVALID_ARGUMENT);

    series_tooltip_probe probe = {.app = app, .plot = plot};
    const cui_bridge_plot_series_tooltip_v1 tip = {
        .struct_size = sizeof tip,
        .schema_version = 1,
        .build = test_series_tooltip,
        .user = &probe,
    };
    assert(cui_bridge_plot_set_series_tooltip_v1(app, plot, &tip) == CUI_BRIDGE_OK);
    observations_title[0] = '!';
    observations[0].point.y = 5;
    bars.fill = red;
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 50, 50, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(probe.calls == 1 && probe.series_key == 220 && probe.point_key == 501);
    assert(probe.datum.point_index == 0 && probe.datum.point.y == 25 &&
           probe.datum.pointer_type == CUI_POINTER_PEN && plot_tooltip_text("Observations"));

    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 220, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 220, 501, 25, 25, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 50), blue));
    assert(cui_bridge_plot_set_series_tooltip_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 50, 50, CUI_POINTER_MOUSE, 0, 0);
    step(app);
    assert(plot_tooltip_text("Volume  ·  X 25  Y 35"));
    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 7, 40000, 25, 35, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);

    const cui_id id = plot_id(app, plot);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_END, 0, false);
    plot_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, 0, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 3, 502, 95, 48, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    expect_browse_render(app, plot, "Threshold, Point 2 of 2, X 95, Y 48", true, true);

    /* Reordering the series and reversing the point order keeps the key. */
    const cui_bridge_plot_series_v1 first = series[0];
    series[0] = series[3];
    series[3] = first;
    const cui_bridge_plot_series_point_v1 origin = thresholds[0];
    thresholds[0] = thresholds[1];
    thresholds[0].point.y = 46;
    thresholds[1] = origin;
    series[2].hidden = true;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 4) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app); /* Old keyboard geometry is retired during refresh. */
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 3, 502, 95, 46,
                             CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 0);
    expect_browse_render(app, plot, "Threshold, Point 1 of 2, X 95, Y 46", true, true);

    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 3, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_browse_render(app, plot, "Rate, Point 1 of 2, X 50, Y 15", true, true);
    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_plot_set_series_v1(app, plot, NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event old;
    assert(cui_bridge_poll_event(app, &old) == CUI_BRIDGE_EMPTY && !app->event_count);
    const cui_bridge_plot_point legacy[] = {{25, 25}};
    assert(cui_bridge_plot_set_points(app, plot, legacy, 1) == CUI_BRIDGE_OK);
    step(app);
    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_point(app, plot, 0, 25, 25, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    cui_bridge_destroy(app);
}

static void test_grouped_plot_series(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    const cui_bridge_node plot = create_plot(app, root);
    cui_bridge_plot_viewport_v1 config = configuration();
    const cui_color blue = {10, 70, 180, 255}, orange = {240, 98, 30, 255};
    const cui_color surface = app->theme.surface;
    const cui_bridge_plot_series_point_v1 first[] = {{{0, 20}, 11}, {{1, 25}, 12}};
    const cui_bridge_plot_series_point_v1 second[] = {{{0, 35}, 21}};
    cui_bridge_plot_bars_v1 left = {
        .struct_size = sizeof left,
        .schema_version = 1,
        .fill = blue,
    };
    cui_bridge_plot_bars_v1 right = left;
    right.fill = orange;
    const cui_bridge_plot_series_v1 series[] = {
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 1,
         .points = first,
         .count = 2,
         .bars = &left},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 2,
         .points = second,
         .count = 1,
         .bars = &right},
        {.struct_size = sizeof series[0], .schema_version = 1, .key = 3, .bars = &left},
    };
    const cui_bridge_plot_categories_v1 categories = {
        .struct_size = sizeof categories,
        .schema_version = 1,
        .kind = CUI_BRIDGE_PLOT_CATEGORY_BAND_V1,
        .count = 2,
    };
    cui_bridge_plot_bar_layout_v1 layout = {.struct_size = sizeof layout,
                                            .schema_version = 1,
                                            .mode = CUI_BRIDGE_PLOT_BARS_GROUPED_V1,
                                            .gap_fraction = .2f};
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, &layout) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1,
                                                  &categories) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 4) == CUI_BRIDGE_OK);
    /* A failed edit leaves the copied layout and series unchanged. */
    layout.gap_fraction = NAN;
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    right.thickness = 10;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 3) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 25, 75), blue));
    assert(same_plot_rgb(plot_pixel(area, 75, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 50, 75), surface));
    assert(same_plot_rgb(plot_pixel(area, 125, 75), blue));
    assert(same_plot_rgb(plot_pixel(area, 175, 75), surface));

    tap(app, area, 75, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 2, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 2, 21, 0, 35, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 75, 75), blue));
    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 2, 1) == CUI_BRIDGE_OK);
    assert(scales(app, plot).x.domain_min == -.5 && scales(app, plot).x.domain_max == 1.5);

    assert(cui_bridge_plot_transform_viewport_v1(app, plot, -65, 0, 1, (cui_plot_point){.5, .5}) ==
           CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 10, 55), orange));
    assert(same_plot_rgb(plot_pixel(area, 35, 55), surface));
    config.x.reversed = true;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_axis_categories_v1(app, plot, CUI_BRIDGE_PLOT_X_AXIS_V1,
                                                  &categories) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 175, 75), blue));
    assert(same_plot_rgb(plot_pixel(area, 125, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 150, 75), surface));
    cui_bridge_destroy(app);
}

static void test_stacked_plot_series(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root, 0);
    const cui_bridge_node plot = create_plot(app, root);
    cui_bridge_plot_viewport_v1 config = configuration();
    const cui_color blue = {10, 70, 180, 255}, orange = {240, 98, 30, 255};
    const cui_color surface = app->theme.surface;
    cui_bridge_plot_series_point_v1 first[] = {{{25, 15}, 11}, {{75, 25}, 12}};
    cui_bridge_plot_series_point_v1 second[] = {
        {{75, -10}, 22},
        {{25, 10}, 21},
        {{50, 20}, 23},
    };
    cui_bridge_plot_bars_v1 base = {
        .struct_size = sizeof base,
        .schema_version = 1,
        .baseline = 5,
        .thickness = 18,
        .fill = blue,
    };
    cui_bridge_plot_bars_v1 top = base;
    top.fill = orange;
    cui_bridge_plot_series_v1 series[] = {
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 1,
         .points = first,
         .count = 2,
         .bars = &base},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 2,
         .label_utf8 = "Second",
         .points = second,
         .count = 3,
         .bars = &top},
    };
    const cui_bridge_plot_bar_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = 1,
        .mode = CUI_BRIDGE_PLOT_BARS_STACKED_V1,
    };
    series_tooltip_probe probe = {.app = app, .plot = plot};
    const cui_bridge_plot_series_tooltip_v1 tip = {
        .struct_size = sizeof tip,
        .schema_version = 1,
        .build = test_series_tooltip,
        .user = &probe,
    };
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_series_tooltip_v1(app, plot, &tip) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_hover_radius_v1(app, plot, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_capture_activation_v1(app, plot, 4) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect area = data_bounds(app, plot);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 75), blue));
    assert(same_plot_rgb(plot_pixel(area, 50, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 100, 75), orange));
    assert(same_plot_rgb(plot_pixel(area, 150, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 150, 70), blue));

    queue_pointer(app, area, CUI_EVENT_POINTER_MOVE, 50, 50, CUI_POINTER_PEN, 0, 0);
    step(app);
    assert(probe.calls == 1 && probe.series_key == 2 && probe.point_key == 21);
    assert(probe.datum.point.x == 25 && probe.datum.point.y == 10 && plot_tooltip_text("Second"));
    tap(app, area, 50, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 2, 21, 25, 10, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 50), surface));
    assert(same_plot_rgb(plot_pixel(area, 50, 80), orange));
    assert(cui_bridge_plot_set_series_visible_v1(app, plot, 1, 1) == CUI_BRIDGE_OK);
    top.baseline = 1;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    top.baseline = 5;
    second[1].point.x = 75;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 50), orange));
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, NULL) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 50), surface));
    assert(same_plot_rgb(plot_pixel(area, 50, 85), orange));

    /* On a horizontal log axis, only project sums with valid endpoints. */
    config.x.kind = CUI_PLOT_LOG10;
    config.x.minimum = 1;
    assert(cui_bridge_plot_configure_viewport_v1(app, plot, &config) == CUI_BRIDGE_OK);
    const cui_bridge_plot_series_point_v1 low[] = {{{9, 25}, 11}, {{9, 40}, 12}};
    const cui_bridge_plot_series_point_v1 high[] = {{{90, 25}, 21}, {{-20, 40}, 22}};
    base.horizontal = top.horizontal = true;
    base.baseline = top.baseline = 1;
    series[0].points = low;
    series[1].points = high;
    series[1].count = 2;
    assert(cui_bridge_plot_set_series_v1(app, plot, series, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_plot_set_bar_layout_v1(app, plot, &layout) == CUI_BRIDGE_OK);
    step(app);
    render_plot_pixels();
    assert(same_plot_rgb(plot_pixel(area, 50, 50), blue));
    assert(same_plot_rgb(plot_pixel(area, 150, 50), orange));
    assert(same_plot_rgb(plot_pixel(area, 50, 20), blue));
    assert(same_plot_rgb(plot_pixel(area, 150, 20), surface));
    tap(app, area, 150, 50, CUI_POINTER_TOUCH, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_activation(app, plot, 2, 21, 90, 25, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                             CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    cui_bridge_destroy(app);
}

int main(void) {
    test_projection_and_owner_actions();
    test_input_and_retirement();
    test_omitted_plot_requires_new_gesture();
    test_pick_order_and_ownership();
    test_pick_geometry_and_capacity();
    test_numeric_axes_share_the_viewport();
    test_scoped_axis_typography();
    test_point_navigation();
    test_point_navigation_queue_capacity();
    test_authored_axis_ticks();
    test_category_axes();
    test_bar_picking();
    test_bar_band_and_log_scales();
    test_connected_line();
    test_connected_area();
    test_connected_natural_line();
    test_connected_natural_fold();
    test_connected_missing_segments();
    test_plot_series();
    test_grouped_plot_series();
    test_stacked_plot_series();
    test_current_hover();
    test_custom_hover_tooltip();
    test_full_tooltip_budget();
    return 0;
}
