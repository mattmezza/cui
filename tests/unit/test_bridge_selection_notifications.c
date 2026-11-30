/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <assert.h>
#include <stdbool.h>
#include <string.h>
static cui_bridge_app *create(uint32_t events, cui_bridge_kind kind, cui_bridge_node *group,
                              cui_bridge_node *first, cui_bridge_node *second) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 800,
                                  .height = 800,
                                  .max_events = events};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, kind, "group", group) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, *group, CUI_BRIDGE_ITEM, "first", first) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, *group, CUI_BRIDGE_ITEM, "second", second) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, *first, "First") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, *second, "Second") == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_SIDEBAR)
        assert(cui_bridge_set_selected(app, *group, *first) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    return app;
}
static void queue_click(cui_bridge_app *app, cui_bridge_rect b) {
    assert(b.width > 0 && b.height > 0);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, b.x + b.width / 2,
                                    b.y + b.height / 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, b.x + b.width / 2,
                                    b.y + b.height / 2) == CUI_BRIDGE_OK);
}
static void target(cui_bridge_app *app, cui_bridge_node value) {
    cui_bridge_rect b;
    assert(cui_bridge_node_bounds(app, value, &b) == CUI_BRIDGE_OK);
    queue_click(app, b);
}
static void open(cui_bridge_app *app, cui_bridge_node group) {
    target(app, group);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}
