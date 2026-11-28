/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

static cui_bridge_input_layout_v1 input_layout(void) {
    return (cui_bridge_input_layout_v1){.struct_size = sizeof(cui_bridge_input_layout_v1),
                                        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                        .width = 180,
                                        .design_size = CUI_BRIDGE_SIZE_XS,
                                        .flags = CUI_BRIDGE_INPUT_READONLY_V1,
                                        .text_align = CUI_BRIDGE_INPUT_ALIGN_CENTER_V1};
}

static cui_bridge_app *new_app(void) {
    cui_bridge_status status;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 640,
                                  .height = 400};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static const cui_draw_command *drawn_text(cui_bridge_app *app, const char *text) {
    assert(cui_begin_frame(app->ui, app->width, app->height, .016f));
    bridge_render_node(app, app->root);
    cui_draw_list list = cui_end_frame(app->ui);
    assert(cui_last_error(app->ui) == CUI_OK);
    size_t length = strlen(text);
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == length &&
            !memcmp(command->text.data, text, length))
            return command;
    }
    return NULL;
}

static bool readonly(cui_bridge_app *app, cui_bridge_node node) {
    const cui_id id = app->nodes[node.slot].id;
    size_t count = 0;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == id) {
            assert(semantics[i].role == CUI_ROLE_TEXTBOX);
            return semantics[i].details.readonly;
        }
    assert(!"missing Input semantics");
    return false;
}

static void test_input(void) {
    cui_bridge_app *app = new_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node field = add(app, root, CUI_BRIDGE_INPUT, "city");
    assert(cui_bridge_set_detail_text(app, field, "Existing detail") == CUI_BRIDGE_OK);
    assert(!drawn_text(app, "Existing detail"));
    cui_bridge_rect legacy = bounds(app, field);
    assert(legacy.width == 280 && legacy.height == 32);

    char placeholder[] = "Type a city";
    assert(cui_bridge_input_set_placeholder_v1(app, field, placeholder) == CUI_BRIDGE_OK);
    placeholder[0] = 'X';
    assert(drawn_text(app, "Type a city"));
    assert(cui_bridge_input_set_placeholder_v1(app, field, "\xc0\xaf") == CUI_BRIDGE_INVALID_UTF8);
    char oversized[4098];
    memset(oversized, 'q', sizeof oversized - 1);
    oversized[sizeof oversized - 1] = '\0';
    assert(cui_bridge_input_set_placeholder_v1(app, field, oversized) == CUI_BRIDGE_CAPACITY);

    cui_bridge_input_layout_v1 layout = input_layout(), current = {0};
    assert(cui_bridge_input_configure_layout_v1(app, root, &layout) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 initial = layout;
    layout.width = NAN;
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layout = initial;
    layout.reserved = 1;
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_input_get_layout_v1(app, field, &current) == CUI_BRIDGE_OK);
    assert(!memcmp(&current, &initial, sizeof current));
    const cui_draw_command *hint = drawn_text(app, "Type a city");
    cui_bridge_rect sized = bounds(app, field);
    assert(sized.width == 180 && sized.height == 20);
    assert(hint && hint->font_size == 12);
    assert(fabsf(hint->bounds.x + hint->bounds.w * .5f - sized.x - sized.width * .5f) < .1f);
    assert(readonly(app, field));
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, sized.x + 10, sized.y + 10) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, sized.x + 10, sized.y + 10) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "ignored") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == app->nodes[field.slot].id);
    char text[80];
    uint32_t needed;
    cui_bridge_event_ex event;
    assert(cui_bridge_get_text(app, field, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(!text[0]);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_EMPTY);

    layout = initial;
    layout.width = -1;
    layout.height = 56;
    layout.design_size = CUI_BRIDGE_SIZE_XL;
    layout.flags = 0;
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "Z") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "\xc3\xbc") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!readonly(app, field));
    sized = bounds(app, field);
    assert(sized.width == 608 && sized.height == 56);
    app->width = 420;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && bounds(app, field).width == 388);
    assert(cui_bridge_input_configure_layout_v1(app, field, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    sized = bounds(app, field);
    assert(sized.width == legacy.width && sized.height == legacy.height);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == field.slot &&
           !strcmp(text, "Z\xc3\xbc"));
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_text(app, field, "") == CUI_BRIDGE_OK);
    assert(drawn_text(app, "Type a city"));
    assert(cui_bridge_input_set_placeholder_v1(app, field, "") == CUI_BRIDGE_OK);
    assert(!drawn_text(app, "Type a city"));
    assert(!app->nodes[field.slot].input_presentation);
    assert(cui_bridge_input_get_layout_v1(app, field, &current) == CUI_BRIDGE_OK);
    const cui_bridge_input_layout_v1 defaults = {.struct_size = sizeof defaults,
                                                 .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1};
    assert(!memcmp(&current, &defaults, sizeof current));
    assert(cui_bridge_input_set_placeholder_v1(app, field, "Remove me") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, field) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_get_layout_v1(app, field, &current) == CUI_BRIDGE_STALE_HANDLE);
    assert(!memcmp(&current, &defaults, sizeof current));
    cui_bridge_destroy(app);
}

static void test_composites(void) {
    cui_bridge_app *app = new_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node form = add(app, root, CUI_BRIDGE_FORM, "form");
    cui_bridge_node row = add(app, form, CUI_BRIDGE_ITEM, "row");
    cui_bridge_node field = add(app, row, CUI_BRIDGE_INPUT, "field");
    cui_bridge_input_layout_v1 layout = input_layout();
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_placeholder_v1(app, field, "Form placeholder") == CUI_BRIDGE_OK);
    assert(drawn_text(app, "Form placeholder"));
    assert(bounds(app, field).height == 20 && readonly(app, field));
    cui_bridge_destroy(app);

    app = new_app();
    root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "settings");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "page");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "group");
    field = add(app, group, CUI_BRIDGE_INPUT, "field");
    assert(cui_bridge_set_detail_text(app, field, "Settings field") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_configure_layout_v1(app, field, &layout) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_input_set_placeholder_v1(app, field, "ignored") == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect active;
    assert(cui_bridge_settings_field_bounds(app, settings, field, &active) == CUI_BRIDGE_OK);
    assert(active.width > 0 && active.height > 0);
    cui_bridge_destroy(app);
}

static void test_otp_presentation_wake(void) {
    cui_bridge_app *app = new_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node otp = add(app, root, CUI_BRIDGE_OTP_INPUT, "verification");
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK && app->presentation_wake_seconds == 0);
    cui_bridge_rect rect = bounds(app, otp);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, rect.x + 4, rect.y + 4) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, rect.x + 4, rect.y + 4) ==
           CUI_BRIDGE_OK);
    const cui_otp_state *state = &app->nodes[otp.slot].otp_state;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK && state->cursor_visible);
    assert(app->presentation_wake_seconds == .5);
    assert(cui_bridge_step(app, .5f) == CUI_BRIDGE_OK && !state->cursor_visible);
    assert(app->presentation_wake_seconds == 1);
    cui_set_reduced_motion(app->ui, true);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK && state->cursor_visible);
    assert(app->presentation_wake_seconds == 0);
    assert(cui_bridge_set_disabled(app, otp, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK && !state->cursor_visible);
    assert(app->presentation_wake_seconds == 0);
    cui_bridge_destroy(app);
}

int main(void) {
    test_input();
    test_composites();
    test_otp_presentation_wake();
    return 0;
}
