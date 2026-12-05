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
    assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_9XL + 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_input_layout_v1 bigger = initial;
    bigger.design_size = CUI_BRIDGE_SIZE_XL;
    assert(cui_bridge_input_get_layout_v1(app, field, &current) == CUI_BRIDGE_OK);
    assert(!memcmp(&current, &bigger, sizeof bigger));
    hint = drawn_text(app, "Type a city");
    assert(hint && hint->font_size == 20 && bounds(app, field).height == 48);
    assert(bounds(app, field).width == 180 && readonly(app, field));
    assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).height == 32 && bounds(app, field).width == 180);
    assert(cui_bridge_input_configure_layout_v1(app, field, &initial) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).height == 20);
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
    assert(cui_bridge_set_text(app, row, "City") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, form, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    const cui_draw_command *label = drawn_text(app, "City");
    assert(label && label->font_size == 18 * .875f);
    assert(drawn_text(app, "Form placeholder"));
    assert(bounds(app, field).height == 20 && readonly(app, field));
    assert(cui_bridge_set_detail_text(app, row, "Work location") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 24,
        .family = 2,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
        .line_height = 32};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    label = drawn_text(app, "City");
    assert(label && label->font_size == 21 && label->text_style.family == 2 &&
           label->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD && label->bounds.h == 32);
    const cui_draw_command *help = drawn_text(app, "Work location");
    assert(help && help->font_size == 18 && help->text_style.family == 2 && help->bounds.h == 32);
    assert(readonly(app, field));
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    label = drawn_text(app, "City");
    assert(label && label->font_size == 18 * .875f && label->text_style.family == 0);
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
    const cui_bridge_kind settings_fields[] = {CUI_BRIDGE_SWITCH, CUI_BRIDGE_CHECKBOX,
                                               CUI_BRIDGE_NUMBER_INPUT};
    assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_INVALID_STATE);
    for (size_t i = 0; i < sizeof settings_fields / sizeof *settings_fields; i++) {
        const char *const keys[] = {"switch", "check", "number"};
        cui_bridge_node child = add(app, group, settings_fields[i], keys[i]);
        assert(cui_bridge_set_design_size(app, child, CUI_BRIDGE_SIZE_XS) ==
               CUI_BRIDGE_INVALID_STATE);
    }
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect active;
    assert(cui_bridge_settings_field_bounds(app, settings, field, &active) == CUI_BRIDGE_OK);
    assert(active.width > 0 && active.height > 0);
    const float legacy_height = active.height;
    assert(cui_bridge_set_design_size(app, settings, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_field_bounds(app, settings, field, &active) == CUI_BRIDGE_OK);
    assert(active.height == 40);
    assert(cui_bridge_set_design_size(app, settings, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_field_bounds(app, settings, field, &active) == CUI_BRIDGE_OK);
    assert(active.height == legacy_height);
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

static void click_at(cui_bridge_app *app, cui_bridge_rect target) {
    const float x = target.x + target.width / 2, y = target.y + target.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void test_sized_selection_controls(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_CHECKBOX, CUI_BRIDGE_RADIO, CUI_BRIDGE_RADIO_GROUP,
                                     CUI_BRIDGE_SWITCH, CUI_BRIDGE_TOGGLE};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        cui_bridge_app *app = new_app();
        app->width = 1200;
        const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
        const cui_bridge_node owner = add(app, root, kinds[i], "owner");
        const bool group = kinds[i] == CUI_BRIDGE_RADIO_GROUP;
        cui_bridge_node target = owner;
        if (group) {
            cui_bridge_node first = add(app, owner, CUI_BRIDGE_ITEM, "first");
            assert(cui_bridge_set_text(app, first, "First") == CUI_BRIDGE_OK);
            assert(cui_bridge_set_selected(app, owner, first) == CUI_BRIDGE_OK);
            target = add(app, owner, CUI_BRIDGE_ITEM, "second");
        }
        assert(cui_bridge_set_text(app, target, "Choice") == CUI_BRIDGE_OK);
        const cui_draw_command *label = drawn_text(app, "Choice");
        assert(label);
        const float legacy_font = label->font_size;
        const cui_bridge_text_defaults_v2 type = {
            .struct_size = sizeof type,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                      CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
            .family = 2,
            .font_size = 23,
            .weight = CUI_BRIDGE_FONT_WEIGHT_BLACK,
            .line_height = 38};
        assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
        label = drawn_text(app, "Choice");
        assert(label && label->font_size == 23 && label->text_style.family == 2 &&
               label->text_style.weight == CUI_TEXT_WEIGHT_BLACK && label->bounds.h == 38);
        assert(cui_bridge_set_design_size(app, owner, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
        label = drawn_text(app, "Choice");
        assert(label && label->font_size == 12 && label->text_style.family == 2 &&
               label->bounds.h == 38);
        assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
        for (cui_bridge_design_size size = CUI_BRIDGE_SIZE_XS; size <= CUI_BRIDGE_SIZE_9XL;
             size++) {
            cui_design_metrics design;
            assert(cui_design_measure((cui_design_size)size, 1, &design));
            assert(cui_bridge_set_design_size(app, owner, size) == CUI_BRIDGE_OK);
            label = drawn_text(app, "Choice");
            assert(label && label->font_size == design.font_size);
            assert(bounds(app, target).height >= design.indicator_size);
        }
        assert(cui_bridge_set_design_size(app, owner, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
        label = drawn_text(app, "Choice");
        assert(label && label->font_size == legacy_font && label->text_style.family == 0);
        assert(cui_bridge_set_design_size(app, owner, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_disabled(app, owner, 1) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        char text[32];
        uint32_t required;
        cui_bridge_event_ex event;
        click_at(app, bounds(app, target));
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
               CUI_BRIDGE_EMPTY);
        assert(cui_bridge_set_disabled(app, owner, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        click_at(app, bounds(app, target));
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
               CUI_BRIDGE_OK);
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == owner.slot);
        assert(group ? event.selected.slot == target.slot : event.checked);
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
               CUI_BRIDGE_EMPTY);
        cui_bridge_destroy(app);
    }
}

static void test_sized_text_controls(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_INPUT, CUI_BRIDGE_TEXTAREA, CUI_BRIDGE_NUMBER_INPUT,
                                     CUI_BRIDGE_OTP_INPUT, CUI_BRIDGE_INPUT_GROUP};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        cui_bridge_app *app = new_app();
        app->width = 2800;
        app->height = 1200;
        const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
        const cui_bridge_node field = add(app, root, kinds[i], "field");
        cui_bridge_node addon = {0};
        if (kinds[i] == CUI_BRIDGE_INPUT_GROUP) {
            assert(cui_bridge_set_visual_size(app, field, 800, 0) == CUI_BRIDGE_OK);
            addon = add(app, field, CUI_BRIDGE_ITEM, "send");
            assert(cui_bridge_set_text(app, addon, "Send") == CUI_BRIDGE_OK);
        }
        if (kinds[i] == CUI_BRIDGE_NUMBER_INPUT) {
            assert(cui_bridge_set_range(app, field, 0, 10, 1) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_value(app, field, 3) == CUI_BRIDGE_OK);
        } else {
            assert(cui_bridge_set_text(app, field, "42") == CUI_BRIDGE_OK);
        }
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const float inherited = bounds(app, field).height;
        for (cui_bridge_design_size size = CUI_BRIDGE_SIZE_XS; size <= CUI_BRIDGE_SIZE_9XL;
             size++) {
            cui_design_metrics design;
            assert(cui_design_measure((cui_design_size)size, 1, &design));
            assert(cui_bridge_set_design_size(app, field, size) == CUI_BRIDGE_OK);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            float expected = kinds[i] == CUI_BRIDGE_TEXTAREA
                                 ? 3 * design.line_height + 2 * (design.padding_y + 1)
                                 : design.control_height;
            const cui_bridge_rect field_bounds = bounds(app, field);
            if (kinds[i] == CUI_BRIDGE_NUMBER_INPUT) {
                cui_id id = app->nodes[field.slot].id;
                cui_rect frame = cui_bounds(app->ui, cui_numeric_part_id(id, 0));
                cui_rect increment = cui_bounds(app->ui, cui_numeric_part_id(id, 2));
                assert(frame.h == expected && increment.x + increment.w <= frame.x + frame.w);
                assert(field_bounds.width > 2 * design.padding_x);
                expected -= 2;
            }
            const float actual = field_bounds.height;
            if (fabsf(expected - actual) > .01f)
                fprintf(stderr, "Kind %d size %d height %.2f, expected %.2f\n", kinds[i], size,
                        actual, expected);
            assert(fabsf(expected - actual) <= .01f);
            if (addon.slot)
                assert(bounds(app, addon).height == design.control_height);
        }
        assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        assert(bounds(app, field).height == inherited);
        char text[32];
        uint32_t required;
        cui_bridge_event_ex event;
        assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
               CUI_BRIDGE_EMPTY);
        if (kinds[i] != CUI_BRIDGE_NUMBER_INPUT) {
            assert(cui_bridge_get_text(app, field, text, sizeof text, &required) == CUI_BRIDGE_OK);
            assert(!strcmp(text, "42"));
        }
        if (kinds[i] == CUI_BRIDGE_NUMBER_INPUT) {
            const cui_bridge_text_defaults_v2 type = {
                .struct_size = sizeof type,
                .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                          CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                .font_size = 23,
                .family = 2,
                .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
                .line_height = 38};
            assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
            const cui_draw_command *value = drawn_text(app, "3");
            assert(value && value->font_size == 23 && value->bounds.h == 38 &&
                   value->text_style.family == 2 &&
                   value->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            assert(bounds(app, field).height > inherited);

            assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_9XL) == CUI_BRIDGE_OK);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            cui_id id = app->nodes[field.slot].id;
            const cui_rect plus = cui_bounds(app->ui, cui_numeric_part_id(id, 2));
            click_at(app, (cui_bridge_rect){plus.x, plus.y, plus.w, plus.h});
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == field.slot &&
                   event.value == 4);
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
                   CUI_BRIDGE_EMPTY);
            cui_design_metrics design;
            assert(cui_design_measure(CUI_DESIGN_9XL, 1, &design));
            value = drawn_text(app, "4");
            assert(value && value->font_size == design.font_size && value->bounds.h == 38 &&
                   value->text_style.family == 2);
        }
        if (addon.slot) {
            assert(cui_bridge_set_design_size(app, field, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            click_at(app, bounds(app, addon));
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
                   CUI_BRIDGE_OK);
            assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == addon.slot);
            assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) ==
                   CUI_BRIDGE_EMPTY);
        }
        cui_bridge_destroy(app);
    }
}