static void activate(cui_bridge_app *app, cui_bridge_kind kind, cui_bridge_node group,
                     cui_bridge_node item, uint32_t index, cui_bridge_status expected) {
    if (kind == CUI_BRIDGE_SELECT || kind == CUI_BRIDGE_MENU)
        open(app, group);
    if (kind == CUI_BRIDGE_STEPPER) {
        cui_bridge_rect b;
        assert(cui_bridge_numeric_part_bounds(app, group, index, &b) == CUI_BRIDGE_OK);
        queue_click(app, b);
    } else
        target(app, item);
    assert(cui_bridge_step(app, .016f) == expected);
}
static void empty(cui_bridge_app *app) {
    cui_bridge_notification_v1 value;
    char text[4097];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_EMPTY);
}
static cui_bridge_notification_v1 poll(cui_bridge_app *app, bool old, uint32_t mask) {
    cui_bridge_notification_v1 value;
    char text[4097];
    uint32_t required;
    cui_bridge_status status =
        old ? cui_bridge_poll_notification_v1(app, sizeof value, &value, text, sizeof text,
                                              &required)
            : cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text,
                                                    sizeof text, &required);
    assert(status == CUI_BRIDGE_OK && !text[0] && required == 1);
    assert(value.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           value.legacy.value == value.legacy.selected.slot);
    return value;
}
static void producers(void) {
    cui_bridge_kind kinds[] = {CUI_BRIDGE_RADIO_GROUP, CUI_BRIDGE_TABS, CUI_BRIDGE_SELECT,
                               CUI_BRIDGE_LIST, CUI_BRIDGE_STEPPER};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        cui_bridge_node group, first, second;
        cui_bridge_app *app = create(16, kinds[i], &group, &first, &second);
        empty(app);
        activate(app, kinds[i], group, second, 2, CUI_BRIDGE_OK);
        /* A subsequent application commit must not rewrite the queued handle. */
        assert(cui_bridge_set_selected(app, group, first) == CUI_BRIDGE_OK);
        cui_bridge_notification_v1 value = poll(app, false, CUI_BRIDGE_VALUE_SELECTION_V1);
        assert(value.node_kind == (uint32_t)kinds[i] && value.node.slot == group.slot);
        assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
               value.payload.selected.slot == second.slot);
        assert(value.payload.selected.generation == second.generation &&
               value.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
        assert(!memcmp(&value.payload.selected, &value.legacy.selected, sizeof second));
        empty(app);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        activate(app, kinds[i], group, second, 2, CUI_BRIDGE_OK);
        value = poll(app, true, 0);
        assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
               value.legacy.selected.slot == second.slot);
        activate(app, kinds[i], group, first, 1, CUI_BRIDGE_OK);
        value = poll(app, false, CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1);
        assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
               value.legacy.selected.slot == first.slot);
        if (kinds[i] != CUI_BRIDGE_SELECT) {
            assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            activate(app, kinds[i], group, second, 2, CUI_BRIDGE_OK);
            empty(app);
        } else {
            open(app, group);
            assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
            target(app, second);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            empty(app);
        }
        assert(cui_bridge_set_selected(app, group, group) == CUI_BRIDGE_INVALID_ARGUMENT);
        cui_bridge_destroy(app);
        assert(value.legacy.selected.generation == first.generation);
    }
}
static void repeated_and_aggregate(void) {
    cui_bridge_node group, first, second;
    cui_bridge_app *app = create(8, CUI_BRIDGE_LIST, &group, &first, &second);
    activate(app, CUI_BRIDGE_LIST, group, first, 1, CUI_BRIDGE_OK);
    cui_bridge_notification_v1 value = poll(app, false, CUI_BRIDGE_VALUE_SELECTION_V1);
    assert(value.payload.selected.slot ==
           first.slot); /* Existing same-item activation notification. */
    activate(app, CUI_BRIDGE_LIST, group, second, 2, CUI_BRIDGE_OK);
    activate(app, CUI_BRIDGE_LIST, group, first, 1, CUI_BRIDGE_OK);
    char text[32];
    uint32_t required;
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK &&
           legacy.selected.slot == second.slot);
    value = poll(app, false, CUI_BRIDGE_VALUE_SELECTION_V1);
    assert(value.payload.selected.slot == first.slot);
    assert(cui_bridge_set_selected(app, group, (cui_bridge_node){0}) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app); /* Clear setter is silent. */
    cui_bridge_destroy(app);
    app = create(8, CUI_BRIDGE_SELECT, &group, &first, &second);
    open(app, group);
    target(app, second);
    target(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);
    /* Existing Select final aggregate suppresses a return to initial value. */
    cui_bridge_destroy(app);
}
static void lifetime_capacity_overflow(void) {
    cui_bridge_node group, first, second;
    cui_bridge_app *app = create(1, CUI_BRIDGE_LIST, &group, &first, &second);
    activate(app, CUI_BRIDGE_LIST, group, second, 2, CUI_BRIDGE_OK);
    activate(app, CUI_BRIDGE_LIST, group, first, 1, CUI_BRIDGE_CAPACITY);
    cui_bridge_node current;
    assert(cui_bridge_get_selected(app, group, &current) == CUI_BRIDGE_OK &&
           current.slot == first.slot);
    assert(cui_bridge_node_remove(app, second) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "replacement", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == second.slot && replacement.generation != second.generation);
    cui_bridge_notification_v1 value, before;
    memset(&value, 0xa5, sizeof value);
    before = value;
    char text[8] = "same";
    uint32_t required = 77;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, UINT32_MAX, &value, text,
                                                 sizeof text,
                                                 &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof value - 1, CUI_BRIDGE_VALUE_SELECTION_V1, &value, text, sizeof text,
               &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(required == 77 && !memcmp(&value, &before, sizeof value) && !strcmp(text, "same"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &value, text, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !memcmp(&value, &before, sizeof value) && !strcmp(text, "same"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, CUI_BRIDGE_VALUE_SELECTION_V1,
                                                 &value, text, 1, &required) == CUI_BRIDGE_OK);
    assert(value.payload.selected.slot == second.slot &&
           value.payload.selected.generation == second.generation);
    assert(value.payload.selected.generation != replacement.generation);
    empty(app);
    cui_bridge_destroy(app);
    assert(value.payload.selected.generation == second.generation);
}
static void open_commands(cui_bridge_app *app, cui_bridge_kind kind, cui_bridge_node group) {
    if (kind == CUI_BRIDGE_DROPDOWN_BUTTON) {
        cui_bridge_rect trigger;
        assert(cui_bridge_dropdown_part_bounds(app, group, 1, &trigger) == CUI_BRIDGE_OK);
        queue_click(app, trigger);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    } else {
        open(app, group);
    }
}

static void legacy_command_views(void) {
    cui_bridge_node group, first, second;
    cui_bridge_app *app = create(8, CUI_BRIDGE_MENU, &group, &first, &second);
    activate(app, CUI_BRIDGE_MENU, group, second, 2, CUI_BRIDGE_OK);
    cui_bridge_notification_v1 value = poll(app, false, CUI_BRIDGE_VALUE_SELECTION_V1);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           value.legacy.selected.slot == second.slot);
    cui_bridge_destroy(app);
    app = create(8, CUI_BRIDGE_DROPDOWN_BUTTON, &group, &first, &second);
    open_commands(app, CUI_BRIDGE_DROPDOWN_BUTTON, group);
    target(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    value = poll(app, false, CUI_BRIDGE_VALUE_SELECTION_V1);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           value.legacy.selected.slot == second.slot);
    open_commands(app, CUI_BRIDGE_DROPDOWN_BUTTON, group);
    target(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    value = poll(app, true, 0);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           value.legacy.selected.slot == first.slot);
    open_commands(app, CUI_BRIDGE_DROPDOWN_BUTTON, group);
    target(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex legacy;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.selected.slot == second.slot &&
           legacy.selected.generation == second.generation && legacy.value == second.slot &&
           legacy.frame_sequence > value.frame_sequence && required == 1 && !text[0]);
    empty(app);
    cui_bridge_destroy(app);
}

