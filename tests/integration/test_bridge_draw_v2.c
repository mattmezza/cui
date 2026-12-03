/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_bridge_draw_v2.h"
#include "cui/cui_software.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
#include <SDL3/SDL.h>
#endif

enum { WIDTH = 480, HEIGHT = 320 };

static cui_bridge_app *create(cui_bridge_backend backend, const char *font) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = backend,
                                        .width = WIDTH,
                                        .height = HEIGHT,
                                        .title_utf8 = "Retained Draw V2",
                                        .font_path_utf8 = font};
    const cui_bridge_window_options hidden = {
        .struct_size = sizeof hidden, .version = 1, .initially_hidden = 1};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create_with_window_options(
        &options, backend == CUI_BRIDGE_BACKEND_SDL ? &hidden : NULL, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node mount_button(cui_bridge_app *app, const char *label) {
    cui_bridge_node root, button;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "save", &button) == CUI_BRIDGE_OK);
    if (label)
        assert(cui_bridge_set_text(app, button, label) == CUI_BRIDGE_OK);
    const cui_bridge_button_paint_v1 paint = {.struct_size = sizeof paint,
                                              .schema_version = 1,
                                              .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1,
                                              .background_rgba = 0x2864b4ff};
    assert(cui_bridge_button_set_paint_v1(app, button, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                          &paint) == CUI_BRIDGE_OK);
    return button;
}

static cui_bridge_rect button_bounds(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, button, &bounds) == CUI_BRIDGE_OK);
    assert(bounds.width > 0 && bounds.height > 0);
    return bounds;
}

static void click_bounds(cui_bridge_app *app, cui_bridge_rect bounds) {
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void click(cui_bridge_app *app, cui_bridge_node button) {
    click_bounds(app, button_bounds(app, button));
}

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    uint32_t required;
    char text[1];
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static uint64_t expect_click(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK);
    assert(event.node.slot == button.slot && event.node.generation == button.generation);
    expect_empty(app);
    return event.frame_sequence;
}

static void test_software(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node button = mount_button(app, NULL);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options,
                                          .support = support.draw,
                                          .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    assert(cui_bridge_set_sdl_draw_v2(app, 1) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint64_t frame = expect_click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, button);

    cui_frame_v2_options invalid = options;
    invalid.required_features |= UINT64_C(1) << 63;
    cui_draw_list_v2 list = {.count = 42};
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!list.commands && !list.count && !list.abi_version);
    expect_empty(app);
    invalid = options;
    invalid.command_bytes = 1;
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_CAPACITY);
    assert(!list.commands && !list.count && !list.abi_version);
    expect_empty(app);

    assert(cui_bridge_step_draw_v2(app, .016f, &options, &list) == CUI_BRIDGE_OK);
    assert(list.commands && list.count && list.abi_version == CUI_DRAW_ABI_V2);
    assert(list.required_features == CUI_DRAW_V2_FEATURE_BACKGROUNDS);
    assert(list.width == WIDTH && list.height == HEIGHT);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, &support.defaults) ==
           CUI_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, &support.defaults) ==
           CUI_OK);
    assert(expect_click(app, button) == frame + 2);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, WIDTH - 1, HEIGHT - 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    cui_bridge_rect r = button_bounds(app, button);
    const unsigned char *center =
        pixels + ((unsigned)(r.y + r.height / 2) * WIDTH + (unsigned)(r.x + r.width / 2)) * 4;
    assert(center[0] == 40 && center[1] == 100 && center[2] == 180 && center[3] == 255);
    assert(cui_bridge_step_draw_v2(app, 0, NULL, &list) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!list.commands && !list.count);

    click(app, button);
    invalid = options;
    invalid.command_bytes = sizeof(cui_draw_command_v2);
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_CAPACITY);
    assert(!list.commands && !list.count);
    assert(expect_click(app, button) == frame + 5);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    expect_empty(app);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static cui_bridge_node add_node(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                                const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_background gradient(void) {
    cui_background gradient;
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){{1, 0, 0, 1}, 0},
                                      (cui_background_stop){{0, 0, 1, 1}, 1}, &gradient));
    return gradient;
}

static const cui_background_draw_v2 *fill_at(cui_bridge_app *app, cui_bridge_node button,
                                             const cui_draw_list_v2 *list) {
    cui_bridge_rect box = button_bounds(app, button);
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command_v2 *command = &list->commands[i];
        if (command->kind != CUI_DRAW_V2_BACKGROUND)
            continue;
        const cui_background_draw_v2 *fill = &command->payload.background;
        if (fabsf(fill->bounds.x - box.x) < .02f && fabsf(fill->bounds.y - box.y) < .02f &&
            fabsf(fill->bounds.w - box.width) < .02f && fabsf(fill->bounds.h - box.height) < .02f)
            return fill;
    }
    return NULL;
}

