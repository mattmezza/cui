/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

static cui_bridge_node create(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                              const char *name) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, name, &node) == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_COLUMN)
        assert(cui_bridge_set_text(app, node, name) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void pointer(cui_bridge_app *app, cui_bridge_pointer_phase phase, float x, float y) {
    assert(cui_bridge_queue_pointer(app, phase, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    assert(rect.width > 0 && rect.height > 0);
    return rect;
}

static void mouse(cui_bridge_app *app, cui_bridge_pointer_phase phase, cui_bridge_rect rect) {
    pointer(app, phase, rect.x + rect.width / 2, rect.y + rect.height / 2);
}

static void expect_hover(cui_bridge_app *app, cui_bridge_node node, cui_cursor cursor) {
    mouse(app, CUI_BRIDGE_POINTER_MOVE, bounds(app, node));
    const cui_cursor observed = cui_pointer_cursor(app->ui);
    if (observed != cursor)
        fprintf(stderr, "Cursor over %s: expected %d, got %d\n", bridge_node(app, node)->key,
                (int)cursor, (int)observed);
    assert(observed == cursor);
}

static cui_bridge_rect choice_trigger(cui_bridge_app *app, cui_bridge_node node, bool menu_part) {
    if (bridge_node(app, node)->kind != CUI_BRIDGE_DROPDOWN_BUTTON)
        return bounds(app, node);
    cui_bridge_rect rect;
    assert(cui_bridge_dropdown_part_bounds(app, node, menu_part, &rect) == CUI_BRIDGE_OK);
    assert(rect.width > 0 && rect.height > 0);
    return rect;
}

static void test_choice_cursors(cui_bridge_kind kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node choice = create(app, root, kind, "Export");
    if (kind == CUI_BRIDGE_COMBOBOX)
        assert(cui_bridge_set_text(app, choice, "") == CUI_BRIDGE_OK);
    cui_bridge_node item = create(app, choice, CUI_BRIDGE_ITEM, "Report");
    cui_bridge_node unavailable = create(app, choice, CUI_BRIDGE_ITEM, "Unavailable");
    assert(cui_bridge_set_disabled(app, unavailable, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect trigger = choice_trigger(app, choice, true);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, trigger);
    cui_cursor inherited = cui_pointer_cursor(app->ui);
    assert(cui_bridge_set_control_cursor_v1(app, choice, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, item, CUI_BRIDGE_CURSOR_HELP_V1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, unavailable, CUI_BRIDGE_CURSOR_WAIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    if (kind == CUI_BRIDGE_DROPDOWN_BUTTON) {
        mouse(app, CUI_BRIDGE_POINTER_MOVE, choice_trigger(app, choice, false));
        assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
        mouse(app, CUI_BRIDGE_POINTER_MOVE, trigger);
        assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    }
    mouse(app, CUI_BRIDGE_POINTER_DOWN, trigger);
    mouse(app, CUI_BRIDGE_POINTER_UP, trigger);
    if (kind == CUI_BRIDGE_COMBOBOX) {
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW, 0, 0) ==
               CUI_BRIDGE_OK);
        step(app);
    }
    step(app);
    expect_hover(app, unavailable, CUI_CURSOR_DEFAULT);
    expect_hover(app, item, CUI_CURSOR_HELP);
    assert(cui_bridge_set_control_cursor_v1(app, item, CUI_BRIDGE_CURSOR_DEFAULT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_control_cursor_v1(app, item, CUI_BRIDGE_CURSOR_HELP_V1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    cui_bridge_rect target = bounds(app, item);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, target);
    mouse(app, CUI_BRIDGE_POINTER_UP, target);
    assert(cui_pointer_cursor(app->ui) != CUI_CURSOR_HELP);
    cui_bridge_event_ex event;
    char copy[64];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, copy, sizeof copy, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == choice.slot &&
           event.selected.slot == item.slot);
    assert(cui_bridge_poll_event_ex(app, &event, copy, sizeof copy, &required) == CUI_BRIDGE_EMPTY);

    trigger = choice_trigger(app, choice, true);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, trigger);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    assert(cui_bridge_set_control_cursor_v1(app, choice, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == inherited);
    cui_bridge_destroy(app);
}

static void test_slider_model_cursor(uint32_t orientation, uint32_t kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = 1,
        .flags = CUI_BRIDGE_SLIDER_REQUESTS | CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .orientation = orientation,
        .source_generation = 1,
        .domain = {0, 100, 1, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .rem = 16,
        .length = 180,
    };
    const cui_bridge_slider_value_v1 value = {
        .kind = kind, .start = kind == CUI_BRIDGE_SLIDER_RANGE ? 20 : 0, .end = 70};
    cui_bridge_node slider;
    assert(cui_bridge_slider_model_create_v1(app, root, "level", sizeof config, &config,
                                             sizeof value, &value, &slider) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect track, thumb;
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_TRACK, &track) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &thumb) == CUI_BRIDGE_OK);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, track);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_control_cursor_v1(app, slider, CUI_BRIDGE_CURSOR_GRAB_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, thumb);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    if (kind == CUI_BRIDGE_SLIDER_RANGE) {
        cui_bridge_rect start;
        assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_START_THUMB,
                                                      &start) == CUI_BRIDGE_OK);
        mouse(app, CUI_BRIDGE_POINTER_MOVE, start);
        assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    }
    cui_bridge_slider_request_v1 notice;
    assert(cui_bridge_poll_slider_request_v1(app, sizeof notice, &notice) == CUI_BRIDGE_EMPTY);
    const cui_bridge_rect grab_from = kind == CUI_BRIDGE_SLIDER_RANGE ? thumb : track;
    mouse(app, CUI_BRIDGE_POINTER_DOWN, grab_from);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, 360, 320);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    pointer(app, CUI_BRIDGE_POINTER_UP, 360, 320);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    status = cui_bridge_poll_slider_request_v1(app, sizeof notice, &notice);
    assert(status == CUI_BRIDGE_OK && notice.phase == CUI_BRIDGE_SLIDER_BEGIN);
    bool update = false, commit = false;
    while ((status = cui_bridge_poll_slider_request_v1(app, sizeof notice, &notice)) ==
           CUI_BRIDGE_OK) {
        if (notice.phase == CUI_BRIDGE_SLIDER_UPDATE)
            update = true;
        if (notice.phase == CUI_BRIDGE_SLIDER_COMMIT)
            commit = true;
    }
    assert(status == CUI_BRIDGE_EMPTY && update && commit);
    cui_bridge_slider_value_v1 confirmed;
    assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof confirmed, &confirmed) ==
           CUI_BRIDGE_OK);
    assert(confirmed.start == value.start && confirmed.end == value.end);

    mouse(app, CUI_BRIDGE_POINTER_MOVE, thumb);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    assert(cui_bridge_set_disabled(app, slider, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_disabled(app, slider, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_GRAB);
    assert(cui_bridge_set_control_cursor_v1(app, slider, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof notice, &notice) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_editing_cursors(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node input = create(app, root, CUI_BRIDGE_INPUT, "Title");
    const cui_bridge_node notes = create(app, root, CUI_BRIDGE_TEXTAREA, "Notes");
    const cui_bridge_node group = create(app, root, CUI_BRIDGE_INPUT_GROUP, "Draft");
    const cui_bridge_node reset = create(app, group, CUI_BRIDGE_ITEM, "Reset");
    assert(cui_bridge_set_step_status(app, reset, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, 0) == CUI_BRIDGE_OK);
    step(app);

    expect_hover(app, input, CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_control_cursor_v1(app, input, CUI_BRIDGE_CURSOR_TEXT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_TEXT);
    expect_hover(app, notes, CUI_CURSOR_TEXT);
    assert(cui_bridge_set_control_cursor_v1(app, notes, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    expect_hover(app, notes, CUI_CURSOR_CROSSHAIR);

    assert(cui_bridge_set_control_cursor_v1(app, group, CUI_BRIDGE_CURSOR_TEXT_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, reset, CUI_BRIDGE_CURSOR_POINTER_V1) ==
           CUI_BRIDGE_OK);
    expect_hover(app, group, CUI_CURSOR_TEXT);
    expect_hover(app, reset, CUI_CURSOR_POINTER);
    assert(cui_bridge_set_control_cursor_v1(app, reset, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    expect_hover(app, group, CUI_CURSOR_TEXT);

    assert(cui_bridge_set_control_cursor_v1(app, reset, CUI_BRIDGE_CURSOR_HELP_V1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_rect action = bounds(app, reset);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, action);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, 4, 4);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    mouse(app, CUI_BRIDGE_POINTER_UP, action);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == reset.slot);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    expect_hover(app, reset, CUI_CURSOR_DEFAULT);
    expect_hover(app, group, CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    expect_hover(app, group, CUI_CURSOR_TEXT);

    app->width = 33;
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    app->width = options.width;
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_TEXT);
    expect_hover(app, reset, CUI_CURSOR_HELP);

    assert(cui_bridge_set_control_cursor_v1(app, notes, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    expect_hover(app, notes, CUI_CURSOR_TEXT);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_number_cursor(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node number = create(app, root, CUI_BRIDGE_NUMBER_INPUT, "Quantity");
    assert(cui_bridge_set_range(app, number, 0, 10, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 4) == CUI_BRIDGE_OK);
    step(app);
    expect_hover(app, number, CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_control_cursor_v1(app, number, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);

    cui_bridge_rect down, up;
    assert(cui_bridge_numeric_part_bounds(app, number, 1, &down) == CUI_BRIDGE_OK);
    assert(cui_bridge_numeric_part_bounds(app, number, 2, &up) == CUI_BRIDGE_OK);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, down);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, up);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, up);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, 450, 340);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    mouse(app, CUI_BRIDGE_POINTER_UP, up);
    cui_bridge_notification_v1 event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, text, sizeof text,
                                                 &needed) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.node.slot == number.slot &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && event.payload.scalar_value == 5);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, text, sizeof text,
                                                 &needed) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(app, number, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_disabled(app, number, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    assert(cui_bridge_set_control_cursor_v1(app, number, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_POINTER);
    expect_hover(app, number, CUI_CURSOR_DEFAULT);
    cui_bridge_destroy(app);
}

static void test_date_cursor(cui_bridge_kind kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 460};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node picker = create(app, root, kind, "Schedule review");
    cui_bridge_node_record *node = bridge_node(app, picker);
    cui_id clear;
    if (kind == CUI_BRIDGE_DATE_PICKER) {
        const cui_bridge_date_picker_actions_config_v1 actions = {
            .struct_size = sizeof actions,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .cleanable = 1};
        assert(cui_bridge_set_date(app, picker, (cui_bridge_date){2026, 11, 5}) == CUI_BRIDGE_OK);
        assert(cui_bridge_date_picker_set_actions_v1(app, picker, &actions, NULL) == CUI_BRIDGE_OK);
        clear = node->date_actions->clear_id;
    } else {
        const cui_bridge_date_time_picker_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
            .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
            .default_time = {9, 0, 0}};
        const cui_bridge_date_time_v1 value = {{2026, 11, 5}, {12, 30, 0}};
        assert(cui_bridge_date_time_picker_configure_v1(app, picker, &config, NULL) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
        clear = node->date_time->clear_id;
    }
    step(app);
    const cui_rect rect = cui_bounds(app->ui, clear);
    assert(rect.w > 0 && rect.h > 0);
    const cui_bridge_rect clear_box = {rect.x, rect.y, rect.w, rect.h};
    mouse(app, CUI_BRIDGE_POINTER_MOVE, bounds(app, picker));
    const cui_cursor inherited = cui_pointer_cursor(app->ui);
    assert(cui_bridge_set_control_cursor_v1(app, picker, CUI_BRIDGE_CURSOR_HELP_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    mouse(app, CUI_BRIDGE_POINTER_MOVE, clear_box);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    assert(cui_bridge_set_disabled(app, picker, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, clear_box);
    mouse(app, CUI_BRIDGE_POINTER_UP, clear_box);
    assert(cui_bridge_set_disabled(app, picker, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_HELP);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, clear_box);
    mouse(app, CUI_BRIDGE_POINTER_UP, clear_box);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    cui_bridge_notification_v1 event;
    uint32_t needed;
    char text[64];
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &needed) == CUI_BRIDGE_OK);
    assert(event.node.slot == picker.slot && event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == (kind == CUI_BRIDGE_DATE_PICKER ? CUI_BRIDGE_PAYLOAD_DATE
                                                                 : CUI_BRIDGE_PAYLOAD_DATE_TIME));
    assert(needed == 1 && text[0] == '\0');
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &needed) == CUI_BRIDGE_EMPTY);
    expect_hover(app, picker, CUI_CURSOR_HELP);
    assert(cui_bridge_set_control_cursor_v1(app, picker, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == inherited);
    cui_bridge_destroy(app);
}

int main(void) {
    cui_bridge_status status;
    cui_bridge_app *app =
        cui_bridge_create(&(cui_bridge_options){.struct_size = sizeof(cui_bridge_options),
                                                .abi_version = CUI_BRIDGE_ABI_VERSION,
                                                .backend = CUI_BRIDGE_BACKEND_NONE,
                                                .width = 480,
                                                .height = 540},
                          &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node button = create(app, root, CUI_BRIDGE_BUTTON, "Save");
    cui_bridge_node check = create(app, root, CUI_BRIDGE_CHECKBOX, "Notifications");
    cui_bridge_node sw = create(app, root, CUI_BRIDGE_SWITCH, "Monitor");
    cui_bridge_node toggle = create(app, root, CUI_BRIDGE_TOGGLE, "Pin");
    cui_bridge_node radio = create(app, root, CUI_BRIDGE_RADIO, "Standard");
    cui_bridge_node buttons = create(app, root, CUI_BRIDGE_BUTTON_GROUP, "Actions");
    cui_bridge_node action = create(app, buttons, CUI_BRIDGE_BUTTON, "Review");
    cui_bridge_node radios = create(app, root, CUI_BRIDGE_RADIO_GROUP, "Modes");
    cui_bridge_node option = create(app, radios, CUI_BRIDGE_ITEM, "Automatic");
    cui_bridge_node slider = create(app, root, CUI_BRIDGE_SLIDER, "Level");
    cui_bridge_node dialog = create(app, root, CUI_BRIDGE_DIALOG, "Modal");
    create(app, dialog, CUI_BRIDGE_LABEL, "Content");

    const cui_bridge_node nodes[] = {button, check, sw, toggle, radio, action, option, slider};
    const cui_bridge_cursor_v1 cursor[] = {
        CUI_BRIDGE_CURSOR_CROSSHAIR_V1, CUI_BRIDGE_CURSOR_POINTER_V1,
        CUI_BRIDGE_CURSOR_HELP_V1,      CUI_BRIDGE_CURSOR_GRAB_V1,
        CUI_BRIDGE_CURSOR_WAIT_V1,      CUI_BRIDGE_CURSOR_MOVE_V1,
        CUI_BRIDGE_CURSOR_ZOOM_IN_V1,   CUI_BRIDGE_CURSOR_RESIZE_HORIZONTAL_V1};
    const cui_cursor expected[] = {
        CUI_CURSOR_CROSSHAIR, CUI_CURSOR_POINTER, CUI_CURSOR_HELP,    CUI_CURSOR_GRAB,
        CUI_CURSOR_WAIT,      CUI_CURSOR_MOVE,    CUI_CURSOR_ZOOM_IN, CUI_CURSOR_RESIZE_HORIZONTAL};
    step(app);
    for (size_t i = 0; i < sizeof nodes / sizeof nodes[0]; ++i) {
        expect_hover(app, nodes[i], CUI_CURSOR_DEFAULT);
        assert(cui_bridge_set_control_cursor_v1(app, nodes[i], cursor[i]) == CUI_BRIDGE_OK);
        step(app);
        assert(cui_pointer_cursor(app->ui) == expected[i]);
    }
    assert(cui_bridge_set_control_cursor_v1(app, buttons, CUI_BRIDGE_CURSOR_POINTER_V1) ==
           CUI_BRIDGE_OK);
    expect_hover(app, action, CUI_CURSOR_MOVE);
    assert(cui_bridge_set_control_cursor_v1(app, action, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    expect_hover(app, action, CUI_CURSOR_POINTER);
    assert(cui_bridge_set_control_cursor_v1(app, action, CUI_BRIDGE_CURSOR_MOVE_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, radios, CUI_BRIDGE_CURSOR_POINTER_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_control_cursor_v1(app, button, CUI_BRIDGE_CURSOR_HELP_V1 + 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    expect_hover(app, button, CUI_CURSOR_CROSSHAIR);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, bounds(app, button));
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, 4, 4);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    pointer(app, CUI_BRIDGE_POINTER_UP, 4, 4);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);

    expect_hover(app, action, CUI_CURSOR_MOVE);
    assert(cui_bridge_set_disabled(app, buttons, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_disabled(app, buttons, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_MOVE);

    expect_hover(app, button, CUI_CURSOR_CROSSHAIR);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_open(app, dialog, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    cui_bridge_event_ex delivered;
    uint32_t required;
    char text[8];
    assert(cui_bridge_poll_event_ex(app, &delivered, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(delivered.type == CUI_BRIDGE_EVENT_CLOSE && delivered.node.slot == dialog.slot);
    assert(cui_bridge_set_control_cursor_v1(app, button, CUI_BRIDGE_CURSOR_DEFAULT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_control_cursor_v1(app, button, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    assert(bridge_node(app, button)->control_cursor == 0);

    cui_bridge_rect rect = bounds(app, check);
    mouse(app, CUI_BRIDGE_POINTER_DOWN, rect);
    mouse(app, CUI_BRIDGE_POINTER_UP, rect);
    assert(cui_bridge_poll_event_ex(app, &delivered, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(delivered.type == CUI_BRIDGE_EVENT_CHANGE && delivered.node.slot == check.slot &&
           delivered.checked == 1);
    assert(cui_bridge_poll_event_ex(app, &delivered, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, check) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, check, CUI_BRIDGE_CURSOR_POINTER_V1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement = create(app, root, CUI_BRIDGE_CHECKBOX, "Replacement");
    assert(replacement.slot == check.slot && replacement.generation != check.generation);
    step(app);
    expect_hover(app, replacement, CUI_CURSOR_DEFAULT);
    cui_bridge_destroy(app);

    test_editing_cursors();
    test_number_cursor();
    test_date_cursor(CUI_BRIDGE_DATE_PICKER);
    test_date_cursor(CUI_BRIDGE_DATE_TIME_PICKER);
    test_choice_cursors(CUI_BRIDGE_SELECT);
    test_choice_cursors(CUI_BRIDGE_COMBOBOX);
    test_choice_cursors(CUI_BRIDGE_MENU);
    test_choice_cursors(CUI_BRIDGE_DROPDOWN_BUTTON);
    test_slider_model_cursor(CUI_BRIDGE_SLIDER_HORIZONTAL, CUI_BRIDGE_SLIDER_RANGE);
    test_slider_model_cursor(CUI_BRIDGE_SLIDER_VERTICAL, CUI_BRIDGE_SLIDER_SINGLE);
}