static cui_bridge_notification_v1 read_menu_notification(cui_bridge_app *app) {
    cui_bridge_notification_v1 value;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &value, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(value.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && value.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           value.frame_sequence && value.frame_sequence == value.legacy.frame_sequence &&
           required == 1 && !text[0] && !value.text_length && !value.legacy.text_length);
    return value;
}

static void check_menu_command(cui_bridge_notification_v1 value, cui_bridge_kind kind,
                               cui_bridge_node group, cui_bridge_node item, uint32_t source,
                               uint32_t index) {
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND && value.node_kind == kind);
    assert(value.node.slot == group.slot && value.node.generation == group.generation);
    assert(value.legacy.type == CUI_BRIDGE_EVENT_CHANGE && value.legacy.value == item.slot &&
           value.legacy.selected.slot == item.slot &&
           value.legacy.selected.generation == item.generation);
    assert(value.payload.menu_command.command.slot == item.slot &&
           value.payload.menu_command.command.generation == item.generation);
    assert(value.payload.menu_command.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(value.payload.menu_command.source == source &&
           value.payload.menu_command.event_index == index);
}

static void menu_commands(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_MENU, CUI_BRIDGE_DROPDOWN_BUTTON};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        const cui_bridge_kind kind = kinds[i];
        cui_bridge_node group, first, second;
        cui_bridge_app *app = create(8, kind, &group, &first, &second);
        if (kind == CUI_BRIDGE_DROPDOWN_BUTTON) {
            cui_bridge_rect action;
            assert(cui_bridge_dropdown_part_bounds(app, group, 0, &action) == CUI_BRIDGE_OK);
            queue_click(app, action);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        }
        open_commands(app, kind, group);
        target(app, first); /* Activating the currently stored command must still report it. */
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        if (kind == CUI_BRIDGE_DROPDOWN_BUTTON) {
            cui_bridge_notification_v1 action = read_menu_notification(app);
            assert(action.payload_kind == CUI_BRIDGE_PAYLOAD_NONE &&
                   action.legacy.type == CUI_BRIDGE_EVENT_CLICK && !action.legacy.selected.slot);
        }
        check_menu_command(read_menu_notification(app), kind, group, first,
                           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
        empty(app);

        open_commands(app, kind, group);
        empty(app);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        check_menu_command(read_menu_notification(app), kind, group, first,
                           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
        empty(app);

        open_commands(app, kind, group);
        assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
        target(app, second);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        empty(app);
        assert(cui_bridge_set_selected(app, group, second) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        empty(app);
        cui_bridge_destroy(app);
    }
}

static void menu_aggregate_and_lifetime(void) {
    cui_bridge_node group, first, second, replacement;
    cui_bridge_app *app = create(1, CUI_BRIDGE_MENU, &group, &first, &second);
    open_commands(app, CUI_BRIDGE_MENU, group);
    target(app, first);
    target(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    open_commands(app, CUI_BRIDGE_MENU, group);
    target(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    cui_bridge_node current;
    assert(cui_bridge_get_selected(app, group, &current) == CUI_BRIDGE_OK &&
           current.slot == first.slot);
    assert(cui_bridge_node_remove(app, second) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "replacement", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == second.slot && replacement.generation != second.generation);

    cui_bridge_notification_v1 before, value;
    memset(&before, 0xa5, sizeof before);
    memcpy(&value, &before, sizeof value);
    char text = 'x';
    uint32_t required = 0;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &value, &text, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && text == 'x' && !memcmp(&value, &before, sizeof value));
    value = read_menu_notification(app);
    check_menu_command(value, CUI_BRIDGE_MENU, group, second,
                       CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    empty(app);
    open_commands(app, CUI_BRIDGE_MENU, group);
    target(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, group) == CUI_BRIDGE_OK);
    empty(app);
    cui_bridge_destroy(app);
    assert(value.payload.menu_command.command.generation == second.generation);
}

static void combined_notification_views(void) {
    cui_bridge_status status;
    cui_bridge_app *app =
        cui_bridge_create(&(cui_bridge_options){.struct_size = sizeof(cui_bridge_options),
                                                .abi_version = CUI_BRIDGE_ABI_VERSION,
                                                .backend = CUI_BRIDGE_BACKEND_NONE,
                                                .width = 800,
                                                .height = 600},
                          &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, menu, command, field, group, button;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_MENU, "menu", &menu) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, menu, CUI_BRIDGE_ITEM, "command", &command) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, menu, "Export") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, command, "CSV") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_INPUT, "name", &field) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON_GROUP, "group", &group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "grid", &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "Grid") == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1,
                                                    NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    activate(app, CUI_BRIDGE_MENU, menu, command, 0, CUI_BRIDGE_OK);
    open(app, field);
    assert(cui_bridge_queue_text(app, "Report") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    open(app, button);

    const uint32_t mask = CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
    cui_bridge_button_group_notification_v1 note;
    char text[16];
    uint32_t bytes, count;
    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, mask, &note, text,
                                                        sizeof text, &bytes, NULL, 0,
                                                        &count) == CUI_BRIDGE_OK);
    assert(bytes == 1 && !text[0] && count == 0 && !note.change.mode);
    check_menu_command(note.notification, CUI_BRIDGE_MENU, menu, command,
                       CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    uint64_t menu_frame = note.notification.frame_sequence;

    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, mask, &note, text,
                                                        sizeof text, &bytes, NULL, 0,
                                                        &count) == CUI_BRIDGE_OK);
    assert(note.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT &&
           note.notification.node.slot == field.slot &&
           note.notification.frame_sequence > menu_frame && bytes == sizeof("Report") &&
           !strcmp(text, "Report") && count == 0 && !note.change.mode);
    uint64_t text_frame = note.notification.frame_sequence;

    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, mask, &note, text,
                                                        sizeof text, &bytes, NULL, 0,
                                                        &count) == CUI_BRIDGE_OK);
    assert(note.notification.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           note.notification.payload_kind == CUI_BRIDGE_PAYLOAD_NONE &&
           note.notification.node.slot == button.slot &&
           note.notification.frame_sequence > text_frame && count == 0 && !note.change.mode);
    uint64_t click_frame = note.notification.frame_sequence;

    unsigned char untouched[sizeof note];
    memset(untouched, 0xA5, sizeof untouched);
    memcpy(&note, untouched, sizeof note);
    text[0] = 'x';
    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, mask, &note, text,
                                                        sizeof text, &bytes, NULL, 0,
                                                        &count) == CUI_BRIDGE_CAPACITY);
    assert(bytes == 1 && count == 1 && text[0] == 'x' && !memcmp(&note, untouched, sizeof note));
    cui_bridge_node selected;
    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, mask, &note, text,
                                                        sizeof text, &bytes, &selected, 1,
                                                        &count) == CUI_BRIDGE_OK);
    assert(note.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           note.notification.node.slot == group.slot &&
           note.notification.frame_sequence == click_frame &&
           note.change.mode == CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1 &&
           note.change.selected_count == 1 && count == 1 && selected.slot == button.slot &&
           selected.generation == button.generation);
    empty(app);

    activate(app, CUI_BRIDGE_MENU, menu, command, 0, CUI_BRIDGE_OK);
    cui_bridge_notification_v1 old = poll(app, true, 0);
    assert(old.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           old.legacy.selected.generation == command.generation &&
           old.legacy.selected.slot == command.slot);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_combobox_notice(cui_bridge_notification_v1 value, cui_bridge_node group,
                                  cui_bridge_node selected, uint32_t reason) {
    assert(value.kind == CUI_BRIDGE_NOTIFY_CHANGE && value.node_kind == CUI_BRIDGE_COMBOBOX);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
           value.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && value.frame_sequence);
    assert(value.node.slot == group.slot && value.node.generation == group.generation);
    assert(value.payload.combobox.reason == reason &&
           value.payload.combobox.selected.slot == selected.slot &&
           value.payload.combobox.selected.generation == selected.generation);
    assert(value.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           value.legacy.selected.slot == selected.slot &&
           value.legacy.selected.generation == selected.generation &&
           value.legacy.value == selected.slot &&
           value.legacy.frame_sequence == value.frame_sequence);
}