static cui_draw_list_v2 bridge_draw_step(cui_bridge_app *app) {
    const cui_frame_v2_options draw = {
        .size = sizeof draw,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .max_commands = 512}};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, .016f, &draw, &list) == CUI_BRIDGE_OK);
    return list;
}

static const cui_bridge_text_defaults_v2 caption_type = {
    .struct_size = sizeof(cui_bridge_text_defaults_v2),
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
              CUI_BRIDGE_TEXT_DEFAULT_ITALIC | CUI_BRIDGE_TEXT_DEFAULT_MONOSPACE |
              CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
              CUI_BRIDGE_TEXT_DEFAULT_COLOR,
    .family = 7,
    .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
    .italic = 1,
    .monospace = 1,
    .font_size = 20,
    .line_height = 28,
    .color_rgba = UINT32_C(0x3167a5ff),
};

static void expect_caption_type(const cui_draw_command *caption) {
    assert(caption && caption->font_size == 20 && caption->bounds.h == 28);
    assert(caption->text_style.family == 7 && caption->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
    assert(caption->text_style.italic && caption->text_style.monospace);
    assert(caption->color.r == 0x31 && caption->color.g == 0x67 && caption->color.b == 0xa5 &&
           caption->color.a == 0xff);
}

static void test_scoped_item_captions(cui_bridge_kind kind) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node region = add(app, root, kind, "activity");
    const cui_bridge_node item = add(app, region, CUI_BRIDGE_ITEM, "delivery");
    const char *text = "Delivery";
    assert(cui_bridge_set_text(app, item, text) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, region, 240, 100) == CUI_BRIDGE_OK);
    const cui_draw_command *caption = drawn_text(app, text);
    assert(caption && caption->font_size == app->theme.font_size);
    const float normal_width = caption->bounds.w;
    const cui_bridge_rect before = bounds(app, region);

    assert(cui_bridge_set_text_defaults_v2(app, root, &caption_type) == CUI_BRIDGE_OK);
    caption = drawn_text(app, text);
    expect_caption_type(caption);
    assert(caption->bounds.w > normal_width);
    assert(bounds(app, region).width == before.width &&
           bounds(app, region).height == before.height);
    if (kind == CUI_BRIDGE_VIRTUAL_LIST) {
        cui_bridge_rect row;
        assert(cui_bridge_virtual_list_item_bounds(app, region, item, &row) == CUI_BRIDGE_OK);
        assert(row.height == 32);
    } else {
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(app, region, &selected) == CUI_BRIDGE_OK);
        assert(selected.slot == item.slot && selected.generation == item.generation);
    }
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    caption = drawn_text(app, text);
    assert(caption && caption->text_style.family == 0 && caption->bounds.w == normal_width);
    cui_bridge_destroy(app);
}