static void test_button_backgrounds(void) {
    const uint32_t normal = CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1;
    const uint32_t selected = CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1;
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node standalone = add_node(app, root, CUI_BRIDGE_BUTTON, "standalone");
    cui_bridge_node group = add_node(app, root, CUI_BRIDGE_BUTTON_GROUP, "group");
    cui_bridge_node left = add_node(app, group, CUI_BRIDGE_BUTTON, "left");
    cui_bridge_node right = add_node(app, group, CUI_BRIDGE_BUTTON, "right");
    cui_background brush = gradient();
    cui_background red, green, transparent;
    assert(cui_background_make_solid((cui_background_color){1, 0, 0, 1}, &red));
    assert(cui_background_make_solid((cui_background_color){0, 1, 0, 1}, &green));
    assert(cui_background_make_solid((cui_background_color){0}, &transparent));
    assert(cui_bridge_button_set_background_v1(app, standalone, normal, &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_background_v1(app, group, normal, &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_background_v1(app, group, selected, &green) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_background_v1(app, left, normal, &transparent) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_background_v1(app, right, selected, &red) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                                                    NULL, 0) == CUI_BRIDGE_OK);
    const cui_bridge_button_paint_v1 corners = {.struct_size = sizeof corners,
                                                .schema_version = 1,
                                                .fields = CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1,
                                                .radius = 8};
    assert(cui_bridge_button_group_set_paint_v1(app, group, normal, &corners) == CUI_BRIDGE_OK);
    brush.angle_degrees = -1;
    assert(cui_bridge_button_set_background_v1(app, standalone, normal, &brush) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_button_group_set_background_v1(app, group, 63, &red) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_button_set_background_v1(app, group, normal, &red) ==
           CUI_BRIDGE_INVALID_STATE);

    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options,
                                          .support = support.draw,
                                          .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *fill = fill_at(app, standalone, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR && fill->brush.angle_degrees == 90);
    fill = fill_at(app, left, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.a == 0);
    assert(fill->radii.top_left == 8 && fill->radii.top_right == 0);
    fill = fill_at(app, right, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR && fill->radii.top_left == 0 &&
           fill->radii.top_right == 8);
    assert(cui_software_render_v2(renderer, &list, (cui_color){255, 255, 255, 255}, NULL) ==
           CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    const cui_rect box = fill->bounds;
    const unsigned char *first =
        pixels + ((unsigned)(box.y + box.h / 2) * WIDTH + (unsigned)(box.x + box.w / 4)) * 4;
    const unsigned char *last =
        pixels + ((unsigned)(box.y + box.h / 2) * WIDTH + (unsigned)(box.x + box.w * .75f)) * 4;
    assert(first[0] > first[2] && last[2] > last[0]);

    click(app, right);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, right, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.r == 1);
    cui_bridge_event activation;
    assert(cui_bridge_poll_event(app, &activation) == CUI_BRIDGE_OK);
    assert(activation.type == CUI_BRIDGE_EVENT_CLICK && activation.node.slot == right.slot);
    cui_bridge_button_group_notification_v1 change;
    uint32_t text_required, selected_required;
    char text[1];
    cui_bridge_node picked;
    assert(cui_bridge_poll_button_group_notification_v1(
               app, sizeof change, CUI_BRIDGE_VALUE_SELECTION_V1, &change, text, sizeof text,
               &text_required, &picked, 1, &selected_required) == CUI_BRIDGE_OK);
    assert(change.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           change.notification.node.slot == group.slot);
    assert(activation.frame_sequence == change.notification.frame_sequence &&
           selected_required == 1 && picked.slot == right.slot);
    expect_empty(app);
    assert(cui_bridge_button_set_background_v1(app, right, selected, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, right, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.g == 1);
    assert(cui_bridge_button_set_background_v1(app, left, normal, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, left, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR);
    expect_empty(app);

    assert(cui_bridge_button_set_background_v1(app, standalone, CUI_BRIDGE_BUTTON_PAINT_HOVER_V1,
                                               &green) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_background_v1(app, standalone, CUI_BRIDGE_BUTTON_PAINT_ACTIVE_V1,
                                               &red) == CUI_BRIDGE_OK);
    cui_bridge_rect bounds = button_bounds(app, standalone);
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, standalone, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.g == 1);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, standalone, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.r == 1);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    expect_click(app, standalone);
    assert(cui_bridge_button_set_background_v1(app, standalone, CUI_BRIDGE_BUTTON_PAINT_DISABLED_V1,
                                               &transparent) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, standalone, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    click(app, standalone);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, standalone, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_SOLID && fill->brush.solid.a == 0);
    expect_empty(app);
    cui_frame_v2_options without_brushes = options;
    without_brushes.required_features = 0;
    assert(cui_bridge_step_draw_v2(app, 0, &without_brushes, &list) == CUI_BRIDGE_OK);
    assert(!fill_at(app, standalone, &list) && !fill_at(app, left, &list));
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static void test_action_backgrounds(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node dialog = add_node(app, root, CUI_BRIDGE_DIALOG, "dialog");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer;
    assert(cui_bridge_dialog_slot_create_v1(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer",
                                            &footer) == CUI_BRIDGE_OK);
    cui_bridge_node confirm = add_node(app, footer, CUI_BRIDGE_BUTTON, "confirm");
    assert(cui_bridge_dialog_set_action_v1(app, confirm, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    cui_background brush = gradient();
    assert(cui_bridge_button_set_background_v1(app, confirm, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                               &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options,
                                          .support = support.draw,
                                          .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *fill = fill_at(app, confirm, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR);
    click(app, confirm);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 action, close;
    uint32_t required;
    char text[1];
    const uint32_t mask = CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof action, mask, &action, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof close, mask, &close, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(action.legacy.type == CUI_BRIDGE_EVENT_CLICK && action.node.slot == confirm.slot &&
           action.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION &&
           action.payload.dialog_action.role == CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1);
    assert(close.legacy.type == CUI_BRIDGE_EVENT_CLOSE && close.node.slot == dialog.slot &&
           close.legacy.value == CUI_BRIDGE_SURFACE_ACCEPTED);
    assert(action.frame_sequence == close.frame_sequence);
    expect_empty(app);

    const cui_bridge_dialog_config_v1 guarded = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1 |
                                                          CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof guarded, &guarded) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    click(app, confirm);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof action, mask, &action, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(action.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION);
    cui_bridge_collection_notification_v1 request;
    uint32_t selected_count, open;
    assert(cui_bridge_poll_collection_notification_v2(
               app, sizeof request, CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2, &request, text,
               sizeof text, &required, NULL, 0, &selected_count, NULL) == CUI_BRIDGE_OK);
    assert(request.notification.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS &&
           request.notification.frame_sequence == action.frame_sequence &&
           request.notification.payload.dialog_dismiss.event_index ==
               action.payload.dialog_action.event_index);
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && open);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof close, mask, &close, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(close.legacy.type == CUI_BRIDGE_EVENT_CLOSE && close.node.slot == dialog.slot &&
           close.legacy.value == CUI_BRIDGE_SURFACE_ACCEPTED);
    expect_empty(app);

    cui_bridge_node card = add_node(app, root, CUI_BRIDGE_NOTIFICATION, "card");
    cui_bridge_node review;
    assert(cui_bridge_notification_action_create_v1(app, card, "review", &review) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_background_v1(app, review, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                               &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &options, &list) == CUI_BRIDGE_OK);
    fill = fill_at(app, review, &list);
    assert(fill && fill->brush.kind == CUI_BACKGROUND_LINEAR);
    click(app, review);
    assert(cui_bridge_step_draw_v2(app, .016f, &options, &list) == CUI_BRIDGE_OK);
    expect_click(app, review);
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && open);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static const cui_background_draw_v2 *linear_fill(const cui_draw_list_v2 *list, float angle) {
    const cui_background_draw_v2 *match = NULL;
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command_v2 *command = &list->commands[i];
        if (command->kind == CUI_DRAW_V2_BACKGROUND &&
            command->payload.background.brush.kind == CUI_BACKGROUND_LINEAR &&
            command->payload.background.brush.angle_degrees == angle) {
            assert(!match);
            match = &command->payload.background;
        }
    }
    return match;
}

static void expect_boolean_change(cui_bridge_app *app, cui_bridge_node control,
                                  cui_bridge_kind kind, uint32_t checked, bool framed) {
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof notice, &notice, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node_kind == (uint32_t)kind &&
           notice.node.slot == control.slot && notice.node.generation == control.generation &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN &&
           notice.payload.boolean_value == checked && (notice.frame_sequence != 0) == framed);
    uint32_t actual;
    assert(cui_bridge_get_checked(app, control, &actual) == CUI_BRIDGE_OK && actual == checked);
    expect_empty(app);
}

static void test_radio_backgrounds(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node single = add_node(app, root, CUI_BRIDGE_RADIO, "Single");
    cui_bridge_node group = add_node(app, root, CUI_BRIDGE_RADIO_GROUP, "Delivery");
    cui_bridge_node standard = add_node(app, group, CUI_BRIDGE_ITEM, "Standard");
    cui_bridge_node priority = add_node(app, group, CUI_BRIDGE_ITEM, "Priority");
    assert(cui_bridge_set_selected(app, group, standard) == CUI_BRIDGE_OK);
    cui_background paint = gradient();
    assert(cui_bridge_radio_group_set_background_v1(app, group, CUI_STATE_BACKGROUND_SELECTED,
                                                    &paint) == CUI_BRIDGE_OK);
    paint.angle_degrees = 130;
    assert(cui_bridge_radio_set_background_v1(app, priority, CUI_STATE_BACKGROUND_SELECTED,
                                              &paint) == CUI_BRIDGE_OK);
    paint.angle_degrees = 170;
    assert(cui_bridge_radio_set_background_v1(app, single, CUI_STATE_BACKGROUND_NORMAL, &paint) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_radio_set_background_v1(app, group, CUI_STATE_BACKGROUND_NORMAL, &paint) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90) && linear_fill(&list, 170) && !linear_fill(&list, 130));
    click(app, priority);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 130) && linear_fill(&list, 170) && !linear_fill(&list, 90));
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.node.slot == group.slot &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
           event.payload.selected.slot == priority.slot);
    expect_empty(app);
    assert(cui_bridge_radio_set_background_v1(app, priority, CUI_STATE_BACKGROUND_SELECTED, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 130) && linear_fill(&list, 90));
    expect_empty(app);
    click(app, single);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.node.slot == single.slot &&
           legacy.checked);
    expect_empty(app);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static void test_progress_backgrounds(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node progress = add_node(app, root, CUI_BRIDGE_PROGRESS, "download");
    cui_background fill = gradient(), track = fill;
    track.angle_degrees = 180;
    assert(cui_bridge_progress_set_background_v1(app, progress, CUI_BRIDGE_PROGRESS_TRACK_V1,
                                                 &track) == CUI_BRIDGE_OK);
    assert(cui_bridge_progress_set_background_v1(app, progress, CUI_BRIDGE_PROGRESS_FILL_V1,
                                                 &fill) == CUI_BRIDGE_OK);
    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_ANIMATED_V1, .4f) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_ANIMATED_V1, 61) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_value(app, progress, .25) == CUI_BRIDGE_OK);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *paint = linear_fill(&list, 90);
    assert(paint && paint->bounds.w == 40 && linear_fill(&list, 180));
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    assert(cui_bridge_set_value(app, progress, .75) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && paint->bounds.w == 40);
    assert(cui_bridge_step_draw_v2(app, .2f, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && paint->bounds.w > 40 && paint->bounds.w < 120);
    double target;
    assert(cui_bridge_get_value(app, progress, &target) == CUI_BRIDGE_OK && target == .75);
    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_ANIMATED_V1, .8f) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && paint->bounds.w == 120);

    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_INDETERMINATE_V1,
                                             0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .25f, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && fabsf(paint->bounds.w - 20) < .01f);
    assert(cui_bridge_progress_set_background_v1(app, progress, CUI_BRIDGE_PROGRESS_TRACK_V1,
                                                 NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .5f, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && fabsf(paint->bounds.w - 60) < .01f && !linear_fill(&list, 180));

    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_IMMEDIATE_V1, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && paint->bounds.w == 120);
    expect_empty(app);
    assert(cui_bridge_progress_set_motion_v1(app, progress, CUI_BRIDGE_PROGRESS_ANIMATED_V1, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, progress) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = add_node(app, root, CUI_BRIDGE_PROGRESS, "replacement");
    assert(replacement.slot == progress.slot && replacement.generation != progress.generation);
    assert(cui_bridge_set_value(app, replacement, .25) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK &&
           !linear_fill(&list, 90));
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static void test_slider_backgrounds(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node slider;
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    const cui_bridge_slider_config_v1 config = {.struct_size = sizeof config,
                                                .schema_version = 1,
                                                .flags = CUI_BRIDGE_SLIDER_REQUESTS |
                                                         CUI_BRIDGE_SLIDER_REDUCED_MOTION,
                                                .domain = {0, 100, 1, CUI_BRIDGE_SLIDER_LINEAR, 0},
                                                .rem = 16,
                                                .length = 200};
    const cui_bridge_slider_value_v1 value = {CUI_BRIDGE_SLIDER_RANGE, 0, 25, 75};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_model_create_v1(app, root, "delivery", sizeof config, &config,
                                             sizeof value, &value, &slider) == CUI_BRIDGE_OK);
    cui_slider_palette palette, aurora = {0};
    for (size_t i = 0; i < cui_slider_palette_preset_count(); ++i) {
        assert(cui_slider_palette_preset_get(i, &palette));
        assert(cui_bridge_slider_set_palette_v1(app, slider, &palette) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
        cui_str name = cui_slider_palette_preset_name(i);
        if (name.length == 12 && !memcmp(name.data, "Aurora Light", name.length))
            aurora = palette;
    }
    assert(aurora.thumb.kind == CUI_SLIDER_BRUSH_LINEAR);
    palette = aurora;
    palette.bar = (cui_slider_palette_color){1, 0, 0, 1};
    palette.ring = (cui_slider_palette_color){0, 1, 0, 1};
    assert(cui_bridge_slider_set_palette_v1(app, root, &palette) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_slider_set_palette_v1(app, slider, &palette) == CUI_BRIDGE_OK);
    palette.bar.r = NAN;
    palette.thumb.kind = CUI_SLIDER_BRUSH_SOLID;
    assert(cui_bridge_slider_set_palette_v1(app, slider, &palette) == CUI_BRIDGE_INVALID_ARGUMENT);

    cui_background fill = gradient(), thumb = fill;
    thumb.angle_degrees = 150;
    assert(cui_bridge_slider_set_background_v1(app, slider, CUI_BRIDGE_SLIDER_FILL,
                                               CUI_STATE_BACKGROUND_NORMAL,
                                               &fill) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_set_background_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                               CUI_STATE_BACKGROUND_NORMAL,
                                               &thumb) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_set_background_v1(app, slider, CUI_BRIDGE_SLIDER_ROOT,
                                               CUI_STATE_BACKGROUND_NORMAL,
                                               &thumb) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_slider_set_background_v1(app, slider, CUI_BRIDGE_SLIDER_FILL,
                                               CUI_STATE_BACKGROUND_SELECTED,
                                               &thumb) == CUI_BRIDGE_INVALID_ARGUMENT);

    const cui_bridge_shadow_target_v1 shadow_target = {sizeof shadow_target, 1,
                                                       CUI_BRIDGE_SHADOW_END_THUMB, 0};
    const cui_bridge_box_shadows_v1 shadows = {
        .struct_size = sizeof shadows,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 4, .sigma = 2, .rgba = 0x123456ff}},
    };
    assert(cui_bridge_set_target_box_shadows_v1(app, slider, sizeof shadow_target, &shadow_target,
                                                sizeof shadows, &shadows) == CUI_BRIDGE_OK);

    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *source_thumb = linear_fill(&list, 180);
    const cui_background_draw_v2 *end_thumb = linear_fill(&list, 150);
    assert(linear_fill(&list, 90) && end_thumb && source_thumb);
    unsigned end_shadows = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind != CUI_DRAW_DROP_SHADOW)
            continue;
        const cui_draw_command *shadow = &command->payload.legacy;
        if (shadow->shadow.layer.color.r != 0x12)
            continue;
        assert(!memcmp(&shadow->shadow.caster, &end_thumb->bounds, sizeof end_thumb->bounds));
        ++end_shadows;
    }
    assert(end_shadows == 1);
    assert(source_thumb->brush.model == CUI_BACKGROUND_SOURCE_038 &&
           source_thumb->brush.space == CUI_BACKGROUND_SRGB);
    cui_rect thumb_rect = source_thumb->bounds;
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    const unsigned thumb_x = (unsigned)(thumb_rect.x + thumb_rect.w / 2);
    const unsigned thumb_top = (unsigned)(thumb_rect.y + 2);
    const unsigned thumb_bottom = (unsigned)(thumb_rect.y + thumb_rect.h - 3);
    assert(thumb_bottom > thumb_top && pixels[(thumb_top * WIDTH + thumb_x) * 4] !=
                                           pixels[(thumb_bottom * WIDTH + thumb_x) * 4]);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, (float)thumb_x,
                                    (float)thumb_top) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    bool green_ring = false;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].kind == CUI_DRAW_BORDER) {
            const cui_color c = list.commands[i].payload.legacy.color;
            green_ring |= c.r == 0 && c.g == 255 && c.b == 0 && c.a == 128;
        }
    assert(green_ring);

    cui_frame_v2_options unstyled = frame;
    unstyled.required_features = 0;
    assert(cui_bridge_step_draw_v2(app, 0, &unstyled, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 180));
    bool solid_thumb = false, red_track = false;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind != CUI_DRAW_RECT)
            continue;
        const cui_draw_command *draw = &command->payload.legacy;
        const cui_color c = draw->color;
        red_track |= c.r == 255 && c.g == 0 && c.b == 0 && c.a == 51;
        if (draw->bounds.x == thumb_rect.x && draw->bounds.y == thumb_rect.y &&
            draw->bounds.w == thumb_rect.w && draw->bounds.h == thumb_rect.h) {
            solid_thumb |= draw->color.r == 255 && draw->color.g == 255 && draw->color.b == 255 &&
                           draw->color.a == 255; /* First stop of the owned gradient. */
        }
    }
    assert(solid_thumb && red_track);
    cui_frame_v2_options limited = frame;
    limited.support.max_backgrounds = 1;
    assert(cui_bridge_step_draw_v2(app, 0, &limited, &list) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(!list.commands && !list.count);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK &&
           linear_fill(&list, 180)); /* The first-stop frame did not change the palette. */
    cui_bridge_rect track;
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_TRACK, &track) ==
           CUI_BRIDGE_OK);
    float x = track.x + track.width * .85f, y = track.y + track.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    cui_bridge_slider_request_v1 request, update = {0};
    const uint32_t phases[] = {CUI_BRIDGE_SLIDER_BEGIN, CUI_BRIDGE_SLIDER_UPDATE,
                               CUI_BRIDGE_SLIDER_UPDATE, CUI_BRIDGE_SLIDER_COMMIT};
    for (size_t i = 0; i < sizeof phases / sizeof phases[0]; ++i) {
        assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
        assert(request.phase == phases[i]);
        if (request.phase == CUI_BRIDGE_SLIDER_UPDATE)
            update = request;
    }
    assert(update.requested.end == 85 && update.current.end == 75);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_slider_set_background_v1(app, slider, CUI_BRIDGE_SLIDER_FILL,
                                               CUI_STATE_BACKGROUND_NORMAL, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_set_palette_v1(app, slider, &aurora) == CUI_BRIDGE_OK);
    assert(cui_bridge_accept_slider_request_v1(app, sizeof update.receipt, &update.receipt,
                                               sizeof update.requested,
                                               &update.requested) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90) && linear_fill(&list, 150) && linear_fill(&list, 180));
    assert(cui_bridge_set_disabled(app, slider, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK &&
           !linear_fill(&list, 150) && !linear_fill(&list, 180));
    assert(cui_bridge_set_disabled(app, slider, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_slider_set_palette_v1(app, slider, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK &&
           linear_fill(&list, 150) && !linear_fill(&list, 180));
    expect_empty(app);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static void test_toggle_backgrounds(void) {
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node toggle = add_node(app, root, CUI_BRIDGE_TOGGLE, "Pin");
    const uint32_t outline = CUI_BRIDGE_TOGGLE_OUTLINE_V1;
    const uint32_t ring = CUI_BRIDGE_TOGGLE_FOCUS_RING_V1;
    const uint32_t none = CUI_BRIDGE_TOGGLE_FOCUS_NONE_V1;
    assert(cui_bridge_toggle_set_appearance_v1(app, root, outline, ring) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_toggle_set_appearance_v1(app, toggle, outline, ring) == CUI_BRIDGE_OK);
    assert(cui_bridge_toggle_set_appearance_v1(app, toggle, 3, none) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    cui_background brush = gradient();
    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_NORMAL, &brush) ==
           CUI_BRIDGE_OK);
    brush.angle_degrees = 130;
    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_FOCUSED, &brush) ==
           CUI_BRIDGE_OK);
    brush.angle_degrees = 170;
    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_SELECTED,
                                               &brush) == CUI_BRIDGE_OK);
    brush.kind = (cui_background_kind)88;
    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_NORMAL, &brush) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *paint = linear_fill(&list, 90);
    assert(paint && !linear_fill(&list, 130));
    assert(cui_software_render_v2(renderer, &list, (cui_color){255, 255, 255, 255}, NULL) ==
           CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    const unsigned y = (unsigned)(paint->bounds.y + paint->bounds.h / 2);
    const unsigned x = (unsigned)(paint->bounds.x + paint->bounds.w * .8f);
    assert(x < WIDTH && y < HEIGHT);
    const unsigned char *pixel = pixels + (y * WIDTH + x) * 4;
    assert(pixel[2] > 150 && pixel[0] < 90);
    bool has_outline = false;
    for (size_t i = 0; i < list.count; ++i)
        has_outline |= list.commands[i].kind == CUI_DRAW_BORDER;
    assert(has_outline);
    expect_empty(app);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90) && linear_fill(&list, 130));
    assert(cui_bridge_toggle_set_appearance_v1(app, toggle, outline, none) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90) && !linear_fill(&list, 130));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90) && linear_fill(&list, 170));
    expect_boolean_change(app, toggle, CUI_BRIDGE_TOGGLE, 1, true);

    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_SELECTED, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90) && !linear_fill(&list, 170));
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, toggle) == CUI_BRIDGE_OK);

    cui_bridge_node table = add_node(app, root, CUI_BRIDGE_DATA_TABLE, "Inbox");
    const char *const columns[] = {"Pin"};
    const char *const cells[] = {"Report"};
    const uint32_t key = 11;
    assert(cui_bridge_data_table_set_keyed(app, table, columns, 1, cells, &key, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 240, 150) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_boolean_create_v1(app, table, key, 0, CUI_BRIDGE_TOGGLE,
                                                        "Pin report", &toggle) == CUI_BRIDGE_OK);
    brush = gradient();
    assert(cui_bridge_toggle_set_background_v1(app, toggle, CUI_STATE_BACKGROUND_SELECTED,
                                               &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90));
    click(app, toggle);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    paint = linear_fill(&list, 90);
    assert(paint && fabsf(paint->bounds.w - button_bounds(app, toggle).width) < .01f);
    expect_boolean_change(app, toggle, CUI_BRIDGE_TOGGLE, 1, true);
    assert(cui_bridge_data_table_set_loading_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &frame, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90));
    expect_empty(app);
    cui_bridge_destroy(app);
    cui_software_destroy(renderer);
}