static void combobox_legacy_projection(void) {
    cui_bridge_node group, first, second;
    cui_bridge_app *app = create(8, CUI_BRIDGE_COMBOBOX, &group, &first, &second);
    cui_bridge_notification_v1 value;
    target(app, group);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "Second") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    char text[4097];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof value, &value, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && !strcmp(text, "Second"));
    const unsigned char inactive[sizeof value.payload] = {0};
    assert(!memcmp(&value.payload, inactive, sizeof inactive));
    assert(value.legacy.selected.slot == first.slot &&
           value.legacy.selected.generation == first.generation);
    target(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof value, CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_TEXT_V1, &value,
               text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           value.legacy.selected.slot == second.slot);
    assert(!memcmp(&value.payload, inactive, sizeof inactive));

    assert(cui_bridge_set_text(app, group, "") == CUI_BRIDGE_OK);
    open(app, group);
    target(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, CUI_BRIDGE_VALUE_COMBOBOX_V1,
                                                 &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    check_combobox_notice(value, group, first, CUI_BRIDGE_COMBOBOX_SELECTION_V1);
    assert(required == 1 && !text[0]);
    empty(app);
    cui_bridge_destroy(app);
}
static void queue_combobox_query_and_enter(cui_bridge_app *app, cui_bridge_node group) {
    open(app, group);
    assert(cui_bridge_queue_text(app, "S") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "ec") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
}