static void test_resizable_scoped_caption_reflow(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node split = add(app, root, CUI_BRIDGE_RESIZABLE, "split");
    const cui_bridge_node left = add(app, split, CUI_BRIDGE_ITEM, "report");
    (void)add(app, split, CUI_BRIDGE_ITEM, "activity");
    const cui_bridge_node view = add(app, left, CUI_BRIDGE_TEXT_VIEW, "document");
    assert(cui_bridge_set_text(app, left, "Quarterly delivery") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, view, "# Details") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, split, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, root, &caption_type) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 4; ++i) {
        app->width = i == 1 ? 256 : 640;
        if (i == 3) {
            const cui_id handle =
                cui_resizable_handle_id(app->nodes[split.slot].id, app->nodes[left.slot].id);
            const cui_rect seam = cui_bounds(app->ui, handle);
            cui_event pointer = {
                .type = CUI_EVENT_POINTER_DOWN, .x = seam.x + 4, .y = seam.y + seam.h / 2};
            assert(cui_queue_event(app->ui, pointer));
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            pointer.type = CUI_EVENT_POINTER_MOVE;
            pointer.x -= 192;
            assert(cui_queue_event(app->ui, pointer));
        }
        const cui_draw_list_v2 list = bridge_draw_step(app);
        const cui_bridge_rect pane = bounds(app, left), viewport = bounds(app, view);
        unsigned rows = 0;
        for (size_t j = 0; j < list.count; ++j) {
            const cui_draw_command_v2 *command = &list.commands[j];
            if (command->kind != CUI_DRAW_TEXT)
                continue;
            const cui_draw_command *text = &command->payload.legacy;
            if (text->bounds.y >= viewport.y || text->bounds.x >= pane.x + pane.width)
                continue;
            expect_caption_type(text);
            const float inset = (caption_type.line_height - caption_type.font_size) / 2;
            assert(text->bounds.y == pane.y + rows * caption_type.line_height + inset);
            rows++;
        }
        assert(rows == (i == 1 || i == 3 ? 2u : 1u));
        assert(viewport.y == pane.y + rows * 28 && viewport.height == pane.height - rows * 28);
    }
    cui_bridge_destroy(app);
}

static size_t label_rows(cui_draw_list_v2 list, cui_bridge_rect label, float alignment,
                         bool clipped, const cui_bridge_text_gradient_v1 *gradient) {
    size_t rows = 0;
    bool saw_clip = false;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind != CUI_DRAW_TEXT && command->kind != CUI_DRAW_CLIP_PUSH)
            continue;
        const cui_rect box = command->payload.legacy.bounds;
        if (command->kind == CUI_DRAW_CLIP_PUSH && box.x == label.x && box.y == label.y &&
            box.w == label.width && box.h == label.height)
            saw_clip = true;
        if (command->kind != CUI_DRAW_TEXT)
            continue;
        const cui_draw_command *text = &command->payload.legacy;
        const cui_str paragraph = text->text_source.paragraph;
        if (!(paragraph.length == 18 && !memcmp(paragraph.data, "Workspace settings", 18)) &&
            !(paragraph.length == 7 && !memcmp(paragraph.data, "General", 7)))
            continue;
        const float expected = label.x + (label.width - box.w) * alignment;
        if (fabsf(box.x - expected) >= .01f)
            fprintf(stderr,
                    "Label width %.2f at %.2f, row %.*s width %.2f at %.2f (expected %.2f)\n",
                    label.width, label.x, (int)text->text.length, text->text.data, box.w, box.x,
                    expected);
        assert(fabsf(box.x - expected) < .01f);
        assert(box.h == 24 && text->font_size == 18 && text->text_style.family == 2 &&
               text->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
        if (gradient) {
            const cui_text_paint paint = text->text_paint;
            cui_rect anchor = {label.x, label.y, label.width, label.height};
            if (gradient->anchor == CUI_BRIDGE_TEXT_GRADIENT_LINE_V1) {
                /* The blank line is part of layout. The glyph origin is
                 * centered within the line box by the scoped line height. */
                anchor = (cui_rect){box.x, label.y + (rows + (paragraph.data[0] == 'G')) * 24,
                                    box.w, 24};
            }
            assert(paint.kind == CUI_TEXT_PAINT_LINEAR &&
                   paint.stop_count == gradient->stop_count && !text->text_color_count);
            if (paint.x0 != anchor.x || paint.y0 != anchor.y || paint.x1 != anchor.x + anchor.w ||
                paint.y1 != anchor.y + anchor.h)
                fprintf(
                    stderr,
                    "anchor %u: paint %.2f,%.2f to %.2f,%.2f, expected %.2f,%.2f to %.2f,%.2f\n",
                    gradient->anchor, paint.x0, paint.y0, paint.x1, paint.y1, anchor.x, anchor.y,
                    anchor.x + anchor.w, anchor.y + anchor.h);
            assert(paint.x0 == anchor.x && paint.y0 == anchor.y &&
                   paint.x1 == anchor.x + anchor.w && paint.y1 == anchor.y + anchor.h);
            for (size_t stop = 0; stop < gradient->stop_count; ++stop) {
                const cui_color color = bridge_rgba_color(gradient->stops[stop].color_rgba);
                assert(
                    paint.stops[stop].position == gradient->stops[stop].position &&
                    paint.stops[stop].color.r == color.r && paint.stops[stop].color.g == color.g &&
                    paint.stops[stop].color.b == color.b && paint.stops[stop].color.a == color.a);
            }
        } else
            assert(text->text_paint.kind == CUI_TEXT_PAINT_SOLID && text->color.r == 0x19);
        assert(!clipped || saw_clip);
        ++rows;
    }
    assert(saw_clip == clipped && label.height == (rows + 1) * 24);
    return rows;
}