static void test_switch_backgrounds(void) {
    const uint32_t track = CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1;
    const uint32_t thumb = CUI_BRIDGE_SWITCH_BACKGROUND_THUMB_V1;
    const uint32_t normal = CUI_STATE_BACKGROUND_NORMAL;
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    cui_frame_v2_options options = {.size = sizeof options,
                                    .support = support.draw,
                                    .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node control = add_node(app, root, CUI_BRIDGE_SWITCH, "Alerts");
    cui_background brush = gradient();
    assert(cui_bridge_switch_set_background_v1(app, control, track, normal, &brush) ==
           CUI_BRIDGE_OK);
    brush.angle_degrees = 125;
    assert(cui_bridge_switch_set_background_v1(app, control, thumb, normal, &brush) ==
           CUI_BRIDGE_OK);
    brush.angle_degrees = 180;
    assert(cui_bridge_switch_set_background_v1(app, control, track, CUI_STATE_BACKGROUND_SELECTED,
                                               &brush) == CUI_BRIDGE_OK);
    brush.angle_degrees = -1;
    assert(cui_bridge_switch_set_background_v1(app, control, track, normal, &brush) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_switch_set_background_v1(app, control, 2, normal, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_switch_set_background_v1(app, control, thumb, 6, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_switch_set_background_v1(app, root, track, normal, NULL) ==
           CUI_BRIDGE_INVALID_STATE);

    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    const cui_background_draw_v2 *rail = linear_fill(&list, 90), *knob = linear_fill(&list, 125);
    assert(rail && knob && !linear_fill(&list, 180));
    assert(knob->bounds.x >= rail->bounds.x && knob->bounds.w < rail->bounds.w &&
           knob->bounds.y > rail->bounds.y && knob->bounds.h < rail->bounds.h);
    assert(cui_software_render_v2(renderer, &list, (cui_color){255, 255, 255, 255}, NULL) ==
           CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    const unsigned char *sample =
        pixels + ((unsigned)(rail->bounds.y + rail->bounds.h / 2) * WIDTH +
                  (unsigned)(rail->bounds.x + rail->bounds.w * .8f)) *
                     4;
    assert(sample[2] > 150 && sample[0] < 90);
    expect_empty(app);

    click(app, control);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 180) && linear_fill(&list, 125) && !linear_fill(&list, 90));
    expect_boolean_change(app, control, CUI_BRIDGE_SWITCH, 1, true);
    assert(cui_bridge_set_disabled(app, control, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 180) && !linear_fill(&list, 125));
    click(app, control);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, control, 0) == CUI_BRIDGE_OK);

    cui_frame_v2_options fallback = options;
    fallback.required_features = 0;
    assert(cui_bridge_step_draw_v2(app, 0, &fallback, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 180) && !linear_fill(&list, 125));
    assert(cui_bridge_switch_set_background_v1(app, control, track, CUI_STATE_BACKGROUND_SELECTED,
                                               NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_switch_set_background_v1(app, control, track, normal, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90) && !linear_fill(&list, 180) && linear_fill(&list, 125));
    click(app, control);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_boolean_change(app, control, CUI_BRIDGE_SWITCH, 0, true);
    assert(cui_bridge_switch_set_background_v1(app, control, thumb, normal, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 125));
    assert(cui_bridge_node_remove(app, control) == CUI_BRIDGE_OK);
    assert(cui_bridge_switch_set_background_v1(app, control, track, normal, NULL) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
    cui_software_destroy(renderer);
}

static void test_nested_boolean_backgrounds(cui_bridge_kind kind) {
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options,
                                          .support = support.draw,
                                          .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    const cui_background brush = gradient();
    cui_draw_list_v2 list;
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node settings = add_node(app, root, CUI_BRIDGE_SETTINGS, "Settings");
    cui_bridge_node page = add_node(app, settings, CUI_BRIDGE_ITEM, "Workspaces");
    cui_bridge_node group = add_node(app, page, CUI_BRIDGE_ITEM, "Notifications");
    cui_bridge_node control = add_node(app, group, kind, "Updates");
    if (kind == CUI_BRIDGE_SWITCH) {
        assert(cui_bridge_switch_set_background_v1(
                   app, control, CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1, CUI_STATE_BACKGROUND_NORMAL,
                   &brush) == CUI_BRIDGE_OK);
    } else {
        assert(cui_bridge_checkbox_set_background_v1(app, control, CUI_STATE_BACKGROUND_NORMAL,
                                                     &brush) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    uint32_t active, mounted;
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) == CUI_BRIDGE_OK &&
           active && mounted == 1);
    cui_bridge_rect rect;
    assert(cui_bridge_settings_field_bounds(app, settings, control, &rect) == CUI_BRIDGE_OK);
    click_bounds(app, rect);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    expect_boolean_change(app, control, kind, 1, true);
    assert(cui_bridge_settings_reset_page(app, settings, page) == CUI_BRIDGE_OK);
    expect_boolean_change(app, control, kind, 0, false);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    expect_empty(app);
    assert(cui_bridge_node_remove(app, settings) == CUI_BRIDGE_OK);

    cui_bridge_node table = add_node(app, root, CUI_BRIDGE_DATA_TABLE, "Inbox");
    const char *const columns[] = {"Watch"};
    const char *const cells[] = {"Report"};
    const uint32_t key = 11;
    assert(cui_bridge_data_table_set_keyed(app, table, columns, 1, cells, &key, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 240, 150) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_boolean_create_v1(app, table, key, 0, kind, "Watch",
                                                        &control) == CUI_BRIDGE_OK);
    if (kind == CUI_BRIDGE_SWITCH) {
        assert(cui_bridge_switch_set_background_v1(
                   app, control, CUI_BRIDGE_SWITCH_BACKGROUND_THUMB_V1, CUI_STATE_BACKGROUND_NORMAL,
                   &brush) == CUI_BRIDGE_OK);
    } else {
        assert(cui_bridge_checkbox_set_background_v1(app, control, CUI_STATE_BACKGROUND_NORMAL,
                                                     &brush) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    click(app, control);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    expect_boolean_change(app, control, kind, 1, true);
    assert(cui_bridge_data_table_set_loading_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(!linear_fill(&list, 90));
    assert(cui_bridge_data_table_set_loading_v1(app, table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(linear_fill(&list, 90));
    expect_empty(app);
    cui_bridge_destroy(app);
    cui_software_destroy(renderer);
}

static const cui_draw_command *find_title(const cui_draw_list_v2 *list, const char *name) {
    const size_t length = strlen(name);
    for (size_t i = 0; i < list->count; ++i) {
        if (list->commands[i].kind != CUI_DRAW_TEXT)
            continue;
        const cui_draw_command *command = &list->commands[i].payload.legacy;
        if (command->text.length == length && !memcmp(command->text.data, name, length))
            return command;
    }
    assert(!"Missing Command title");
    return NULL;
}

static void test_command_title_gradients(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    const cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node command = add_node(app, root, CUI_BRIDGE_COMMAND, "actions");
    const cui_bridge_node review = add_node(app, command, CUI_BRIDGE_ITEM, "review");
    const cui_bridge_node copy = add_node(app, command, CUI_BRIDGE_ITEM, "copy");
    const cui_bridge_node archive = add_node(app, command, CUI_BRIDGE_ITEM, "archive");
    assert(cui_bridge_set_text(app, review, "Review draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, copy, "Copy link") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, archive, "Archive") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, archive, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, command, review) == CUI_BRIDGE_OK);
    cui_bridge_text_gradient_v1 style = {
        .struct_size = sizeof style,
        .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
        .stop_count = 2,
        .x1 = 1,
        .stops = {{0, 0xe12659ff}, {1, 0x205cdfff}},
    };
    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, root, CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1, &style) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, command, CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1, &style) == CUI_BRIDGE_OK);
    style.stops[0].color_rgba = 0x2e799aff;
    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, command, CUI_BRIDGE_COMMAND_TEXT_SELECTED_V1, &style) == CUI_BRIDGE_OK);
    style.stop_count = 1;
    assert(cui_bridge_command_set_result_text_gradient_v1(app, command,
                                                          CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1,
                                                          &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options, .support = support.draw};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    const cui_draw_command *title = find_title(&list, "Review draft");
    assert(title->text_paint.kind == CUI_TEXT_PAINT_LINEAR &&
           title->text_paint.stops[0].color.r == 0x2e);
    title = find_title(&list, "Copy link");
    assert(title->text_paint.kind == CUI_TEXT_PAINT_LINEAR &&
           title->text_paint.stops[0].color.r == 0xe1);
    assert(find_title(&list, "Archive")->text_paint.kind == CUI_TEXT_PAINT_SOLID);
    expect_empty(app);

    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, command, CUI_BRIDGE_COMMAND_TEXT_SELECTED_V1, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, command, copy) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(find_title(&list, "Review draft")->text_paint.kind == CUI_TEXT_PAINT_LINEAR);
    assert(find_title(&list, "Copy link")->text_paint.kind == CUI_TEXT_PAINT_SOLID);
    expect_empty(app);

    style.stop_count = 2;
    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, command, CUI_BRIDGE_COMMAND_TEXT_DISABLED_V1, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    title = find_title(&list, "Review draft");
    assert(title->text_paint.kind == CUI_TEXT_PAINT_LINEAR &&
           title->text_paint.stops[0].color.r == 0x2e);
    title = find_title(&list, "Copy link");
    assert(title->text_paint.kind == CUI_TEXT_PAINT_LINEAR &&
           title->text_paint.stops[0].color.r == 0x2e);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, command) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_result_text_gradient_v1(
               app, command, CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1, NULL) == CUI_BRIDGE_STALE_HANDLE);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
static cui_bridge_node mount_gradient_heading(cui_bridge_app *app, cui_bridge_node root,
                                              const char *text) {
    cui_bridge_node heading = add_node(app, root, CUI_BRIDGE_LABEL, "heading");
    assert(cui_bridge_set_text(app, heading, text) == CUI_BRIDGE_OK);
    const cui_bridge_text_gradient_v1 gradient = {
        .struct_size = sizeof gradient,
        .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
        .anchor = CUI_BRIDGE_TEXT_GRADIENT_LINE_V1,
        .stop_count = 2,
        .x1 = 1,
        .stops = {{0, 0xff0000ff}, {1, 0x0000ffff}},
    };
    assert(cui_bridge_label_set_text_gradient_v1(app, heading, &gradient) == CUI_BRIDGE_OK);
    return heading;
}

static void test_gradient_heading_pixels(const char *path) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .font_size = 64,
        .color_rgba = 0xddddddff,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    const cui_bridge_node heading = mount_gradient_heading(app, root, "M");
    cui_font *font = cui_font_open(path);
    assert(font);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, font);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options, .support = support.draw};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    size_t red = 0, blue = 0;
    for (size_t i = 0; i < WIDTH * HEIGHT * 4; i += 4) {
        red += pixels[i] > pixels[i + 2] + 20;
        blue += pixels[i + 2] > pixels[i] + 20;
    }
    assert(red > 20 && blue > 20);
    assert(cui_bridge_label_set_text_gradient_v1(app, heading, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    pixels = cui_software_pixels(renderer, NULL, NULL);
    bool solid_ink = false;
    for (size_t i = 0; i < WIDTH * HEIGHT * 4; i += 4) {
        assert(abs((int)pixels[i] - pixels[i + 2]) < 20);
        solid_ink |= pixels[i] > 20;
    }
    assert(solid_ink);
    expect_empty(app);
    cui_software_destroy(renderer);
    cui_font_close(font);
    cui_bridge_destroy(app);
}

static void test_sdl(const char *font) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_SDL, font);
    cui_bridge_node button = mount_button(app, "Save changes");
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    const cui_frame_v2_options external = {.size = sizeof external};
    cui_draw_list_v2 list = {0};
    assert(cui_bridge_step_draw_v2(app, 0, &external, &list) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(!list.commands);
    assert(cui_bridge_set_sdl_draw_v2(app, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_background brush = gradient();
    assert(cui_bridge_button_set_background_v1(app, button, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                               &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_sdl_draw_v2(app, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint32_t visible = 1;
    assert(cui_bridge_get_window_visible(app, &visible) == CUI_BRIDGE_OK && !visible);

    int count;
    SDL_Window **windows = SDL_GetWindows(&count);
    assert(windows && count == 1);
    SDL_Renderer *renderer = SDL_GetRenderer(windows[0]);
    SDL_free(windows);
    assert(renderer);
    SDL_Texture *target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 8, 8);
    assert(target && SDL_SetRenderTarget(renderer, target));
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    expect_empty(app);
    assert(SDL_SetRenderTarget(renderer, NULL));
    SDL_DestroyTexture(target);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint64_t frame = expect_click(app, button);
    assert(cui_bridge_set_sdl_draw_v2(app, 0) == CUI_BRIDGE_OK);
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(expect_click(app, button) == frame + 1);
    cui_bridge_destroy(app);

    app = create(CUI_BRIDGE_BACKEND_SDL, font);
    cui_bridge_node root = add_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    mount_gradient_heading(app, root, "Workspace alerts");
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_node control = add_node(app, root, CUI_BRIDGE_SWITCH, "Alerts");
    assert(cui_bridge_switch_set_background_v1(app, control, CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1,
                                               CUI_STATE_BACKGROUND_SELECTED,
                                               &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_sdl_draw_v2(app, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, control);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_boolean_change(app, control, CUI_BRIDGE_SWITCH, 1, true);

    cui_bridge_node group = add_node(app, root, CUI_BRIDGE_RADIO_GROUP, "Delivery");
    cui_bridge_node standard = add_node(app, group, CUI_BRIDGE_ITEM, "Standard");
    cui_bridge_node priority = add_node(app, group, CUI_BRIDGE_ITEM, "Priority");
    assert(cui_bridge_set_selected(app, group, standard) == CUI_BRIDGE_OK);
    assert(cui_bridge_radio_group_set_background_v1(app, group, CUI_STATE_BACKGROUND_SELECTED,
                                                    &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, priority);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 choice;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof choice, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &choice, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(choice.kind == CUI_BRIDGE_NOTIFY_CHANGE && choice.node.slot == group.slot &&
           choice.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
           choice.payload.selected.slot == priority.slot);
    expect_empty(app);
    cui_bridge_destroy(app);
}
#endif

int main(int argc, char **argv) {
    if (argc == 1) {
        test_software();
        test_button_backgrounds();
        test_action_backgrounds();
        test_radio_backgrounds();
        test_slider_backgrounds();
        test_progress_backgrounds();
        test_toggle_backgrounds();
        test_switch_backgrounds();
        test_nested_boolean_backgrounds(CUI_BRIDGE_SWITCH);
        test_nested_boolean_backgrounds(CUI_BRIDGE_CHECKBOX);
        test_command_title_gradients();
    }
#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
    else {
        test_gradient_heading_pixels(argv[1]);
        test_sdl(argv[1]);
    }
#else
    (void)argv;
#endif
    return 0;
}
