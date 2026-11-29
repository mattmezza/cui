/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include <assert.h>

static cui_draw_list submitted;
static cui_draw_list capture_frame(cui_context *ui) {
    submitted = cui_end_frame(ui);
    return submitted;
}

#define CUI_BRIDGE_BUILD 1
#define cui_end_frame capture_frame
#include "../../src/bridge/cui_bridge.c"
#undef cui_end_frame

static cui_bridge_app *start(uint32_t max_events) {
    cui_bridge_options options = {.struct_size = sizeof(options),
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .max_events = max_events,
                                  .width = 680,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1);
    return app;
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static bool same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void key(cui_bridge_app *app, cui_bridge_key_phase phase, cui_bridge_key code, uint32_t mods,
                uint32_t repeat) {
    assert(cui_bridge_queue_key(app, phase, code, mods, repeat) == CUI_BRIDGE_OK);
}

static void enter(cui_bridge_app *app, uint32_t mods) {
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, mods, 0);
}

static void focus(cui_bridge_app *app, cui_bridge_node field, bool nested) {
    cui_id id = bridge_node(app, field)->id;
    cui_rect r = cui_bounds(app->ui, nested ? bridge_input_group_field_id(id) : id);
    assert(r.w > 20 && r.h >= 20);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, r.x + 10, r.y + 10) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, r.x + 10, r.y + 10) ==
           CUI_BRIDGE_OK);
}

static const uint32_t mask = CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_TEXT_V1;

static void empty_at(cui_bridge_app *app, int line) {
    uint32_t required;
    char text[32];
    cui_bridge_notification_v1 n = {0};
    const cui_bridge_status status = cui_bridge_poll_value_notification_v1(
        app, sizeof(n), mask, &n, text, sizeof(text), &required);
    if (status != CUI_BRIDGE_EMPTY)
        fprintf(stderr, "line %d: expected empty, got status=%d kind=%u payload=%u slot=%u\n", line,
                status, n.kind, n.payload_kind, n.node.slot);
    assert(status == CUI_BRIDGE_EMPTY);
}

#define empty(app) empty_at((app), __LINE__)

static cui_bridge_notification_v1 next(cui_bridge_app *app, cui_bridge_node node,
                                       const char *expected) {
    uint32_t required = 0;
    char text[96];
    cui_bridge_notification_v1 n;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof(n), mask, &n, text, sizeof(text),
                                                 &required) == CUI_BRIDGE_OK);
    assert(same_node(n.node, node) && same_node(n.legacy.node, node));
    assert(n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && n.frame_sequence == n.legacy.frame_sequence);
    assert(n.text_length == n.legacy.text_length && required == strlen(expected) + 1);
    assert(n.text_length + 1 == required && !strcmp(text, expected));
    return n;
}

static uint64_t submit(cui_bridge_app *app, cui_bridge_node node, const char *expected,
                       uint32_t index, uint32_t mods) {
    cui_bridge_notification_v1 n = next(app, node, expected);
    assert(n.kind == CUI_BRIDGE_NOTIFY_SUBMIT && n.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT);
    assert(n.legacy.type == CUI_BRIDGE_EVENT_SUBMIT && !n.legacy.checked && !n.legacy.value &&
           !n.legacy.selected.slot && !n.legacy.selected.generation);
    const cui_bridge_input_submit_notice_v1 s = n.payload.input_submit;
    assert(s.flags == (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 |
                       CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1));
    assert(s.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 && s.event_index == index &&
           s.modifiers == mods);
    return n.frame_sequence;
}