static void test_label_layout(void) {
    cui_bridge_app *app = new_app();
    app->width = 500;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "heading");
    cui_bridge_node label = add(app, row, CUI_BRIDGE_LABEL, "title");
    cui_bridge_node actions = add(app, row, CUI_BRIDGE_COLUMN, "actions");
    add(app, actions, CUI_BRIDGE_BUTTON, "edit");
    cui_bridge_node next = add(app, root, CUI_BRIDGE_BUTTON, "next");
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 24,
        .padding_right = 24,
    };
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .font_size = 18,
        .line_height = 24,
        .family = 2,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
        .color_rgba = 0x194878ff,
    };
    cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
        .width = -1,
    };
    assert(cui_bridge_set_container_layout_v1(app, root, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, row, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, actions, 172, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, label, "Workspace settings\n\nGeneral") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_rect original = bounds(app, label);
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_label_configure_layout_v1(app, row, &layout) == CUI_BRIDGE_INVALID_STATE);
    layout.reserved = 1;
    layout.alignment = CUI_BRIDGE_LABEL_ALIGN_RIGHT_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layout.reserved = 0;

    cui_draw_list_v2 list = bridge_draw_step(app);
    const cui_bridge_rect wide = bounds(app, label);
    const float next_y = bounds(app, next).y;
    assert(wide.x == 24 && wide.width == 268 && label_rows(list, wide, .5f, false, NULL) == 2);

    app->width = 342;
    list = bridge_draw_step(app);
    const cui_bridge_rect narrow = bounds(app, label);
    assert(narrow.width == 110 && label_rows(list, narrow, .5f, false, NULL) > 2);
    assert(bounds(app, next).y == next_y + narrow.height - wide.height);

    app->width = 500;
    list = bridge_draw_step(app);
    assert(label_rows(list, bounds(app, label), .5f, false, NULL) == 2 &&
           bounds(app, next).y == next_y);

    layout.alignment = CUI_BRIDGE_LABEL_ALIGN_LEFT_V1;
    layout.flags = CUI_BRIDGE_LABEL_CLIP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    app->width = 342;
    list = bridge_draw_step(app);
    assert(bounds(app, label).width == 110 &&
           label_rows(list, bounds(app, label), 0, true, NULL) > 2);

    app->width = 500;
    layout.width = 48;
    layout.alignment = CUI_BRIDGE_LABEL_ALIGN_RIGHT_V1;
    layout.flags = CUI_BRIDGE_LABEL_NO_WRAP_V1 | CUI_BRIDGE_LABEL_CLIP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    const cui_bridge_rect fixed = bounds(app, label);
    assert(fixed.width == 48 && label_rows(list, fixed, 1, true, NULL) == 2);

    layout.width = 0;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layout.flags = CUI_BRIDGE_LABEL_NO_WRAP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    const cui_bridge_rect fit = bounds(app, label);
    assert(fit.width > fixed.width && fit.width < wide.width &&
           label_rows(list, fit, 1, false, NULL) == 2);

    assert(cui_bridge_label_configure_layout_v1(app, label, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_rect reset = bounds(app, label);
    assert(reset.x == original.x && reset.y == original.y && reset.width == original.width &&
           reset.height == original.height);

    cui_bridge_text_gradient_v1 gradient = {
        .struct_size = sizeof gradient,
        .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
        .anchor = CUI_BRIDGE_TEXT_GRADIENT_BLOCK_V1,
        .x1 = 1,
        .y1 = 1,
        .stop_count = 3,
        .stops = {{0, 0xf33e7bff}, {.4f, 0x9f73cd80}, {1, 0x2563ebff}},
    };
    const cui_bridge_text_gradient_v1 original_paint = gradient;
    assert(cui_bridge_label_set_text_gradient_v1(app, next, &gradient) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) == CUI_BRIDGE_OK);
    gradient.stop_count = 9;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    gradient = original_paint;
    gradient.stops[1].position = NAN;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    gradient.stops[1].position = 1;
    gradient.stops[2].position = .5f;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    gradient = original_paint;
    gradient.x1 = gradient.y1 = 0;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    gradient = original_paint;
    gradient.anchor = 2;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    list = bridge_draw_step(app);
    assert(label_rows(list, bounds(app, label), 0, false, &original_paint) == 2);

    layout.width = -1;
    layout.alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1;
    layout.flags = CUI_BRIDGE_LABEL_CLIP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(label_rows(list, bounds(app, label), .5f, true, &original_paint) == 2);
    app->width = 342;
    list = bridge_draw_step(app);
    assert(bounds(app, label).width == narrow.width &&
           bounds(app, next).y == next_y + narrow.height - wide.height &&
           label_rows(list, bounds(app, label), .5f, true, &original_paint) > 2);

    gradient = original_paint;
    gradient.anchor = CUI_BRIDGE_TEXT_GRADIENT_LINE_V1;
    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(label_rows(list, bounds(app, label), .5f, true, &gradient) > 2);
    assert(cui_bridge_label_set_text_gradient_v1(app, label, NULL) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(bounds(app, label).width == narrow.width &&
           label_rows(list, bounds(app, label), .5f, true, NULL) > 2);

    assert(cui_bridge_label_set_text_gradient_v1(app, label, &gradient) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, label) == CUI_BRIDGE_OK);
    assert(cui_bridge_label_set_text_gradient_v1(app, label, NULL) == CUI_BRIDGE_STALE_HANDLE);
    const cui_bridge_node replacement = add(app, row, CUI_BRIDGE_LABEL, "new-title");
    assert(replacement.slot == label.slot && !app->nodes[replacement.slot].label_gradient);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_label_logical_layout(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node label = add(app, root, CUI_BRIDGE_LABEL, "locale-label");
    assert(cui_bridge_set_text(app, label, u8"\u05d0 Release checklist\u2028??\nSettings") ==
           CUI_BRIDGE_OK);
    cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_START_V1,
        .width = -1,
        .flags = CUI_BRIDGE_LABEL_CLIP_V1,
    };
    for (unsigned end = 0; end < 2; ++end) {
        layout.alignment = end ? CUI_BRIDGE_LABEL_ALIGN_END_V1 : CUI_BRIDGE_LABEL_ALIGN_START_V1;
        assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
        for (unsigned narrow = 0; narrow < 2; ++narrow) {
            app->width = narrow ? 132 : 400;
            const cui_draw_list_v2 list = bridge_draw_step(app);
            const cui_bridge_rect box = bounds(app, label);
            size_t rows = 0;
            for (size_t i = 0; i < list.count; ++i) {
                if (list.commands[i].kind != CUI_DRAW_TEXT)
                    continue;
                const cui_draw_command *d = &list.commands[i].payload.legacy;
                const bool rtl = d->text_source.paragraph.data[0] != 'S';
                const bool right = rtl != (end != 0);
                assert(fabsf(d->bounds.x - box.x - (right ? box.width - d->bounds.w : 0)) < .01f);
                ++rows;
            }
            assert(narrow ? rows > 3 : rows == 3);
        }
    }
    cui_bridge_destroy(app);
}