static void combobox_modal_escape(void) {
    const cui_bridge_options opts = {.struct_size = sizeof opts,
                                     .abi_version = CUI_BRIDGE_ABI_VERSION,
                                     .width = 640,
                                     .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&opts, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, modal, body, group, first, second;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DIALOG, "Fruit selection", &modal) ==
           CUI_BRIDGE_OK);
    const cui_bridge_dialog_config_v1 dialog = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 360, .height = 260, .margin = 12};
    assert(cui_bridge_dialog_configure_v1(app, modal, sizeof dialog, &dialog) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_slot_create_v1(app, modal, CUI_BRIDGE_DIALOG_BODY_V1, "body", &body) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, body, CUI_BRIDGE_COMBOBOX, "Find fruit", &group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "apple", &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "banana", &second) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, first, "Apple") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, second, "Banana") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, group, second) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, group, "App") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    open(app, group);
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, first, &bounds) == CUI_BRIDGE_OK);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    uint32_t visible;
    assert(cui_bridge_get_open(app, modal, &visible) == CUI_BRIDGE_OK && visible);
    assert(cui_bridge_node_bounds(app, first, &bounds) == CUI_BRIDGE_INVALID_STATE);
    char query[8];
    uint32_t required;
    assert(cui_bridge_get_text(app, group, query, sizeof query, &required) == CUI_BRIDGE_OK);
    assert(required == 4 && !strcmp(query, "App"));
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, group, &selected) == CUI_BRIDGE_OK &&
           selected.slot == second.slot);
    cui_bridge_notification_v1 notice;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, CUI_BRIDGE_VALUE_COMBOBOX_V1,
                                                 &notice, query, sizeof query,
                                                 &required) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, modal, &visible) == CUI_BRIDGE_OK && !visible);
    cui_bridge_destroy(app);
}

