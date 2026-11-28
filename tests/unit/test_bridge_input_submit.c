/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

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

int main(void) {
    check_field(CUI_BRIDGE_INPUT, false);
    check_field(CUI_BRIDGE_INPUT_GROUP, false);
    check_field(CUI_BRIDGE_INPUT, true);
    check_projection_and_eligibility();
    check_omitted_and_inert();
    check_capacity();
}