static void test_label_wrap_anywhere(void) {
    cui_bridge_app *app = new_app();
    app->width = 156;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "title-row");
    const cui_bridge_node label = add(app, row, CUI_BRIDGE_LABEL, "title");
    const cui_bridge_node sidebar = add(app, row, CUI_BRIDGE_COLUMN, "sidebar");
    const cui_bridge_node next = add(app, root, CUI_BRIDGE_BUTTON, "next");
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 80, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, label, "AA BBB") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 24,
    };
    assert(cui_bridge_set_text_defaults_v2(app, row, &type) == CUI_BRIDGE_OK);
    cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_RIGHT_V1,
        .width = -1,
        .flags = CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1 | CUI_BRIDGE_LABEL_CLIP_V1,
    };
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) == CUI_BRIDGE_OK);
    layout.flags |= CUI_BRIDGE_LABEL_NO_WRAP_V1;
    assert(cui_bridge_label_configure_layout_v1(app, label, &layout) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    float narrow_next_y = 0;
    for (size_t frame = 0; frame < 3; ++frame) {
        app->width = frame == 1 ? 178 : 156;
        cui_draw_list_v2 list = bridge_draw_step(app);
        const cui_bridge_rect label_box = bounds(app, label);
        assert(label_box.width == (frame == 1 ? 66 : 44));
        assert(label_box.height == (frame == 1 ? 24 : 48));
        size_t rows = 0;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command_v2 *command = &list.commands[i];
            if (command->kind != CUI_DRAW_TEXT)
                continue;
            const cui_draw_command *d = &command->payload.legacy;
            const cui_str paragraph = d->text_source.paragraph;
            if (paragraph.length != 6 || memcmp(paragraph.data, "AA BBB", 6))
                continue;
            const char *expected = frame == 1 ? "AA BBB" : (rows == 0 ? "AA B" : "BB");
            assert(d->text.length == strlen(expected) &&
                   !memcmp(d->text.data, expected, d->text.length));
            assert(fabsf(d->bounds.x + d->bounds.w - label_box.x - label_box.width) < .01f);
            ++rows;
        }
        assert(rows == (frame == 1 ? 1u : 2u));
        if (frame == 0)
            narrow_next_y = bounds(app, next).y;
        assert(bounds(app, next).y == narrow_next_y - (frame == 1 ? 24 : 0));
    }
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_empty_sibling_reflow(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "workspace");
    const cui_bridge_node notes = add(app, root, CUI_BRIDGE_TEXTAREA, "draft");
    const cui_bridge_node aside = add(app, root, CUI_BRIDGE_COLUMN, "activity");
    const cui_bridge_node empty = add(app, aside, CUI_BRIDGE_EMPTY_VIEW, "no-activity");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                  .min_rows = 1,
                                                  .max_rows = 12};
    const cui_bridge_text_defaults_v2 scope = {
        .struct_size = sizeof scope,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .font_size = 24,
        .line_height = 32};
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, notes, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, notes, "Draft notes for the team to discuss in the meeting.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, empty, "No activity") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, empty, "Updates appear here.") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, aside, &scope) == CUI_BRIDGE_OK);
    const cui_draw_command *title = drawn_text(app, "No activity");
    assert(title && title->font_size == 24 && title->bounds.h == 32 &&
           title->text_style.family == 7 && title->text_style.weight == CUI_TEXT_WEIGHT_BOLD);

    const float natural = bounds(app, aside).width;
    assert(natural > 200 && natural == bounds(app, empty).width);
    assert(fabsf(bounds(app, notes).width - (596 - natural)) < .01f);
    assert(fabsf(app->nodes[notes.slot].textarea_state.wrap_width - (574 - natural)) < .01f);

    assert(cui_bridge_set_visual_size(app, empty, 180, 0) == CUI_BRIDGE_OK);
    app->width = 400;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_rect draft = bounds(app, notes), activity = bounds(app, empty);
    assert(draft.width == 176 && activity.width == 180 && activity.x == draft.x + 188);
    assert(app->nodes[notes.slot].textarea_state.wrap_width == 154);
    cui_bridge_destroy(app);
}