static void combobox_typed_reasons(void) {
    const uint32_t mask = CUI_BRIDGE_VALUE_COMBOBOX_V1;
    cui_bridge_node group, first, second;
    cui_bridge_app *app = create(8, CUI_BRIDGE_COMBOBOX, &group, &first, &second);
    queue_combobox_query_and_enter(app, group);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_node current;
    assert(cui_bridge_get_selected(app, group, &current) == CUI_BRIDGE_OK &&
           current.slot == second.slot);
    /* Reuse the selected slot and replace query bytes before either poll. */
    assert(cui_bridge_set_text(app, group, "next") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, second) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "replacement", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == second.slot && replacement.generation != second.generation);

    cui_bridge_notification_v1 value, before;
    memset(&value, 0xa5, sizeof value);
    before = value;
    char text[12] = "untouched";
    uint32_t required = 0;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text, 3,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 4 && !memcmp(&value, &before, sizeof value) && !strcmp(text, "untouched"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text, required,
                                                 &required) == CUI_BRIDGE_OK);
    check_combobox_notice(value, group, first, CUI_BRIDGE_COMBOBOX_QUERY_V1);
    assert(!strcmp(text, "Sec") && value.text_length == 3 && value.legacy.text_length == 3);
    const uint64_t frame = value.frame_sequence;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    check_combobox_notice(value, group, second, CUI_BRIDGE_COMBOBOX_SELECTION_V1);
    assert(value.frame_sequence == frame && !strcmp(text, "Sec"));
    empty(app);

    /* A programmatic edit is silent. A UTF-8 query with no selection is not. */
    assert(cui_bridge_set_text(app, group, "") == CUI_BRIDGE_OK);
    open(app, group);
    assert(cui_bridge_queue_text(app, "\xc3\xa9") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    check_combobox_notice(value, group, (cui_bridge_node){0}, CUI_BRIDGE_COMBOBOX_QUERY_V1);
    assert(!strcmp(text, "\xc3\xa9") && value.text_length == 2 && required == 3);
    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "silent") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);
    cui_bridge_destroy(app);

    /* A full queue keeps the earlier Query even though Selection was applied. */
    app = create(1, CUI_BRIDGE_COMBOBOX, &group, &first, &second);
    queue_combobox_query_and_enter(app, group);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_get_selected(app, group, &current) == CUI_BRIDGE_OK &&
           current.slot == second.slot);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    check_combobox_notice(value, group, first, CUI_BRIDGE_COMBOBOX_QUERY_V1);
    empty(app);
    cui_bridge_destroy(app);
}

static void sidebar_focus_carries_into_bridge(void) {
    cui_bridge_node sidebar, rows[6];
    cui_bridge_app *app = create(16, CUI_BRIDGE_SIDEBAR, &sidebar, &rows[0], &rows[1]);
    const char *keys[] = {"Projects", "Reports", "Billing", "Settings"};
    for (size_t i = 2; i < 6; ++i) {
        const char *key = keys[i - 2];
        assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_ITEM, key, &rows[i]) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, rows[i], key) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_visual_size(app, sidebar, 240, 112) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect viewport;
    assert(cui_bridge_node_bounds(app, sidebar, &viewport) == CUI_BRIDGE_OK);
    target(app, rows[0]);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    for (size_t i = 1; i < 6; ++i) {
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_TAB, 0, 0) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect bounds;
        assert(cui_bridge_node_bounds(app, rows[i], &bounds) == CUI_BRIDGE_OK && bounds.height > 0);
        assert(bounds.y >= viewport.y - .01f &&
               bounds.y + bounds.height <= viewport.y + viewport.height + .01f);
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK &&
               selected.slot == rows[0].slot);
    }
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK &&
           selected.slot == rows[5].slot);
    cui_bridge_destroy(app);
}
int main(void) {
    const uint32_t required_payloads =
        CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |
        CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
        CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
    assert((cui_bridge_notification_value_payloads_v1() & required_payloads) == required_payloads);
    producers();
    repeated_and_aggregate();
    lifetime_capacity_overflow();
    legacy_command_views();
    menu_commands();
    menu_aggregate_and_lifetime();
    combined_notification_views();
    combobox_legacy_projection();
    combobox_typed_reasons();
    combobox_modal_escape();
    sidebar_focus_carries_into_bridge();
    return 0;
}