static void check_field(cui_bridge_kind kind, bool form) {
    cui_bridge_app *app = start(8);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node parent = root;
    if (form) {
        parent = child(app, root, CUI_BRIDGE_FORM, "form");
        parent = child(app, parent, CUI_BRIDGE_ITEM, "field row");
    }
    cui_bridge_node field = child(app, parent, kind, "title");
    bool nested = kind == CUI_BRIDGE_INPUT_GROUP;
    cui_bridge_node addon = {0};
    if (nested) {
        addon = child(app, field, CUI_BRIDGE_ITEM, "apply");
        assert(cui_bridge_set_text(app, addon, "Apply") == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_text(app, field, "A") == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, nested);
    enter(app, 0);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0);
    step(app);
    empty(app); /* Default step does not acquire new events. */
    assert(cui_bridge_input_set_submit_notifications_v1(app, root, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    enter(app, CUI_BRIDGE_MOD_SHIFT);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, CUI_BRIDGE_MOD_CTRL, 1);
    assert(cui_bridge_queue_text(app, "é") == CUI_BRIDGE_OK);
    enter(app, CUI_BRIDGE_MOD_CTRL);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0);
    if (nested)
        focus(app, addon, false);
    step(app);
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, field, "Later write") == CUI_BRIDGE_OK);

    char small[1] = {'#'};
    uint32_t required = 0;
    cui_bridge_notification_v1 n = {.struct_size = 41};
    assert(cui_bridge_poll_value_notification_v1(app, sizeof(n), mask, &n, small, sizeof(small),
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 2 && small[0] == '#' && n.struct_size == 41);
    const uint64_t frame = submit(app, field, "A", 0, CUI_BRIDGE_MOD_SHIFT);
    assert(frame);
    assert(submit(app, field, "Aé", 3, CUI_BRIDGE_MOD_CTRL) == frame);
    n = next(app, field, "Aé!");
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT &&
           n.legacy.type == CUI_BRIDGE_EVENT_CHANGE && n.frame_sequence == frame);
    if (nested) {
        n = next(app, addon, "");
        assert(n.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && n.payload_kind == CUI_BRIDGE_PAYLOAD_NONE &&
               n.legacy.type == CUI_BRIDGE_EVENT_CLICK && n.frame_sequence == frame);
    }
    empty(app);
    focus(app, field, nested);
    enter(app, 0);
    step(app);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_projection_and_eligibility(void) {
    cui_bridge_app *app = start(8);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node field = child(app, root, CUI_BRIDGE_INPUT, "field");
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, false);
    step(app);

    assert(cui_queue_event(
        app->ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER, .ime_composing = true}));
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                .key = CUI_KEY_ENTER,
                                                .prefer_character_input = true}));
    enter(app, 0);
    step(app);
    submit(app, field, "", 2, 0);
    empty(app);

    enter(app, 0);
    assert(cui_bridge_queue_text(app, "Arrival") == CUI_BRIDGE_OK);
    step(app);
    char text[32];
    uint32_t required;
    cui_bridge_notification_v1 notification;
    assert(cui_bridge_poll_notification_v1(app, sizeof(notification), &notification, text,
                                           sizeof(text), &required) == CUI_BRIDGE_OK);
    assert(notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notification.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && !strcmp(text, "Arrival"));
    empty(app);

    enter(app, CUI_BRIDGE_MOD_ALT);
    step(app);
    cui_bridge_event_ex ordinary;
    assert(cui_bridge_poll_event_ex(app, &ordinary, text, sizeof(text), &required) ==
           CUI_BRIDGE_OK);
    assert(ordinary.type == CUI_BRIDGE_EVENT_SUBMIT && same_node(ordinary.node, field) &&
           !strcmp(text, "Arrival"));
    empty(app);

    const cui_bridge_input_layout_v1 readonly = {.struct_size = sizeof(readonly),
                                                 .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                                 .flags = CUI_BRIDGE_INPUT_READONLY_V1};
    assert(cui_bridge_input_configure_layout_v1(app, field, &readonly) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "ignored") == CUI_BRIDGE_OK);
    enter(app, 0);
    step(app);
    submit(app, field, "Arrival", 1, 0);
    empty(app);

    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    enter(app, 0);
    step(app);
    empty(app);
    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, false);
    enter(app, 0);
    step(app);
    assert(app->event_count == 1);
    assert(cui_bridge_node_remove(app, field) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_STALE_HANDLE);
    empty(app);
    cui_bridge_node replacement = child(app, root, CUI_BRIDGE_INPUT, "replacement");
    assert(replacement.slot == field.slot);
    step(app);
    focus(app, replacement, false);
    enter(app, 0);
    step(app);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_omitted_and_inert(void) {
    cui_bridge_app *app = start(8);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node panel = child(app, root, CUI_BRIDGE_COLLAPSIBLE, "Notes panel");
    cui_bridge_node field = child(app, panel, CUI_BRIDGE_INPUT, "notes");
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, false);
    enter(app, 0);
    assert(cui_bridge_set_open(app, panel, 0) == CUI_BRIDGE_OK);
    step(app);
    empty(app);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    empty(app);

    cui_bridge_node dialog = child(app, root, CUI_BRIDGE_DIALOG, "Modal");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1 |
                                                         CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1,
                                                .width = 200,
                                                .height = 120,
                                                .margin = 12};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof(config), &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, false);
    enter(app, 0);
    step(app);
    assert(next(app, dialog, "").kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_capacity(void) {
    cui_bridge_app *app = start(2);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node field = child(app, root, CUI_BRIDGE_INPUT, "field");
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    focus(app, field, false);
    assert(cui_bridge_queue_text(app, "prior") == CUI_BRIDGE_OK);
    step(app);
    enter(app, 0);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    enter(app, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(next(app, field, "prior").kind == CUI_BRIDGE_NOTIFY_CHANGE);
    submit(app, field, "prior", 0, 0);
    empty(app);
    char text[8];
    uint32_t needed;
    assert(cui_bridge_get_text(app, field, text, sizeof(text), &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(text, "prior!"));
    enter(app, 0);
    step(app);
    submit(app, field, "prior!", 0, 0);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_password_presentation(cui_bridge_app *app, cui_id id,
                                        cui_text_input_purpose purpose, size_t scalars) {
    cui_text_input_state state;
    assert(cui_get_text_input_config(app->ui, &state));
    assert(state.owner == id && state.explicit_config && !state.multiline &&
           state.config.type == CUI_TEXT_INPUT_PASSWORD_HIDDEN && state.config.purpose == purpose);
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    bool field_found = false;
    for (size_t i = 0; i < count; i++) {
        if (nodes[i].id != id)
            continue;
        assert(nodes[i].details.password && nodes[i].details.secret && !nodes[i].value);
        assert(nodes[i].role == CUI_ROLE_TEXTBOX &&
               nodes[i].name.length == sizeof "Access key" - 1 &&
               !memcmp(nodes[i].name.data, "Access key", nodes[i].name.length));
        field_found = true;
    }
    assert(field_found);
    const char bullet[] = "•";
    bool mask_found = false;
    for (size_t i = 0; i < submitted.count; i++) {
        if (submitted.commands[i].type != CUI_DRAW_TEXT)
            continue;
        cui_str value = submitted.commands[i].text;
        for (size_t j = 0; j + 3 <= value.length; j++)
            assert(memcmp(value.data + j, "pri", 3) && memcmp(value.data + j, "ime", 3));
        if (value.length == scalars * (sizeof bullet - 1) && value.data[0] == bullet[0]) {
            for (size_t j = 0; j < value.length; j += sizeof bullet - 1)
                assert(!memcmp(value.data + j, bullet, sizeof bullet - 1));
            mask_found = true;
        }
    }
    assert(mask_found);
}

static cui_bridge_notification_v1 next_password(cui_bridge_app *app, cui_bridge_node field,
                                                cui_bridge_kind kind, uint32_t expected) {
    char text[2] = {'?', '!'};
    uint32_t required, selected;
    cui_bridge_collection_notification_v1 record;
    assert(app->event_count && !app->event_payloads[app->event_head].text);
    assert(cui_bridge_poll_collection_notification_v2(
               app, sizeof record, mask | CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2, &record, text,
               sizeof text, &required, NULL, 0, &selected, NULL) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 n = record.notification;
    assert(required == 1 && selected == 0 && !text[0] && text[1] == '!');
    assert(same_node(n.node, field) && same_node(n.legacy.node, field) && n.node_kind == kind);
    assert(n.frame_sequence == n.legacy.frame_sequence && n.frame_sequence > 0 &&
           n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    assert(n.payload_kind == expected && !n.text_length && !n.legacy.text_length);
    return n;
}

static void check_password(cui_bridge_kind kind) {
    bool group = kind == CUI_BRIDGE_INPUT_GROUP;
    uint32_t purpose =
        group ? CUI_BRIDGE_INPUT_NEW_PASSWORD_V1 : CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1;
    cui_text_input_purpose native_purpose =
        group ? CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD : CUI_TEXT_INPUT_PURPOSE_PASSWORD;
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2);
    cui_bridge_app *app = start(3);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node field = child(app, root, kind, "Access key");
    assert(cui_bridge_input_enable_password_v1(app, field, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_input_enable_password_v1(app, field, purpose) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, field, "prié") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_enable_password_v1(app, field, purpose) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_enable_password_v1(app, field,
                                               group ? CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1
                                                     : CUI_BRIDGE_INPUT_NEW_PASSWORD_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    step(app);
    focus(app, field, group);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0);
    step(app);
    cui_id id = bridge_node(app, field)->id;
    if (group)
        id = bridge_input_group_field_id(id);
    check_password_presentation(app, id, native_purpose, 4);

    assert(cui_queue_event(
        app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = id}));
    step(app);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_UPDATE,
                                                .composition_target = id,
                                                .text_data = "ime",
                                                .text_length = 3,
                                                .composition_cursor = 3}));
    step(app);
    check_password_presentation(app, id, native_purpose, 7);
    assert(cui_queue_event(
        app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_CANCEL, .composition_target = id}));
    step(app);
    empty(app);

    enter(app, CUI_BRIDGE_MOD_SHIFT);
    assert(cui_bridge_queue_text(app, "x") == CUI_BRIDGE_OK);
    enter(app, 0);
    step(app);
    uint64_t frame = 0;
    for (unsigned i = 0; i < 2; i++) {
        cui_bridge_notification_v1 n =
            next_password(app, field, kind, CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT);
        assert(n.kind == CUI_BRIDGE_NOTIFY_SUBMIT && n.legacy.type == CUI_BRIDGE_EVENT_SUBMIT);
        cui_bridge_input_submit_notice_v1 s = n.payload.input_submit;
        assert(s.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
        assert(s.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 && s.event_index == 2 * i &&
               s.modifiers == (i == 0 ? CUI_BRIDGE_MOD_SHIFT : 0));
        assert(!frame || n.frame_sequence == frame);
        frame = n.frame_sequence;
    }
    cui_bridge_notification_v1 n =
        next_password(app, field, kind, CUI_BRIDGE_PAYLOAD_PASSWORD_CHANGE);
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           n.frame_sequence == frame);
    empty(app);

    char secret[12] = {'#'};
    uint32_t needed = 42;
    assert(cui_bridge_get_text(app, field, secret, sizeof secret, &needed) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(needed == 42 && secret[0] == '#');
    assert(cui_bridge_input_copy_password_v1(app, field, NULL, 0, &needed) == CUI_BRIDGE_CAPACITY);
    assert(needed == sizeof "priéx");
    assert(cui_bridge_input_copy_password_v1(app, field, secret, needed - 1, &needed) ==
           CUI_BRIDGE_CAPACITY);
    assert(needed == sizeof "priéx" && secret[0] == '#');

    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_C, CUI_BRIDGE_MOD_CTRL, 0);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_X, CUI_BRIDGE_MOD_CTRL, 0);
    key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    empty(app);
    assert(cui_bridge_input_copy_password_v1(app, field, secret, sizeof secret, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == sizeof "priéx" && !strcmp(secret, "priéx"));

    /* The unnegotiated V1 typed view and legacy extended view remain redacted. */
    assert(cui_bridge_queue_text(app, "pri") == CUI_BRIDGE_OK);
    step(app);
    n = next(app, field, "");
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY);
    enter(app, 0);
    step(app);
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, secret, sizeof secret, &needed) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_SUBMIT && same_node(legacy.node, field) && needed == 1 &&
           !secret[0] && !legacy.text_length);
    assert(cui_bridge_set_text(app, field, "") == CUI_BRIDGE_OK);
    step(app);
    empty(app);
    assert(cui_bridge_input_copy_password_v1(app, field, secret, sizeof secret, &needed) ==
           CUI_BRIDGE_OK);
    assert(needed == 1 && !secret[0]);

    /* A full queue retains its live redacted prefix and the applied edit. */
    assert(cui_bridge_queue_text(app, "pristine") == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 3; i++)
        enter(app, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    for (unsigned i = 0; i < 3; i++)
        next_password(app, field, kind, CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT);
    empty(app);
    assert(cui_bridge_input_copy_password_v1(app, field, secret, sizeof secret, &needed) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(secret, "pristine"));
    assert(cui_bridge_node_remove(app, field) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_copy_password_v1(app, field, secret, sizeof secret, &needed) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void check_password_eligibility(void) {
    cui_bridge_app *app = start(8);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node written = child(app, root, CUI_BRIDGE_INPUT, "written");
    cui_bridge_node mounted = child(app, root, CUI_BRIDGE_INPUT_GROUP, "mounted");
    cui_bridge_node settings = child(app, root, CUI_BRIDGE_SETTINGS, "settings");
    cui_bridge_node page = child(app, settings, CUI_BRIDGE_ITEM, "page");
    cui_bridge_node group = child(app, page, CUI_BRIDGE_ITEM, "group");
    cui_bridge_node field = child(app, group, CUI_BRIDGE_INPUT, "setting");
    uint32_t purpose = CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1;
    assert(cui_bridge_input_enable_password_v1(app, root, purpose) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_input_enable_password_v1(app, field, purpose) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_text(app, written, "plain") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_enable_password_v1(app, written, purpose) == CUI_BRIDGE_INVALID_STATE);
    step(app);
    assert(cui_bridge_input_enable_password_v1(app, mounted, purpose) == CUI_BRIDGE_INVALID_STATE);
    char text[8];
    uint32_t needed;
    assert(cui_bridge_input_copy_password_v1(app, written, text, sizeof text, &needed) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_get_text(app, written, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(text, "plain"));
    cui_bridge_destroy(app);
}

int main(void) {
    check_field(CUI_BRIDGE_INPUT, false);
    check_field(CUI_BRIDGE_INPUT_GROUP, false);
    check_field(CUI_BRIDGE_INPUT, true);
    check_projection_and_eligibility();
    check_omitted_and_inert();
    check_capacity();
    check_password(CUI_BRIDGE_INPUT);
    check_password(CUI_BRIDGE_INPUT_GROUP);
    check_password_eligibility();
}