static void test_floating_siblings_reflow(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "workspace");
    const cui_bridge_node field = add(app, root, CUI_BRIDGE_TEXTAREA, "notes");
    const cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_COLUMN, "sidebar");
    const cui_bridge_node actions = add(app, sidebar, CUI_BRIDGE_ROW, "actions");
    const cui_bridge_node trigger = add(app, actions, CUI_BRIDGE_BUTTON, "help");
    assert(cui_bridge_set_text(app, trigger, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, actions, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 12};
    assert(cui_bridge_textarea_configure_layout_v1(app, field, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, field,
                               "Notes and questions from the workspace meeting. "
                               "Follow up on the open issues before Friday.") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const float aside_width = bounds(app, sidebar).width;
    const float wide_width = bounds(app, field).width;
    const size_t wide_rows = app->nodes[field.slot].textarea_state.count;
    assert(aside_width == bounds(app, trigger).width && wide_width == 596 - aside_width);

    const cui_bridge_node tip = add(app, root, CUI_BRIDGE_TOOLTIP, "notes-help");
    const cui_bridge_node card = add(app, actions, CUI_BRIDGE_HOVER_CARD, "actions-preview");
    (void)add(app, root, CUI_BRIDGE_DIALOG, "preferences");
    assert(cui_bridge_set_text(app, tip, "Open the workspace guide") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, tip, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).width == wide_width && bounds(app, sidebar).width == aside_width);
    assert(!app->nodes[tip.slot].hover_state.open && !app->nodes[card.slot].hover_state.open);

    const cui_id trigger_id = app->nodes[trigger.slot].id;
    cui_focus(app->ui, trigger_id);
    app->width = 306;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_rect narrow = bounds(app, field);
    const cui_textarea_state *state = &app->nodes[field.slot].textarea_state;
    assert(fabsf(narrow.width - (wide_width - 334)) < .01f);
    assert(bounds(app, sidebar).width == aside_width);
    assert(fabsf(bounds(app, sidebar).x - (narrow.x + narrow.width + 12)) < .01f);
    assert(fabsf(state->wrap_width - (narrow.width - 22)) < .01f && state->count > wide_rows);
    assert(cui_bounds(app->ui, app->nodes[tip.slot].id).w > 0);
    cui_bridge_event_ex event;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == tip.slot && event.checked);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &needed) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_resizable_content_reflow(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "workspace");
    const cui_bridge_node aside = add(app, root, CUI_BRIDGE_COLUMN, "navigation");
    const cui_bridge_node group = add(app, root, CUI_BRIDGE_RESIZABLE, "project-split");
    const cui_bridge_node preview = add(app, group, CUI_BRIDGE_ITEM, "preview");
    const cui_bridge_node details = add(app, group, CUI_BRIDGE_ITEM, "details");
    const cui_bridge_node notes = add(app, details, CUI_BRIDGE_TEXTAREA, "notes");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                  .width = -1,
                                                  .min_rows = 1,
                                                  .max_rows = 12};
    assert(cui_bridge_set_visual_size(app, aside, 140, 24) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, 220) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, notes, &layout) == CUI_BRIDGE_OK);
    assert(
        cui_bridge_set_text(app, notes,
                            "Review the current plan and bring questions to the next meeting. "
                            "Share a draft and make a short list of the decisions to confirm.") ==
        CUI_BRIDGE_OK);

    size_t wide_rows = 0;
    for (unsigned i = 0; i < 3; ++i) {
        app->width = i == 1 ? 480 : 640;
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const cui_bridge_rect split = bounds(app, group), left = bounds(app, preview);
        const cui_bridge_rect right = bounds(app, details), field = bounds(app, notes);
        assert(split.x == 166 && split.width == (i == 1 ? 298 : 458));
        assert(left.width == split.width / 2 && right.x == left.x + left.width);
        assert(right.width == left.width && field.width == right.width && field.x == right.x);
        const cui_textarea_state *text = &app->nodes[notes.slot].textarea_state;
        assert(text->wrap_width == field.width - 22);
        if (i == 0)
            wide_rows = text->count;
        assert(i == 1 ? text->count > wide_rows : text->count == wide_rows);
    }
    const cui_id handle =
        cui_resizable_handle_id(app->nodes[group.slot].id, app->nodes[preview.slot].id);
    cui_rect seam = cui_bounds(app->ui, handle);
    const cui_event press = {
        .type = CUI_EVENT_POINTER_DOWN, .x = seam.x + 4, .y = seam.y + seam.h / 2};
    assert(cui_queue_event(app->ui, press));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_resizable_state *state = app->nodes[group.slot].resizable_state;
    assert(state && state->active_handle == handle);
    cui_event event = press;
    event.type = CUI_EVENT_POINTER_MOVE;
    event.x += 26;
    assert(cui_queue_event(app->ui, event));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(state->dragging && bounds(app, preview).width == 255);
    assert(app->nodes[notes.slot].textarea_state.wrap_width == bounds(app, details).width - 22);
    const float prior_size = state->slots[0].size;

    app->width = 180;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, handle).w == 0 && !state->active_handle && !state->dragging);
    assert(state->slots[0].size == prior_size);
    event.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, event));
    app->width = 640;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, preview).width == prior_size && !state->active_handle);

    const cui_bridge_node summary = add(app, root, CUI_BRIDGE_TEXTAREA, "summary");
    assert(cui_bridge_textarea_configure_layout_v1(app, summary, &layout) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 2; ++i) {
        const float width = i ? 260 : 420;
        assert(cui_bridge_set_visual_size(app, group, i ? width : 0, 220) == CUI_BRIDGE_OK);
        app->width = 800;
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        assert(bounds(app, group).width == width);
        assert(bounds(app, summary).width == 608 - width);
        assert(app->nodes[summary.slot].textarea_state.wrap_width == 586 - width);
    }
    cui_bridge_destroy(app);
}

static void test_textarea_sibling_reflow(void) {
    cui_bridge_app *app = new_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "row");
    cui_bridge_node field = add(app, root, CUI_BRIDGE_TEXTAREA, "notes");
    cui_bridge_node sibling = add(app, root, CUI_BRIDGE_INPUT, "details");
    cui_bridge_textarea_layout_v1 notes = {.struct_size = sizeof notes,
                                           .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                           .width = -1,
                                           .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                           .min_rows = 1,
                                           .max_rows = 96};
    cui_bridge_input_layout_v1 details = input_layout();
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, field, &notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    char document[101];
    memset(document, 'W', sizeof document - 1);
    document[sizeof document - 1] = '\0';
    assert(cui_bridge_set_text(app, field, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *node = &app->nodes[field.slot];
    const cui_textarea_state *state = &node->textarea_state;
    const cui_bridge_rect wide = bounds(app, field);
    assert(wide.width == 416 && wide.height == 58);
    assert(state->viewport.w == 394 && state->wrap_width == 394 && state->count == 2);

    const cui_bridge_scrollbar_style_v1 hidden = {.struct_size = sizeof hidden,
                                                  .schema_version = 1,
                                                  .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, field, &hidden) == CUI_BRIDGE_OK);
    details.width = 430;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    cui_draw_list_v2 list = bridge_draw_step(app);
    const cui_bridge_rect narrow = bounds(app, field);
    assert(narrow.width == 166 && narrow.height == 138);
    assert(state->viewport.w == 144 && state->wrap_width == 144 && state->count == 6);
    size_t painted_rows = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind == CUI_DRAW_TEXT && command->payload.legacy.text.length &&
            command->payload.legacy.text.data[0] == 'W') {
            assert(command->payload.legacy.bounds.w <= state->viewport.w);
            painted_rows++;
        }
    }
    assert(painted_rows == state->count);

    cui_bridge_event_ex event;
    char result[sizeof document + 1];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, result, sizeof result, &needed) ==
           CUI_BRIDGE_EMPTY);

    /* The click uses the previously painted row. The edit and caret then
     * project into the wider allocation in the same step. */
    const size_t insert = state->lines[1].start;
    const float x = state->viewport.x + 1, y = state->viewport.y + state->line_height + 1;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    details.width = 180;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).height == wide.height && state->wrap_width == 394);
    assert(cui_focused(app->ui) == node->id && cui_edit_get_state(node->edit).cursor == insert + 1);
    cui_rect caret;
    assert(cui_text_input_rect(app->ui, &caret));
    assert(caret.y == state->viewport.y && caret.x > state->viewport.x);
    assert(caret.x + caret.w <= state->viewport.x + state->viewport.w);
    assert(cui_bridge_poll_event_ex(app, &event, result, sizeof result, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == field.slot);
    assert(strlen(result) == sizeof document && result[insert] == '!');
    assert(!memcmp(result, document, insert) && !strcmp(result + insert + 1, document + insert));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event_ex(app, &event, result, sizeof result, &needed) ==
           CUI_BRIDGE_EMPTY);

    cui_bridge_scrollbar_style_v1 visible = hidden;
    visible.visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, field, &visible) == CUI_BRIDGE_OK);
    details.width = 430;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).width == narrow.width && bounds(app, field).height == narrow.height);
    assert(state->wrap_width == 144);

    notes.flags |= CUI_BRIDGE_TEXTAREA_NO_WRAP_V1;
    assert(cui_bridge_textarea_configure_layout_v1(app, field, &notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(state->count == 1 && state->wrap_width == 144 && state->maximum_x > 0);
    const float original_range = state->maximum_x;
    details.width = 180;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bounds(app, field).width == wide.width && bounds(app, field).height == 38);
    assert(state->count == 1 && state->wrap_width == 394);
    assert(state->maximum_x == original_range - 250);
    const cui_rect track = cui_bounds(app->ui, cui_scrollbar_id(node->id, false));
    assert(track.w == 394 && track.h > 0);
    cui_bridge_destroy(app);
}

static const cui_semantic *node_semantic(cui_context *ui, cui_id id) {
    size_t count = 0;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}

static cui_rect scrollbar_paint(cui_draw_list_v2 list, uint8_t red, float radius) {
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *command = &list.commands[i];
        if (command->kind == CUI_DRAW_RECT && command->payload.legacy.color.r == red &&
            command->payload.legacy.color.g == 36 && command->payload.legacy.color.b == 58 &&
            command->payload.legacy.color.a == 255 && command->payload.legacy.bounds.h > 0) {
            assert(command->payload.legacy.radius == radius);
            return command->payload.legacy.bounds;
        }
    }
    return (cui_rect){0};
}

static void test_textarea_projected_scrollbar(void) {
    cui_bridge_app *app = new_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "row");
    cui_bridge_node field = add(app, root, CUI_BRIDGE_TEXTAREA, "notes");
    cui_bridge_node sibling = add(app, root, CUI_BRIDGE_INPUT, "details");
    const cui_bridge_textarea_layout_v1 notes = {.struct_size = sizeof notes,
                                                 .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                 .width = -1,
                                                 .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                 .min_rows = 1,
                                                 .max_rows = 3};
    cui_bridge_input_layout_v1 details = input_layout();
    cui_bridge_scrollbar_style_v1 style = {.struct_size = sizeof style,
                                           .schema_version = 1,
                                           .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1,
                                           .flags = CUI_BRIDGE_SCROLLBAR_THUMB_COLOR_V1 |
                                                    CUI_BRIDGE_SCROLLBAR_TRACK_COLOR_V1,
                                           .thickness = 9,
                                           .thumb_radius = 4,
                                           .track_radius = 2,
                                           .thumb_rgba = 0x12243aff,
                                           .track_rgba = 0x80243aff};
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, field, &notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scrollbar_style_v1(app, field, &style) == CUI_BRIDGE_OK);
    char document[101];
    memset(document, 'W', sizeof document - 1);
    document[sizeof document - 1] = '\0';
    assert(cui_bridge_set_text(app, field, document) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *node = &app->nodes[field.slot];
    const cui_textarea_state *state = &node->textarea_state;
    const cui_id id = cui_scrollbar_id(node->id, true);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(state->count == 2 && state->maximum_y == 0 && !node_semantic(app->ui, id));

    details.width = 430;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    cui_draw_list_v2 list = bridge_draw_step(app);
    assert(state->count == 6 && state->viewport.h == 60 && state->maximum_y == 60);
    const cui_semantic *bar = node_semantic(app->ui, id);
    assert(bar && !bar->disabled && bar->details.controls == node->id);
    assert(bar->bounds.x + bar->bounds.w == state->viewport.x + state->viewport.w);
    assert(bar->bounds.y == state->viewport.y && bar->bounds.w == 9 && bar->bounds.h == 60);
    assert(bar->details.maximum == 60 && bar->value == 0);
    cui_rect track = scrollbar_paint(list, 0x80, 2);
    cui_rect thumb = scrollbar_paint(list, 0x12, 4);
    assert(track.x == bar->bounds.x && track.y == bar->bounds.y && track.h == 60);
    assert(thumb.x == track.x && thumb.y == track.y && thumb.w == track.w && thumb.h == 30);

    const float x = track.x + track.w / 2, y = thumb.y + thumb.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == id);
    const float bottom = y + track.h - thumb.h;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, bottom) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, bottom) == CUI_BRIDGE_OK);
    details.width = 455;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(state->count == 7 && state->maximum_y == 80 && state->scroll_y == 60);
    bar = node_semantic(app->ui, id);
    assert(bar && bar->bounds.x == track.x - 25 && bar->value == 60 && bar->details.maximum == 80);
    const cui_rect moved = scrollbar_paint(list, 0x12, 4);
    cui_rect expected = cui_scrollbar_thumb_ex(bar->bounds, 60, 60, 140, true, 0);
    assert(moved.x == expected.x && fabsf(moved.y - expected.y) < .01f &&
           fabsf(moved.h - expected.h) < .01f);
    const cui_semantic *textbox = node_semantic(app->ui, node->id);
    assert(textbox && textbox->details.scroll_max_y == bar->details.maximum &&
           textbox->details.scroll_y == bar->value);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(state->scroll_y == 80);

    details.width = 180;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(state->count == 2 && state->maximum_y == 0 && state->scroll_y == 0);
    assert(!node_semantic(app->ui, id) && !cui_focused(app->ui));
    assert(!scrollbar_paint(list, 0x80, 2).h && !scrollbar_paint(list, 0x12, 4).h);

    style.visibility = CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1;
    style.flags |= CUI_BRIDGE_SCROLLBAR_NO_FADE_V1;
    style.idle_seconds = .1f;
    assert(cui_bridge_set_scrollbar_style_v1(app, field, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 639, 399) == CUI_BRIDGE_OK);
    details.width = 430;
    assert(cui_bridge_input_configure_layout_v1(app, sibling, &details) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(node_semantic(app->ui, id) && scrollbar_paint(list, 0x12, 4).h == 30);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .2f) == CUI_BRIDGE_OK);
    assert(!node_semantic(app->ui, id) && state->maximum_y == 60);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, state->viewport.x + 20,
                                    state->viewport.y + 20) == CUI_BRIDGE_OK);
    list = bridge_draw_step(app);
    assert(node_semantic(app->ui, id) && scrollbar_paint(list, 0x12, 4).h == 30);
    cui_bridge_event ignored;
    assert(cui_bridge_poll_event(app, &ignored) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_form_and_tree_share_width(void) {
    cui_bridge_app *app = new_app();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node split = add(app, root, CUI_BRIDGE_ROW, "workspace-panes");
    assert(cui_bridge_set_visual_size(app, split, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, split, 10) == CUI_BRIDGE_OK);
    const cui_bridge_node form = add(app, split, CUI_BRIDGE_FORM, "project-settings");
    const cui_bridge_node row = add(app, form, CUI_BRIDGE_ITEM, "project-name");
    const cui_bridge_node field = add(app, row, CUI_BRIDGE_INPUT, "name");
    assert(cui_bridge_set_text(app, row, "Project name") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, row, "The name is shown to workspace members.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, form, -1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_form_layout_v1 form_layout = {
        .struct_size = sizeof form_layout,
        .schema_version = CUI_BRIDGE_FORM_LAYOUT_V1,
        .label_width = 100,
        .inline_min_width = 240,
    };
    assert(cui_bridge_form_configure_layout_v1(app, form, &form_layout) == CUI_BRIDGE_OK);
    cui_bridge_input_layout_v1 field_layout = input_layout();
    field_layout.width = -1;
    field_layout.flags = 0;
    assert(cui_bridge_input_configure_layout_v1(app, field, &field_layout) == CUI_BRIDGE_OK);
    const cui_bridge_node fixed = add(app, split, CUI_BRIDGE_COLUMN, "spacer");
    assert(cui_bridge_set_visual_size(app, fixed, 64, 24) == CUI_BRIDGE_OK);
    const cui_bridge_node tree = add(app, split, CUI_BRIDGE_TREE, "workspace-files");
    const cui_bridge_node doc = add(app, tree, CUI_BRIDGE_ITEM, "readme");
    assert(cui_bridge_set_text(app, doc, "Workspace README") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tree, -1, 140) == CUI_BRIDGE_OK);

    for (unsigned pass = 0; pass < 3; ++pass) {
        app->width = pass == 1 ? 500 : 640;
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const cui_bridge_rect left = bounds(app, form), right = bounds(app, tree);
        const cui_bridge_rect input = bounds(app, field), middle = bounds(app, fixed);
        const float width = pass == 1 ? 192 : 262;
        assert(left.x == 16 && left.width == width && right.width == width);
        assert(middle.x == left.x + width + 10 && right.x == middle.x + 74);
        assert(input.x + input.width <= left.x + left.width);
        assert(pass == 1 ? input.x < left.x + 100 : input.x >= left.x + 100);
        assert(bounds(app, doc).width <= right.width);
        if (!pass) {
            assert(cui_queue_accessibility_action(app->ui, app->nodes[field.slot].id,
                                                  CUI_ACCESSIBILITY_FOCUS));
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        }
        assert(cui_focused(app->ui) == app->nodes[field.slot].id);
        cui_bridge_event event;
        assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    }
    cui_bridge_destroy(app);
}

int main(void) {
    test_resizable_scoped_caption_reflow();
    test_scoped_item_captions(CUI_BRIDGE_CAROUSEL);
    test_scoped_item_captions(CUI_BRIDGE_VIRTUAL_LIST);
    test_label_layout();
    test_label_logical_layout();
    test_label_wrap_anywhere();
    test_empty_sibling_reflow();
    test_floating_siblings_reflow();
    test_resizable_content_reflow();
    test_textarea_sibling_reflow();
    test_textarea_projected_scrollbar();
    test_input();
    test_composites();
    test_form_and_tree_share_width();
    test_otp_presentation_wake();
    test_sized_selection_controls();
    test_sized_text_controls();
    return 0;
}
