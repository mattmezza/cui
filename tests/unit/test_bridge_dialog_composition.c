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

static cui_bridge_node make_node(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                                 const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_COLUMN)
        assert(cui_bridge_set_text(app, node, key) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_node make_slot(cui_bridge_app *app, cui_bridge_node dialog, uint32_t role,
                                 const char *key) {
    cui_bridge_node slot;
    assert(cui_bridge_dialog_slot_create_v1(app, dialog, role, key, &slot) == CUI_BRIDGE_OK);
    return slot;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static bool is_open(cui_bridge_app *app, cui_bridge_node node) {
    uint32_t open;
    assert(cui_bridge_get_open(app, node, &open) == CUI_BRIDGE_OK);
    return open != 0;
}

static void set_open(cui_bridge_app *app, cui_bridge_node node, bool open) {
    assert(cui_bridge_set_open(app, node, open) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void click_at(cui_bridge_app *app, float x, float y) {
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static void click(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect box = bounds(app, node);
    click_at(app, box.x + box.width / 2, box.y + box.height / 2);
}

static void key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_event_ex next_event(cui_bridge_app *app, cui_bridge_node node,
                                      cui_bridge_event_type type) {
    cui_bridge_event_ex event;
    char payload[8];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == type && event.node.slot == node.slot &&
           event.node.generation == node.generation);
    return event;
}

static cui_bridge_event_ex expect_close(cui_bridge_app *app, cui_bridge_node node,
                                        uint32_t reason) {
    cui_bridge_notification_v1 event;
    char payload[8];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof event, &event, payload, sizeof payload,
                                           &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE);
    assert(event.node.slot == node.slot && event.node.generation == node.generation);
    assert(event.payload.surface_result == reason && event.legacy.value == reason);
    const unsigned char *wire = (const unsigned char *)&event.payload;
    for (size_t i = sizeof(event.payload.surface_result); i < sizeof(event.payload); ++i)
        assert(wire[i] == 0);
    assert(!is_open(app, node));
    return event.legacy;
}

static bool same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_notification_v1 close_notice(cui_bridge_app *app, cui_bridge_node owner,
                                               uint32_t result, uint32_t cause, uint32_t source,
                                               uint32_t event_index) {
    const uint32_t mask = CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    assert((cui_bridge_notification_value_payloads_v1() & mask) == mask);
    cui_bridge_notification_v1 event;
    memset(&event, 0xa5, sizeof event);
    unsigned char previous[sizeof event];
    memcpy(previous, &event, sizeof event);
    char text[8] = "guard";
    uint32_t required = 99;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && memcmp(previous, &event, sizeof event) == 0);
    assert(strcmp(text, "guard") == 0);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(required == 1 && text[0] == 0 && !event.text_length);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE);
    assert(event.node_kind == app->nodes[owner.slot].kind &&
           (event.node_kind == CUI_BRIDGE_DIALOG || event.node_kind == CUI_BRIDGE_ALERT_DIALOG));
    assert(same_node(event.node, owner) && same_node(event.legacy.node, owner));
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence &&
           event.legacy.frame_sequence == event.frame_sequence);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_CLOSE && event.legacy.value == result &&
           !event.legacy.checked && !event.legacy.selected.slot);
    const cui_bridge_dialog_close_notice_v1 *close = &event.payload.dialog_close;
    assert(close->result == result && close->cause == cause);
    assert(close->source == source && close->event_index == event_index);
    assert(close->flags ==
           (source ? CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 : 0));
    assert(!is_open(app, owner));
    return event;
}

static cui_bridge_notification_v1 action_notice(cui_bridge_app *app, cui_bridge_node button,
                                                cui_bridge_node dialog, uint32_t role,
                                                uint16_t source) {
    const uint32_t mask = CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    assert(cui_bridge_notification_value_payloads_v1() & mask);
    cui_bridge_notification_v1 event;
    memset(&event, 0xff, sizeof event);
    unsigned char previous[sizeof event];
    memcpy(previous, &event, sizeof event);
    char payload[8] = "guard";
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, payload, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && memcmp(previous, &event, sizeof event) == 0);
    assert(strcmp(payload, "guard") == 0);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, payload,
                                                 sizeof payload, &required) == CUI_BRIDGE_OK);
    assert(required == 1 && payload[0] == 0 && event.text_length == 0);
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event.node_kind == CUI_BRIDGE_BUTTON &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION);
    assert(same_node(event.node, button) && same_node(event.legacy.node, button));
    assert(event.legacy.type == CUI_BRIDGE_EVENT_CLICK && event.legacy.frame_sequence &&
           event.legacy.frame_sequence == event.frame_sequence && !event.legacy.checked &&
           !event.legacy.value && !event.legacy.selected.slot);
    const cui_bridge_dialog_action_notice_v1 *action = &event.payload.dialog_action;
    assert(same_node(action->dialog, dialog) && action->role == role && action->source == source);
    assert(action->flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    return event;
}

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    uint32_t required;
    char payload[8];
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
}

static void test_dialog(cui_bridge_app *app, cui_bridge_node root, cui_bridge_node trigger) {
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Workspace settings");
    assert(cui_bridge_set_detail_text(app, dialog, "Settings description") == CUI_BRIDGE_OK);
    cui_bridge_node direct = make_node(app, dialog, CUI_BRIDGE_LABEL, "Existing body child");
    cui_bridge_dialog_config_v1 config = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 350, .height = 270, .margin = 12};
    cui_bridge_node unchanged = root;
    assert(cui_bridge_dialog_slot_create_v1(app, dialog, CUI_BRIDGE_DIALOG_HEADER_V1, "header",
                                            &unchanged) == CUI_BRIDGE_INVALID_STATE);
    set_open(app, dialog, true);
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_STATE);
    set_open(app, dialog, false);
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_bridge_dialog_configure_v1(app, trigger, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_dialog_config_v1 invalid = config;
    invalid.height = NAN;
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    invalid = config;
    invalid.flags |= CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1;
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    /* Author in reverse layout order. The named Body and legacy child both appear. */
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    cui_bridge_node save = make_node(app, footer, CUI_BRIDGE_BUTTON, "Save settings");
    cui_bridge_node body = make_slot(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1, "body");
    for (int i = 0; i < 24; ++i) {
        char line[32];
        (void)snprintf(line, sizeof line, "Setting row %d", i);
        make_node(app, body, CUI_BRIDGE_LABEL, line);
    }
    cui_bridge_node final = make_node(app, body, CUI_BRIDGE_BUTTON, "Advanced settings");
    cui_bridge_node content = make_slot(app, dialog, CUI_BRIDGE_DIALOG_CONTENT_V1, "content");
    make_node(app, content, CUI_BRIDGE_LABEL, "General settings");
    cui_bridge_node description =
        make_slot(app, dialog, CUI_BRIDGE_DIALOG_DESCRIPTION_V1, "description");
    make_node(app, description, CUI_BRIDGE_LABEL, "Edit permissions for your team");
    cui_bridge_node title = make_slot(app, dialog, CUI_BRIDGE_DIALOG_TITLE_V1, "title");
    make_node(app, title, CUI_BRIDGE_LABEL, "Custom settings title");
    cui_bridge_node header = make_slot(app, dialog, CUI_BRIDGE_DIALOG_HEADER_V1, "header");
    make_node(app, header, CUI_BRIDGE_LABEL, "Account");
    assert(cui_bridge_dialog_slot_create_v1(app, dialog, CUI_BRIDGE_DIALOG_HEADER_V1, "duplicate",
                                            &unchanged) == CUI_BRIDGE_INVALID_STATE);
    assert(unchanged.slot == root.slot && unchanged.generation == root.generation);
    assert(cui_bridge_dialog_set_action_v1(app, trigger, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);

    step(app);
    click(app, trigger);
    next_event(app, trigger, CUI_BRIDGE_EVENT_CLICK);
    config.width = 1; /* The bridge owns the original copy. */
    set_open(app, dialog, true);
    cui_bridge_rect panel = bounds(app, dialog), fixed = bounds(app, save);
    assert(panel.width == 350 && panel.height == 270 && panel.y == 105);
    assert(bounds(app, header).y < bounds(app, title).y);
    assert(bounds(app, title).y < bounds(app, description).y);
    assert(bounds(app, description).y < bounds(app, content).y);
    assert(bounds(app, direct).y < bounds(app, body).y && bounds(app, body).y < fixed.y);
    assert(fixed.y + fixed.height < panel.y + panel.height);
    cui_bridge_node_record *owner = &app->nodes[dialog.slot];
    cui_rect viewport = owner->dialog->layout.completed[5];
    assert(viewport.h > 0 && viewport.y + viewport.h <= fixed.y);
    assert(cui_bridge_queue_scroll(app, viewport.x + 4, viewport.y + 4, 0, -3) == CUI_BRIDGE_OK);
    step(app);
    assert(owner->surface_state.body_scroll > 0 && bounds(app, save).y == fixed.y);
    const cui_id focus = cui_focused(app->ui);
    const float body_bottom = viewport.y + viewport.h;
    assert(bounds(app, final).y > body_bottom);
    assert(cui_queue_accessibility_action(app->ui, app->nodes[final.slot].id,
                                          CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    step(app);
    step(app);
    cui_bridge_rect last = bounds(app, final);
    assert(last.height > 0 && last.y >= viewport.y && last.y + last.height <= body_bottom + .1f);
    assert(bounds(app, save).y == fixed.y && cui_focused(app->ui) == focus);
    expect_empty(app);
    assert(cui_bridge_dialog_configure_v1(app, dialog, 0, NULL) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_set_disabled(app, footer, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, save);
    assert(is_open(app, dialog));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, footer, 0) == CUI_BRIDGE_OK);
    step(app);
    click(app, save);
    cui_bridge_event_ex activation = next_event(app, save, CUI_BRIDGE_EVENT_CLICK);
    cui_bridge_event_ex close = expect_close(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED);
    assert(activation.frame_sequence == close.frame_sequence);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_empty(app);

    config.width = 310;
    config.flags |=
        CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1 | CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1;
    set_open(app, dialog, true);
    assert(owner->surface_state.body_scroll == 0);
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, dialog).width == 310);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    click_at(app, 2, 2);
    assert(is_open(app, dialog));
    expect_empty(app);

    /* Reset to an ordinary Button and let the app decide after its click. */
    assert(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_NONE_V1) ==
           CUI_BRIDGE_OK);
    click(app, save);
    next_event(app, save, CUI_BRIDGE_EVENT_CLICK);
    assert(is_open(app, dialog));
    expect_empty(app);
    assert(cui_focused(app->ui) == app->nodes[save.slot].id);
    assert(owner->surface_state.overlay.trigger == app->nodes[trigger.slot].id);
    assert(cui_focus_within(app->ui, owner->surface_state.overlay.id));
    assert(cui_bridge_node_remove(app, dialog) == CUI_BRIDGE_OK);
    assert(app->event_count == 0);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    step(app);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_empty(app);
}

static void test_alert(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node alert = make_node(app, root, CUI_BRIDGE_ALERT_DIALOG, "Remove account?");
    cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1};
    assert(cui_bridge_dialog_configure_v1(app, alert, sizeof config, &config) == CUI_BRIDGE_OK);
    set_open(app, alert, true);
    assert(bounds(app, alert).height < 150);
    click_at(app, 2, 2);
    assert(is_open(app, alert));
    expect_empty(app);
    cui_id id = app->nodes[alert.slot].surface_state.overlay.id;
    cui_rect confirm = cui_bounds(app->ui, cui_surface_part_id(id, 2));
    assert(confirm.w > 0 && confirm.h > 0);
    click_at(app, confirm.x + confirm.w / 2, confirm.y + confirm.h / 2);
    expect_close(app, alert, CUI_BRIDGE_SURFACE_ACCEPTED);
    expect_empty(app);

    cui_bridge_node footer = make_slot(app, alert, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    cui_bridge_node cancel = make_node(app, footer, CUI_BRIDGE_BUTTON, "Keep account");
    assert(cui_bridge_dialog_set_action_v1(app, cancel, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1) ==
           CUI_BRIDGE_OK);
    set_open(app, alert, true);
    step(app);
    cui_bridge_rect box = bounds(app, alert), button = bounds(app, cancel);
    assert(fabsf(box.x + box.width / 2 - button.x - button.width / 2) < 1);
    assert(cui_bounds(app->ui, cui_surface_part_id(id, 2)).w == 0);
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[cancel.slot].id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    cui_bridge_notification_v1 action =
        action_notice(app, cancel, alert, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1,
                      CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    cui_bridge_event_ex dismissal = expect_close(app, alert, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(action.frame_sequence == dismissal.frame_sequence);
    expect_empty(app);

    config.flags |=
        CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1 | CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1;
    assert(cui_bridge_dialog_configure_v1(app, alert, sizeof config, &config) == CUI_BRIDGE_OK);
    set_open(app, alert, true);
    click_at(app, 2, 2);
    expect_close(app, alert, CUI_BRIDGE_SURFACE_CANCELLED);
    set_open(app, alert, true);
    cui_rect close = cui_bounds(app->ui, cui_surface_part_id(id, 1));
    assert(close.w > 0 && close.h > 0);
    click_at(app, close.x + close.w / 2, close.y + close.h / 2);
    expect_close(app, alert, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_bridge_dialog_configure_v1(app, alert, 0, NULL) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_configure_v1(app, alert, 0, NULL) == CUI_BRIDGE_OK);
    set_open(app, alert, true);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, alert, CUI_BRIDGE_SURFACE_CANCELLED);
    expect_empty(app);
}

static cui_semantic_modal_state modal_state(cui_context *ui, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return cui_semantic_modal_state_v1(ui, i);
    return CUI_SEMANTIC_MODAL_UNAVAILABLE;
}
static void test_nested_escape(cui_bridge_app *app, cui_bridge_node root, cui_bridge_node trigger) {
    cui_bridge_node parent = make_node(app, root, CUI_BRIDGE_DIALOG, "Workspace");
    cui_bridge_node launch = make_node(app, parent, CUI_BRIDGE_BUTTON, "Edit workspace name");
    cui_bridge_node child = make_node(app, parent, CUI_BRIDGE_DIALOG, "Workspace name");
    cui_bridge_dialog_config_v1 config = {.width = 340, .height = 220};
    assert(cui_bridge_dialog_configure_v1(app, parent, sizeof config, &config) == CUI_BRIDGE_OK);
    config.width = 260;
    assert(cui_bridge_dialog_configure_v1(app, child, sizeof config, &config) == CUI_BRIDGE_OK);
    step(app);
    click(app, trigger);
    next_event(app, trigger, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, parent, true);
    const cui_id parent_scope = app->nodes[parent.slot].surface_state.overlay.id;
    const cui_id child_scope = app->nodes[child.slot].surface_state.overlay.id;
    const cui_id trigger_id = app->nodes[trigger.slot].id;
    assert(modal_state(app->ui, parent_scope) == CUI_SEMANTIC_MODAL_ROOT);
    assert(modal_state(app->ui, trigger_id) == CUI_SEMANTIC_MODAL_BLOCKED);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, child, true);
    assert(bounds(app, child).width == 260);
    assert(modal_state(app->ui, child_scope) == CUI_SEMANTIC_MODAL_ROOT);
    assert(modal_state(app->ui, parent_scope) == CUI_SEMANTIC_MODAL_BLOCKED);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    close_notice(app, child, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(is_open(app, parent) && cui_focused(app->ui) == app->nodes[launch.slot].id);
    assert(modal_state(app->ui, parent_scope) == CUI_SEMANTIC_MODAL_ROOT);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, parent, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    assert(modal_state(app->ui, trigger_id) == CUI_SEMANTIC_MODAL_VISIBLE);
    expect_empty(app);
}

static void test_dialog_actions(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Delete draft?");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "dialog actions");
    cui_bridge_node action = make_node(app, footer, CUI_BRIDGE_BUTTON, "Delete draft");
    assert(cui_bridge_dialog_set_action_v1(app, action, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    cui_bridge_rect target = bounds(app, action);
    float x = target.x + target.width / 2, y = target.y + target.height / 2;
    for (int i = 0; i < 2; ++i) {
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    }
    step(app);
    assert(cui_bridge_dialog_set_action_v1(app, action, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1) ==
           CUI_BRIDGE_OK);
    cui_bridge_notification_v1 confirmed =
        action_notice(app, action, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
                      CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    cui_bridge_notification_v1 second_activation =
        action_notice(app, action, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
                      CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(confirmed.frame_sequence == second_activation.frame_sequence &&
           confirmed.payload.dialog_action.event_index <
               second_activation.payload.dialog_action.event_index);
    assert(confirmed.frame_sequence ==
           expect_close(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED).frame_sequence);
    expect_empty(app);

    set_open(app, dialog, true);
    click(app, action);
    uint32_t required;
    char text[8];
    cui_bridge_notification_v1 legacy;
    assert(cui_bridge_poll_notification_v1(app, sizeof legacy, &legacy, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(legacy.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           legacy.payload_kind == CUI_BRIDGE_PAYLOAD_NONE &&
           legacy.legacy.type == CUI_BRIDGE_EVENT_CLICK && same_node(legacy.node, action));
    assert(legacy.frame_sequence ==
           expect_close(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED).frame_sequence);
    expect_empty(app);

    assert(cui_bridge_dialog_set_action_v1(app, action, CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1) ==
           CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    assert(cui_queue_accessibility_action(app->ui, app->nodes[action.slot].id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    action_notice(app, action, dialog, CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1,
                  CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_CLOSED);
    expect_empty(app);
    set_open(app, dialog, true);
    click(app, action);
    assert(cui_bridge_node_remove(app, action) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 close;
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof close,
               CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 | CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, &close, text,
               sizeof text, &required) == CUI_BRIDGE_OK);
    assert(close.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           close.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE && same_node(close.node, dialog) &&
           close.payload.surface_result == CUI_BRIDGE_SURFACE_CLOSED);
    assert(same_node(confirmed.node, action) &&
           confirmed.payload.dialog_action.role == CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, dialog) == CUI_BRIDGE_OK);
}

static void test_builtin_dismissals(cui_bridge_app *app, cui_bridge_node root, bool composed) {
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const uint32_t keyboard = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    cui_bridge_node alert = make_node(app, root, CUI_BRIDGE_ALERT_DIALOG, "Publish report?");
    const cui_bridge_dialog_config_v1 config = {.flags =
                                                    CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1 |
                                                    CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1};
    if (composed)
        assert(cui_bridge_dialog_configure_v1(app, alert, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_id id = app->nodes[alert.slot].surface_state.overlay.id;
    set_open(app, alert, true);
    cui_rect confirm = cui_bounds(app->ui, cui_surface_part_id(id, 2));
    assert(confirm.w > 0 && confirm.h > 0);
    click_at(app, confirm.x + confirm.w * .5f, confirm.y + confirm.h * .5f);
    cui_bridge_notification_v1 copied = close_notice(
        app, alert, CUI_BRIDGE_SURFACE_ACCEPTED, CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1, pointer, 1);
    expect_empty(app);

    set_open(app, alert, true);
    cui_id cancel = cui_surface_part_id(id, 3);
    assert(cui_bounds(app->ui, cancel).w > 0);
    cui_focus(app->ui, cancel);
    assert(cui_focus_within(app->ui, id));
    key(app, CUI_BRIDGE_KEY_ENTER);
    close_notice(app, alert, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1,
                 keyboard, 0);
    expect_empty(app);

    set_open(app, alert, true);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(is_open(app, alert));
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    close_notice(app, alert, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1,
                 keyboard, 0);
    expect_empty(app);

    if (composed) {
        set_open(app, alert, true);
        cui_id close = cui_surface_part_id(id, 1);
        assert(cui_queue_accessibility_action(app->ui, close, CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
        close_notice(app, alert, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_ICON_V1,
                     CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
        expect_empty(app);

        set_open(app, alert, true);
        click_at(app, 2, 2);
        close_notice(app, alert, CUI_BRIDGE_SURFACE_CANCELLED,
                     CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1, pointer, 0);
        expect_empty(app);

        set_open(app, alert, true);
        confirm = cui_bounds(app->ui, cui_surface_part_id(id, 2));
        float x = confirm.x + confirm.w * .5f, y = confirm.y + confirm.h * .5f;
        for (unsigned i = 0; i < 2; ++i) {
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        step(app);
        close_notice(app, alert, CUI_BRIDGE_SURFACE_ACCEPTED, CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1, 0,
                     0);
        expect_empty(app);

        set_open(app, alert, true);
        assert(cui_bridge_set_disabled(app, alert, 1) == CUI_BRIDGE_OK);
        step(app);
        key(app, CUI_BRIDGE_KEY_ESCAPE);
        click_at(app, 2, 2);
        assert(is_open(app, alert));
        expect_empty(app);
        assert(cui_bridge_set_disabled(app, alert, 0) == CUI_BRIDGE_OK);
    }

    set_open(app, alert, true);
    assert(cui_bridge_set_open(app, alert, 0) == CUI_BRIDGE_OK && is_open(app, alert));
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    close_notice(app, alert, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1, 0, 0);
    expect_empty(app);
    set_open(app, alert, true);
    set_open(app, alert, false);
    assert(cui_bridge_node_remove(app, alert) == CUI_BRIDGE_OK);
    expect_empty(app);
    assert(same_node(copied.node, alert) &&
           copied.payload.dialog_close.cause == CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1);
}

static void test_unclassified_dismissals(cui_bridge_app *app, cui_bridge_node root,
                                         cui_bridge_node trigger) {
    for (cui_bridge_kind kind = CUI_BRIDGE_SHEET; kind <= CUI_BRIDGE_POPOVER; ++kind) {
        cui_bridge_node node = make_node(app, root, kind, "Temporary surface");
        if (kind == CUI_BRIDGE_POPOVER)
            assert(cui_bridge_set_anchor(app, node, trigger) == CUI_BRIDGE_OK);
        set_open(app, node, true);
        set_open(app, node, false);
        cui_bridge_notification_v1 event;
        uint32_t required;
        char text[1];
        assert(cui_bridge_poll_value_notification_v1(app, sizeof event,
                                                     CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, &event, text,
                                                     sizeof text, &required) == CUI_BRIDGE_OK);
        assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE && same_node(event.node, node) &&
               event.payload.surface_result == CUI_BRIDGE_SURFACE_CLOSED);
        assert(cui_bridge_node_remove(app, node) == CUI_BRIDGE_OK);
    }
}

static cui_bridge_app *create_app(uint32_t max_events) {
    cui_bridge_options option = {.struct_size = sizeof option,
                                 .abi_version = CUI_BRIDGE_ABI_VERSION,
                                 .max_events = max_events,
                                 .width = 720,
                                 .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&option, &status);
    assert(status == CUI_BRIDGE_OK && app);
    return app;
}

static void expect_text_view_selection(cui_bridge_app *app, cui_bridge_node view,
                                       cui_str expected) {
    cui_bridge_event_ex event;
    char text[64];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && same_node(event.node, view));
    assert(strlen(text) == expected.length);
    assert(!expected.length || memcmp(text, expected.data, expected.length) == 0);
}

static void test_text_view_escape(void) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Read terms");
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Terms");
    cui_bridge_dialog_config_v1 config = {.width = 340, .height = 220};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node body = make_slot(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1, "body");
    cui_bridge_node view = make_node(app, body, CUI_BRIDGE_TEXT_VIEW, "terms-document");
    assert(cui_bridge_set_visual_size(app, view, 240, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, view, "Read the [privacy policy](https://example.com).") ==
           CUI_BRIDGE_OK);
    cui_text_view_state *state = &app->nodes[view.slot].text_view->state;
    step(app);
    click(app, trigger);
    next_event(app, trigger, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, dialog, true);
    cui_focus(app->ui, app->nodes[view.slot].id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    step(app);
    assert(state->anchor == 0 && state->cursor == state->text_length && state->cursor > 0);
    expect_text_view_selection(app, view, cui_text_view_rendered_text(state));
    for (unsigned press = 0; press < 2; ++press) {
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
               CUI_BRIDGE_OK);
    }
    step(app);
    assert(is_open(app, dialog) && state->anchor == state->cursor);
    assert(cui_focused(app->ui) == app->nodes[view.slot].id);
    expect_text_view_selection(app, view, (cui_str){0});
    expect_empty(app);

    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!is_open(app, dialog));
    close_notice(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_empty(app);

    set_open(app, dialog, true);
    cui_focus(app->ui, app->nodes[view.slot].id);
    assert(cui_text_view_select(state, 0, state->text_length));
    step(app);
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    cui_id link = 0;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].role == CUI_ROLE_LINK)
            link = semantics[i].id;
    assert(link);
    assert(cui_queue_accessibility_action(app->ui, link, CUI_ACCESSIBILITY_FOCUS));
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!is_open(app, dialog));
    close_notice(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    assert(state->anchor == 0 && state->cursor == state->text_length);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_text_view_typography(void) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "reading-pane");
    cui_bridge_node view = make_node(app, root, CUI_BRIDGE_TEXT_VIEW, "reading-document");
    const cui_str body = cui_string("Reader body");
    assert(cui_bridge_set_text(app, view, body.data) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, view, 240, 100) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 defaults = {
        .struct_size = sizeof defaults,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_MEDIUM,
        .font_size = 18,
        .line_height = 26};
    for (unsigned pass = 0; pass < 2; ++pass) {
        assert(cui_bridge_set_text_defaults_v2(app, root, pass ? NULL : &defaults) ==
               CUI_BRIDGE_OK);
        step(app);
        const cui_text_view_state *state = &app->nodes[view.slot].text_view->state;
        assert(state->glyph_count == body.length);
        assert(pass ? state->workspace.glyphs[0].line_height < 26
                    : state->workspace.glyphs[0].line_height == 26);
        bool found = false;
        for (size_t i = 0; i < submitted.count; ++i) {
            const cui_draw_command *d = &submitted.commands[i];
            if (d->type != CUI_DRAW_TEXT || d->text.length != body.length ||
                memcmp(d->text.data, body.data, body.length))
                continue;
            found = true;
            assert(d->text_style.family == (pass ? 0 : 7));
            assert(d->text_style.weight ==
                   (pass ? CUI_TEXT_WEIGHT_NORMAL : CUI_TEXT_WEIGHT_MEDIUM));
            assert(pass ? d->font_size < 18 : d->font_size == 18);
        }
        assert(found);
        expect_empty(app);
    }
    cui_bridge_destroy(app);
}

static void expect_panel_style(cui_bridge_rect panel, cui_color fill, cui_color border,
                               float radius, float stroke, size_t shadows) {
    bool painted = false, edged = false;
    size_t casts = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *d = &submitted.commands[i];
        bool shadow = d->type == CUI_DRAW_DROP_SHADOW || d->type == CUI_DRAW_INSET_SHADOW;
        cui_rect rect = shadow ? d->shadow.caster : d->bounds;
        if (rect.x != panel.x || rect.y != panel.y || rect.w != panel.width ||
            rect.h != panel.height)
            continue;
        if (d->type == CUI_DRAW_RECT) {
            float top_left = d->custom_corners ? d->corner_radii.top_left : d->radius;
            painted |= top_left == radius && !memcmp(&d->color, &fill, sizeof fill);
        }
        if (d->type == CUI_DRAW_BORDER)
            edged |= d->stroke == stroke && !memcmp(&d->color, &border, sizeof border);
        if (shadow) {
            assert(casts < shadows);
            assert(d->type == (casts ? CUI_DRAW_INSET_SHADOW : CUI_DRAW_DROP_SHADOW));
            assert(d->shadow.radii.top_left == 18 && d->shadow.radii.bottom_right == 18);
            assert(d->shadow.layer.sigma == (casts ? 2 : 6));
            ++casts;
        }
    }
    assert(painted && edged && casts == shadows);
}

static void expect_title_style(cui_color color, float size) {
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *d = &submitted.commands[i];
        if (d->type == CUI_DRAW_TEXT && d->text.length == 11 &&
            !memcmp(d->text.data, "Preferences", 11)) {
            assert(!memcmp(&d->color, &color, sizeof color) && d->font_size == size);
            return;
        }
    }
    assert(false);
}

static size_t expect_tooltip_rows(cui_rect panel, cui_color ink, float line_height) {
    size_t count = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *d = &submitted.commands[i];
        if (d->type != CUI_DRAW_TEXT ||
            (d->text.length == 4 &&
             (memcmp(d->text.data, "Help", 4) == 0 || memcmp(d->text.data, "Next", 4) == 0)))
            continue;
        assert(d->font_size == 22 && d->text_style.family == 7 &&
               d->text_style.weight == CUI_TEXT_WEIGHT_BOLD && d->bounds.h == line_height);
        assert(!memcmp(&d->color, &ink, sizeof ink));
        assert(d->bounds.x >= panel.x && d->bounds.x + d->bounds.w <= panel.x + panel.w);
        assert(fabsf(d->bounds.x + d->bounds.w * .5f - panel.x - panel.w * .5f) < .05f);
        ++count;
    }
    return count;
}

static void test_tooltip_typography(void) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Help");
    const cui_bridge_node tooltip = make_node(app, root, CUI_BRIDGE_TOOLTIP, "Saved notes");
    const cui_bridge_node next = make_node(app, root, CUI_BRIDGE_BUTTON, "Next");
    const cui_id trigger_id = app->nodes[trigger.slot].id;
    const cui_id tooltip_id = app->nodes[tooltip.slot].id;
    assert(cui_bridge_set_anchor(app, tooltip, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    step(app);
    cui_focus(app->ui, trigger_id);
    step(app);
    assert(next_event(app, tooltip, CUI_BRIDGE_EVENT_CHANGE).checked);
    assert(cui_bounds(app->ui, tooltip_id).w == 200);

    const cui_bridge_text_defaults_v2 root_type = {
        .struct_size = sizeof root_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .font_size = 22,
        .line_height = 28};
    assert(cui_bridge_set_text_defaults_v2(app, root, &root_type) == CUI_BRIDGE_OK);
    step(app);
    const cui_rect inherited = cui_bounds(app->ui, tooltip_id);
    assert(inherited.w < 200 && expect_tooltip_rows(inherited, app->theme.text, 28) == 1);
    const float next_y = bounds(app, next).y;
    expect_empty(app);

    const char *message = "Read the notes beside the schedule";
    const cui_bridge_text_defaults_v2 local = {.struct_size = sizeof local,
                                               .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                               .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                                                         CUI_BRIDGE_TEXT_DEFAULT_COLOR,
                                               .line_height = 36,
                                               .color_rgba = 0x345678ff};
    assert(cui_bridge_set_text(app, tooltip, message) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, tooltip, &local) == CUI_BRIDGE_OK);
    const cui_color ink = {0x34, 0x56, 0x78, 0xff};
    step(app);
    const cui_rect wide = cui_bounds(app->ui, tooltip_id);
    const size_t wide_rows = expect_tooltip_rows(wide, ink, 36);
    assert(wide_rows > 1 && wide.h > inherited.h);
    assert(bounds(app, next).y == next_y);
    app->width = 128;
    step(app);
    const cui_rect narrow = cui_bounds(app->ui, tooltip_id);
    assert(narrow.x >= 0 && narrow.x + narrow.w <= app->width && narrow.w < wide.w);
    assert(expect_tooltip_rows(narrow, ink, 36) > wide_rows && narrow.h > wide.h);
    assert(is_open(app, tooltip) && cui_focused(app->ui) == trigger_id);
    size_t semantic_count;
    const cui_semantic *semantics = cui_semantics(app->ui, &semantic_count);
    bool described = false;
    for (size_t i = 0; i < semantic_count; ++i)
        if (semantics[i].id == trigger_id) {
            const cui_str description = semantics[i].details.description;
            described = description.length == strlen(message) &&
                        !memcmp(description.data, message, description.length);
        }
    assert(described);
    expect_empty(app);

    assert(cui_bridge_set_text_defaults_v2(app, tooltip, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(expect_tooltip_rows(cui_bounds(app->ui, tooltip_id), app->theme.text, 28) > 1);
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!next_event(app, tooltip, CUI_BRIDGE_EVENT_CHANGE).checked);
    assert(!is_open(app, tooltip) && cui_focused(app->ui) == trigger_id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_modal_typography(cui_bridge_kind kind) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node dialog = make_node(app, root, kind, "Preferences");
    assert(cui_bridge_set_detail_text(app, dialog, "Saved draft.") == CUI_BRIDGE_OK);
    const cui_bridge_dialog_config_v1 config = {.width = 380};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    const cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "actions");
    const cui_bridge_node save = make_node(app, footer, CUI_BRIDGE_BUTTON, "Save now");
    assert(cui_bridge_set_design_size(app, save, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_COLOR |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .font_size = 22,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .color_rgba = 0x345678ff,
        .line_height = 48};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    for (unsigned pass = 0; pass < 2; ++pass) {
        unsigned count = 0;
        for (size_t i = 0; i < submitted.count; ++i) {
            const cui_draw_command *d = &submitted.commands[i];
            if (d->type != CUI_DRAW_TEXT)
                continue;
            const bool title = d->text.length == 11 && !memcmp(d->text.data, "Preferences", 11);
            const bool description =
                d->text.length == 12 && !memcmp(d->text.data, "Saved draft.", 12);
            if (d->text.length == 8 && !memcmp(d->text.data, "Save now", 8)) {
                ++count;
                assert(d->text_style.family == (pass ? 0 : 7));
                assert(d->text_style.weight ==
                       (pass ? CUI_TEXT_WEIGHT_NORMAL : CUI_TEXT_WEIGHT_BOLD));
                assert(d->font_size == (pass ? 14 * (app->theme.font_size / 16) : 22));
                continue;
            }
            if (!title && !description)
                continue;
            count++;
            const cui_text_weight regular =
                title ? CUI_TEXT_WEIGHT_SEMIBOLD : CUI_TEXT_WEIGHT_NORMAL;
            const cui_color color = pass ? app->theme.text : (cui_color){0x34, 0x56, 0x78, 0xff};
            assert(d->text_style.family == (pass ? 0 : 7));
            assert(d->text_style.weight == (pass ? regular : CUI_TEXT_WEIGHT_BOLD));
            assert(d->font_size == (pass ? app->theme.font_size : 22));
            assert(!memcmp(&d->color, &color, sizeof color));
        }
        assert(count == 3);
        cui_bridge_rect action;
        assert(cui_bridge_node_bounds(app, save, &action) == CUI_BRIDGE_OK);
        assert(pass ? action.height < 48 : action.height >= 48);
        expect_empty(app);
        assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
        step(app);
    }
    cui_bridge_destroy(app);
}

static void test_sheet_typography(void) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node sheet = make_node(app, root, CUI_BRIDGE_SHEET, "Settings");
    assert(cui_bridge_set_detail_text(app, sheet, "Review draft.") == CUI_BRIDGE_OK);
    const cui_bridge_sheet_config_v1 config = {.thickness = 300, .edge = CUI_SHEET_RIGHT};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                                                        CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                              .family = 7,
                                              .font_size = 20,
                                              .line_height = 31};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    set_open(app, sheet, true);
    const cui_id panel = app->nodes[sheet.slot].surface_state.overlay.id;
    const cui_rect close = cui_bounds(app->ui, cui_surface_part_id(panel, 1));
    assert(close.w > 0);
    unsigned text_commands = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        assert(cmd->text_style.family == 7 && cmd->bounds.h == 31);
        if (cmd->text.length == 8 && !memcmp(cmd->text.data, "Settings", 8))
            assert(fabsf(cmd->font_size - 22) < .01f && cmd->bounds.x + cmd->bounds.w < close.x);
        else
            assert(cmd->text.length == 13 && !memcmp(cmd->text.data, "Review draft.", 13) &&
                   cmd->font_size == 20);
        ++text_commands;
    }
    assert(text_commands == 2);
    expect_empty(app);
    click_at(app, close.x + close.w / 2, close.y + close.h / 2);
    assert(!is_open(app, sheet));
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static bool has_modal_backdrop(cui_color color) {
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.x == 0 && cmd->bounds.y == 0 &&
            cmd->bounds.w == 720 && cmd->bounds.h == 480 &&
            !memcmp(&cmd->color, &color, sizeof color))
            return true;
    }
    return false;
}
static void test_modal_backdrop(cui_bridge_kind kind) {
    const cui_color dim = {0, 0, 0, 100}, tint = {16, 27, 46, 120};
    const uint32_t rgba = 0x101b2e78;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    cui_bridge_node button = make_node(app, root, CUI_BRIDGE_BUTTON, "Background action");
    cui_bridge_node dialog = make_node(app, root, kind, "Preferences");
    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 1, rgba) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_dialog_config_v1 config = {
        .flags = kind == CUI_BRIDGE_ALERT_DIALOG ? CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1 : 0};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect underlay = bounds(app, button);
    set_open(app, dialog, true);
    assert(has_modal_backdrop(dim));
    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 1, rgba) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 2, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, 0, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(has_modal_backdrop(tint) && !has_modal_backdrop(dim));
    expect_empty(app);

    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 1, rgba & ~255u) == CUI_BRIDGE_OK);
    step(app);
    assert(!has_modal_backdrop(tint) && !has_modal_backdrop(dim) && is_open(app, dialog));
    click_at(app, underlay.x + 2, underlay.y + 2);
    close_notice(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED,
                 CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1, pointer, 0);
    expect_empty(app);
    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 0, 0) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    assert(has_modal_backdrop(dim));
    set_open(app, dialog, false);
    (void)expect_close(app, dialog, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_bridge_dialog_set_backdrop_v1(app, dialog, 1, rgba) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_configure_v1(app, dialog, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    assert(has_modal_backdrop(dim) && !has_modal_backdrop(tint));
    cui_bridge_destroy(app);
}

static void test_modal_style(cui_bridge_kind kind) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "Workspace");
    cui_bridge_node dialog = make_node(app, root, kind, "Preferences");
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, dialog, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK &&
           !info.flags);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, 0, NULL) == CUI_BRIDGE_INVALID_STATE);
    const cui_bridge_dialog_config_v1 config = {.width = 380,
                                                .flags = CUI_BRIDGE_DIALOG_CENTERED_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_shadow_target_query_v1(app, dialog, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_POPUP &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    cui_bridge_node details = make_node(app, footer, CUI_BRIDGE_BUTTON, "Details");
    cui_bridge_node confirm = make_node(app, footer, CUI_BRIDGE_BUTTON, "Apply");
    assert(cui_bridge_dialog_set_action_v1(app, confirm, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);

    set_open(app, dialog, true);
    const cui_bridge_rect original_panel = bounds(app, dialog);
    const cui_bridge_rect original_details = bounds(app, details);
    const cui_theme theme = app->theme;
    expect_panel_style(original_panel, theme.surface, theme.border, theme.radius, 1, 0);
    expect_title_style(theme.text, theme.font_size);
    if (kind == CUI_BRIDGE_ALERT_DIALOG) {
        const cui_bridge_rect last = bounds(app, confirm);
        assert(fabsf((original_details.x + last.x + last.width) -
                     (2 * original_panel.x + original_panel.width)) < 2);
    }

    const cui_bridge_dialog_style_v1 style = {
        .panel_fields = CUI_BRIDGE_DIALOG_PANEL_BACKGROUND_V1 | CUI_BRIDGE_DIALOG_PANEL_BORDER_V1 |
                        CUI_BRIDGE_DIALOG_PANEL_RADIUS_V1 | CUI_BRIDGE_DIALOG_PANEL_PADDING_V1 |
                        CUI_BRIDGE_DIALOG_PANEL_BORDER_WIDTH_V1,
        .background_rgba = 0xf0f4ffff,
        .border_rgba = 0x4e5aaaff,
        .radius = 18,
        .padding = 22,
        .border_width = 3,
        .slots = {
            [CUI_BRIDGE_DIALOG_TITLE_V1 - 1] = {.fields = CUI_BRIDGE_DIALOG_SLOT_FOREGROUND_V1 |
                                                          CUI_BRIDGE_DIALOG_SLOT_FONT_SIZE_V1,
                                                .foreground_rgba = 0x153058ff,
                                                .font_size = 19},
            [CUI_BRIDGE_DIALOG_FOOTER_V1 - 1] = {.fields = CUI_BRIDGE_DIALOG_SLOT_ALIGN_X_V1 |
                                                           CUI_BRIDGE_DIALOG_SLOT_PADDING_V1 |
                                                           CUI_BRIDGE_DIALOG_SLOT_GAP_V1,
                                                 .align_x = CUI_BRIDGE_DIALOG_ALIGN_START_V1,
                                                 .padding = 12,
                                                 .gap = 11}}};
    cui_bridge_dialog_style_v1 input = style;
    assert(cui_bridge_dialog_set_style_v1(app, footer, sizeof input, &input) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof input - 1, &input) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof input, &input) == CUI_BRIDGE_OK);
    input.radius = NAN;
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof input, &input) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    input = style;
    input.slots[CUI_BRIDGE_DIALOG_FOOTER_V1 - 1].padding = 4097;
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof input, &input) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    cui_bridge_box_shadows_v1 shadows = {
        .struct_size = sizeof shadows,
        .schema_version = 1,
        .count = 2,
        .top_left = 18,
        .top_right = 18,
        .bottom_left = 18,
        .bottom_right = 18,
        .layers = {{.offset_y = 8, .sigma = 6, .rgba = 0x15305890},
                   {.sigma = 2, .kind = CUI_BOX_SHADOW_INSET, .rgba = 0x4e5aaa70}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, dialog, sizeof target, &target, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_OK);
    shadows.layers[0].sigma = NAN;
    assert(cui_bridge_set_target_box_shadows_v1(app, dialog, sizeof target, &target, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    cui_bridge_rect panel = bounds(app, dialog);
    cui_bridge_rect first = bounds(app, details), second = bounds(app, confirm);
    assert(first.x < original_details.x && first.x >= panel.x + 22 + 12);
    assert(fabsf(second.x - first.x - first.width - 11) < .01f);
    assert(panel.width == original_panel.width);
    const cui_color fill = {0xf0, 0xf4, 0xff, 0xff}, border = {0x4e, 0x5a, 0xaa, 0xff};
    expect_panel_style(panel, fill, border, 18, 3, 2);
    expect_title_style((cui_color){0x15, 0x30, 0x58, 0xff}, 19);
    assert(cui_bridge_set_gap(app, footer, 5) == CUI_BRIDGE_OK);
    step(app);
    first = bounds(app, details);
    second = bounds(app, confirm);
    assert(fabsf(second.x - first.x - first.width - 5) < .01f);
    assert(cui_bridge_set_gap(app, footer, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);

    click(app, confirm);
    cui_bridge_notification_v1 activation =
        action_notice(app, confirm, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
                      CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(activation.frame_sequence ==
           expect_close(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED).frame_sequence);
    step(app);
    assert(cui_bridge_node_bounds(app, dialog, &panel) == CUI_BRIDGE_INVALID_STATE);
    for (size_t i = 0; i < submitted.count; ++i)
        assert(submitted.commands[i].type != CUI_DRAW_DROP_SHADOW &&
               submitted.commands[i].type != CUI_DRAW_INSET_SHADOW);

    set_open(app, dialog, true);
    expect_panel_style(bounds(app, dialog), fill, border, 18, 3, 2);
    shadows.count = 0;
    assert(cui_bridge_set_target_box_shadows_v1(app, dialog, sizeof target, &target, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_OK);
    step(app);
    expect_panel_style(bounds(app, dialog), fill, border, 18, 3, 0);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_reset_target_box_shadows_v1(app, dialog, sizeof target, &target) ==
           CUI_BRIDGE_OK);
    step(app);
    expect_panel_style(bounds(app, dialog), theme.surface, theme.border, theme.radius, 1, 0);
    assert(bounds(app, details).x == original_details.x);
    expect_title_style(theme.text, theme.font_size);

    set_open(app, dialog, false);
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_CLOSED);
    shadows.layers[0].sigma = 6;
    shadows.count = 2;
    assert(cui_bridge_set_target_box_shadows_v1(app, dialog, sizeof target, &target, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof style, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_configure_v1(app, dialog, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_shadow_target_query_v1(app, dialog, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK &&
           !info.flags);
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    expect_panel_style(bounds(app, dialog), theme.surface, theme.border, theme.radius, 1, 0);
    assert(cui_bridge_node_remove(app, dialog) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof style, &style) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_action_capacity(bool grouped) {
    cui_bridge_app *app = create_app(1);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Commit?");
    const cui_bridge_dialog_config_v1 config = {0};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    cui_bridge_node parent =
        grouped ? make_node(app, footer, CUI_BRIDGE_BUTTON_GROUP, "Actions") : footer;
    cui_bridge_node action = make_node(app, parent, CUI_BRIDGE_BUTTON, "Commit");
    assert(cui_bridge_dialog_set_action_v1(app, action, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    cui_bridge_rect rect = bounds(app, action);
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(!is_open(app, dialog));
    action_notice(app, action, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
                  CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    expect_empty(app);

    set_open(app, dialog, true);
    set_open(app, dialog, false);
    uint64_t first_close_frame = app->last_core_frame;
    set_open(app, dialog, true);
    assert(cui_bridge_set_open(app, dialog, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(!is_open(app, dialog));
    assert(close_notice(app, dialog, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1,
                        0, 0)
               .frame_sequence == first_close_frame);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_guarded(cui_bridge_app *app, cui_bridge_notification_v1 *out) {
    cui_bridge_collection_notification_v1 collection;
    char text[8];
    uint32_t text_size, selected_count;
    const uint64_t mask = CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2 |
                          CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 | CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        app, sizeof collection, mask, &collection, text, sizeof text, &text_size, NULL, 0,
        &selected_count, NULL);
    if (status == CUI_BRIDGE_OK) {
        assert(collection.struct_size == sizeof collection && collection.schema_version == 1);
        assert(text_size == 1 && !text[0] && !selected_count);
        *out = collection.notification;
    }
    return status;
}

static cui_bridge_notification_v1 dismiss_notice(cui_bridge_app *app, cui_bridge_node dialog,
                                                 uint32_t result, uint32_t cause, uint32_t source,
                                                 uint32_t event_index) {
    cui_bridge_notification_v1 event;
    assert(poll_guarded(app, &event) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS);
    assert(same_node(event.node, dialog) && event.node_kind == app->nodes[dialog.slot].kind);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_REQUEST && !event.legacy.value);
    const cui_bridge_dialog_close_notice_v1 *request = &event.payload.dialog_dismiss;
    assert(request->result == result && request->cause == cause && request->source == source);
    assert(request->flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(request->event_index == event_index && is_open(app, dialog));
    return event;
}

static void test_grouped_dialog_actions(bool guarded) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    cui_bridge_node opener = make_node(app, root, CUI_BRIDGE_BUTTON, "Edit team");
    const cui_bridge_kind kind = guarded ? CUI_BRIDGE_ALERT_DIALOG : CUI_BRIDGE_DIALOG;
    cui_bridge_node dialog = make_node(app, root, kind, "Team settings");
    const cui_bridge_dialog_config_v1 config = {
        .width = 400, .flags = guarded ? CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1 : 0};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "Footer");
    cui_bridge_node group = make_node(app, footer, CUI_BRIDGE_BUTTON_GROUP, "Team actions");
    cui_bridge_node cancel = make_node(app, group, CUI_BRIDGE_BUTTON, "Cancel");
    cui_bridge_node save = make_node(app, group, CUI_BRIDGE_BUTTON, "Save");
    cui_bridge_node help = make_node(app, group, CUI_BRIDGE_BUTTON, "Help");
    const uint32_t confirm = CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1;
    const uint32_t discard = CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                                                    &cancel, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, save, confirm) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_ACTION_V1,
                                                    NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, save, confirm) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, cancel, discard) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1,
                                                    &cancel, 1) == CUI_BRIDGE_INVALID_STATE);

    step(app);
    click(app, opener);
    next_event(app, opener, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, dialog, true);
    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    click(app, save);
    assert(is_open(app, dialog));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    step(app);

    const cui_id save_id = app->nodes[save.slot].id, cancel_id = app->nodes[cancel.slot].id;
    assert(cui_queue_accessibility_action(app->ui, app->nodes[help.slot].id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, cancel_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    next_event(app, help, CUI_BRIDGE_EVENT_CLICK);
    const uint32_t assistive = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
    cui_bridge_notification_v1 saved = action_notice(app, save, dialog, confirm, assistive);
    if (guarded) {
        const cui_bridge_notification_v1 request = dismiss_notice(
            app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED, CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1, assistive,
            saved.payload.dialog_action.event_index);
        assert(saved.frame_sequence == request.frame_sequence);
        cui_bridge_notification_v1 cancelled =
            action_notice(app, cancel, dialog, discard, assistive);
        assert(cancelled.frame_sequence == saved.frame_sequence &&
               cancelled.payload.dialog_action.event_index >
                   saved.payload.dialog_action.event_index);
        dismiss_notice(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1,
                       assistive, cancelled.payload.dialog_action.event_index);
        expect_empty(app);
        assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED) ==
               CUI_BRIDGE_OK);
        step(app);
    }
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED);
    assert(!is_open(app, dialog) && cui_focused(app->ui) == app->nodes[opener.slot].id);
    expect_empty(app);

    assert(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_NONE_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, cancel, CUI_BRIDGE_DIALOG_ACTION_NONE_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                                                    &cancel, 1) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    click(app, save);
    next_event(app, save, CUI_BRIDGE_EVENT_CLICK);
    next_event(app, group, CUI_BRIDGE_EVENT_CHANGE);
    uint32_t mode, count;
    cui_bridge_node selected;
    assert(cui_bridge_button_group_get_selection_v1(app, group, &mode, &selected, 1, &count) ==
           CUI_BRIDGE_OK);
    assert(mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 && count == 1 && same_node(selected, save));
    assert(is_open(app, dialog));
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_wrapped_footer_actions(void) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Edit status");
    const cui_bridge_dialog_config_v1 config = {.width = 460};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "Footer");
    const cui_bridge_dialog_style_v1 style = {
        .slots = {[CUI_BRIDGE_DIALOG_FOOTER_V1 - 1] = {.fields = CUI_BRIDGE_DIALOG_SLOT_PADDING_V1 |
                                                                 CUI_BRIDGE_DIALOG_SLOT_GAP_V1,
                                                       .padding = 12,
                                                       .gap = 9}}};
    assert(cui_bridge_dialog_set_style_v1(app, dialog, sizeof style, &style) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE,
                                              .font_size = 19};
    assert(cui_bridge_set_text_defaults_v2(app, footer, &type) == CUI_BRIDGE_OK);
    cui_bridge_node status = make_node(app, footer, CUI_BRIDGE_LABEL, "Unsaved");
    cui_bridge_node group = make_node(app, footer, CUI_BRIDGE_BUTTON_GROUP, "Draft actions");
    cui_bridge_node cancel = make_node(app, group, CUI_BRIDGE_BUTTON, "Cancel");
    cui_bridge_node help = make_node(app, group, CUI_BRIDGE_BUTTON, "Help");
    cui_bridge_node save = make_node(app, group, CUI_BRIDGE_BUTTON, "Save");
    assert(cui_bridge_set_design_size(app, save, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    cui_bridge_button_group_shell_v1 shell = {.struct_size = sizeof shell,
                                              .schema_version = 1,
                                              .padding = 8,
                                              .segment_width = 88,
                                              .row_gap = 6};
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);

    step(app);
    set_open(app, dialog, true);
    assert(bounds(app, cancel).y == bounds(app, help).y &&
           bounds(app, cancel).y == bounds(app, save).y);
    const cui_bridge_node tip = make_node(app, footer, CUI_BRIDGE_TOOLTIP, "About status");
    assert(cui_bridge_set_anchor(app, tip, help) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, cancel).y == bounds(app, help).y &&
           bounds(app, cancel).y == bounds(app, save).y);
    const cui_id save_id = app->nodes[save.slot].id;
    assert(cui_queue_accessibility_action(app->ui, save_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == save_id);
    expect_empty(app);

    const float wide = app->width;
    app->width = 328;
    step(app);
    const cui_bridge_rect note = bounds(app, status);
    const cui_bridge_rect actions = bounds(app, group);
    const cui_bridge_rect panel = bounds(app, dialog);
    assert(bounds(app, save).y > bounds(app, cancel).y);
    assert(actions.x >= note.x + note.width + 9 &&
           actions.x + actions.width <= panel.x + panel.width - 12);
    assert(cui_focused(app->ui) == save_id);
    cui_design_metrics base;
    assert(cui_design_measure(CUI_DESIGN_BASE, app->theme.font_size / 16, &base));
    size_t labels = 0, sized_labels = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_TEXT &&
            ((cmd->text.length == 4 && !memcmp(cmd->text.data, "Save", 4)) ||
             (cmd->text.length == 7 && !memcmp(cmd->text.data, "Unsaved", 7)))) {
            assert(cmd->font_size == 19);
            labels++;
        }
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == 4 &&
            !memcmp(cmd->text.data, "Help", 4)) {
            assert(cmd->font_size == base.font_size);
            sized_labels++;
        }
    }
    assert(labels == 2 && sized_labels == 1);
    expect_empty(app);

    app->width = 196;
    step(app);
    const cui_bridge_rect narrow_note = bounds(app, status);
    const cui_bridge_rect narrow_actions = bounds(app, group);
    assert(narrow_actions.x == narrow_note.x &&
           narrow_actions.y >= narrow_note.y + narrow_note.height + 9);
    assert(bounds(app, save).y > bounds(app, help).y && cui_focused(app->ui) == save_id);
    expect_empty(app);

    app->width = wide;
    step(app);
    assert(bounds(app, cancel).y == bounds(app, save).y && cui_focused(app->ui) == save_id);
    shell.max_width = 180;
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, save).y > bounds(app, cancel).y && bounds(app, group).width <= 180);
    const cui_bridge_node more = make_node(app, footer, CUI_BRIDGE_BUTTON, "Learn more");
    step(app);
    const cui_bridge_rect inline_group = bounds(app, group);
    const cui_bridge_rect inline_note = bounds(app, status);
    const cui_bridge_rect inline_more = bounds(app, more);
    assert(inline_group.x >= inline_note.x + inline_note.width + 9 &&
           inline_more.x >= inline_group.x + inline_group.width + 9);
    assert(cui_focused(app->ui) == save_id);
    expect_empty(app);

    app->width = 244;
    step(app);
    const cui_bridge_rect stacked_group = bounds(app, group);
    assert(stacked_group.y > bounds(app, status).y &&
           bounds(app, more).y >= stacked_group.y + stacked_group.height + 9);
    assert(cui_focused(app->ui) == save_id);
    expect_empty(app);

    /* The wrapping group can stay inline beside another, fitted group. */
    const cui_bridge_node logs = make_node(app, footer, CUI_BRIDGE_BUTTON_GROUP, "Tools");
    (void)make_node(app, logs, CUI_BRIDGE_BUTTON, "Log");
    app->width = wide;
    step(app);
    const cui_bridge_rect fitted = bounds(app, logs), help_button = bounds(app, more);
    const cui_bridge_rect arranged = bounds(app, group), arranged_note = bounds(app, status);
    assert(arranged.x >= arranged_note.x + arranged_note.width + 9);
    assert(fitted.x >= help_button.x + help_button.width + 9);
    assert(cui_focused(app->ui) == save_id);
    expect_empty(app);

    click(app, save);
    action_notice(app, save, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
                  CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_guarded_dialog(void) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node behind = make_node(app, root, CUI_BRIDGE_BUTTON, "Edit settings");
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Unsaved settings");
    cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    cui_bridge_node button = make_node(app, footer, CUI_BRIDGE_BUTTON, "Save changes");
    assert(cui_bridge_dialog_set_action_v1(app, button, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_CLOSED) ==
           CUI_BRIDGE_INVALID_STATE);
    step(app);
    click(app, behind);
    next_event(app, behind, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, dialog, true);

    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const uint32_t keyboard = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    const uint32_t assistive = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, 2, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, 2, 2) == CUI_BRIDGE_OK);
    step(app);

    const uint64_t mask = CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2;
    uint64_t supported = cui_bridge_collection_notification_payloads_v2();
    assert((uint32_t)supported ==
           (cui_bridge_notification_value_payloads_v1() | CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1));
    assert(supported & mask);
    cui_bridge_collection_notification_v1 untouched;
    memset(&untouched, 0xa5, sizeof untouched);
    unsigned char previous[sizeof untouched];
    memcpy(previous, &untouched, sizeof previous);
    uint32_t required = 9, count = 9;
    assert(cui_bridge_poll_collection_notification_v2(app, sizeof untouched, UINT64_C(1) << 63,
                                                      &untouched, NULL, 0, &required, NULL, 0,
                                                      &count, NULL) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(required == 9 && count == 9 && !memcmp(previous, &untouched, sizeof untouched));
    assert(cui_bridge_poll_collection_notification_v2(app, sizeof untouched, mask, &untouched, NULL,
                                                      0, &required, NULL, 0, &count,
                                                      NULL) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !count && !memcmp(previous, &untouched, sizeof untouched));
    cui_bridge_notification_v1 first = dismiss_notice(
        app, dialog, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1, keyboard, 1);
    cui_bridge_notification_v1 next =
        dismiss_notice(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED,
                       CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1, pointer, 3);
    assert(first.frame_sequence == next.frame_sequence &&
           poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(is_open(app, dialog) && poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);

    cui_bridge_rect rect = bounds(app, button);
    float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    for (unsigned i = 0; i < 2; ++i) {
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    }
    step(app);
    for (unsigned i = 0; i < 2; ++i) {
        const cui_bridge_notification_v1 click =
            action_notice(app, button, dialog, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1, pointer);
        const cui_bridge_notification_v1 request =
            dismiss_notice(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED,
                           CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1, pointer, 2 * i + 1);
        assert(click.frame_sequence == request.frame_sequence &&
               click.payload.dialog_action.event_index ==
                   request.payload.dialog_dismiss.event_index);
    }
    assert(poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_dialog_set_action_v1(app, button, CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, app->nodes[button.slot].id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    action_notice(app, button, dialog, CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1, assistive);
    dismiss_notice(app, dialog, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_FOOTER_V1,
                   assistive, 0);

    cui_id icon = cui_surface_part_id(app->nodes[dialog.slot].surface_state.overlay.id, 1);
    assert(cui_queue_accessibility_action(app->ui, icon, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    dismiss_notice(app, dialog, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_ICON_V1,
                   assistive, 0);
    assert(cui_bridge_set_disabled(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    click_at(app, 2, 2);
    click(app, button);
    assert(is_open(app, dialog) && poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_dialog_close_v1(app, dialog, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED) == CUI_BRIDGE_OK);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED) == CUI_BRIDGE_OK);
    assert(is_open(app, dialog) && poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);
    step(app);
    close_notice(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED, CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1, 0,
                 0);
    assert(cui_focused(app->ui) == app->nodes[behind.slot].id);
    assert(cui_bridge_set_disabled(app, dialog, 0) == CUI_BRIDGE_OK);
    set_open(app, dialog, true);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(is_open(app, dialog));
    cui_bridge_notification_v1 legacy;
    char text[8];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof legacy,
                                                 CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, &legacy, text,
                                                 sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_empty(app); /* The legacy extended stream also skips proposals. */
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_node_remove(app, dialog) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_guarded(app, &next) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_ACCEPTED) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(first.payload.dialog_dismiss.cause == CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1);
    cui_bridge_destroy(app);
}

static void test_guarded_alert_capacity(void) {
    cui_bridge_app *app = create_app(1);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node alert = make_node(app, root, CUI_BRIDGE_ALERT_DIALOG, "Publish report?");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1};
    assert(cui_bridge_dialog_configure_v1(app, alert, sizeof config, &config) == CUI_BRIDGE_OK);
    set_open(app, alert, true);
    cui_id cancel = cui_surface_part_id(app->nodes[alert.slot].surface_state.overlay.id, 3);
    assert(cui_bounds(app->ui, cancel).w > 0);
    cui_focus(app->ui, cancel);
    key(app, CUI_BRIDGE_KEY_ENTER);
    click_at(app, 2, 2); /* AlertDialog ignores the backdrop by default. */
    cui_id confirm = cui_surface_part_id(app->nodes[alert.slot].surface_state.overlay.id, 2);
    assert(cui_queue_accessibility_action(app->ui, confirm, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    dismiss_notice(app, alert, CUI_BRIDGE_SURFACE_CANCELLED, CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1,
                   CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    cui_bridge_notification_v1 event;
    assert(poll_guarded(app, &event) == CUI_BRIDGE_EMPTY && is_open(app, alert));
    assert(cui_queue_accessibility_action(app->ui, confirm, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    dismiss_notice(app, alert, CUI_BRIDGE_SURFACE_ACCEPTED, CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1,
                   CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    set_open(app, alert, false);
    close_notice(app, alert, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1, 0, 0);
    assert(poll_guarded(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void choice_shadow(cui_bridge_app *app, cui_bridge_node node, uint32_t role,
                          uint32_t color) {
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, role, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, node, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    uint32_t flags = CUI_BRIDGE_SHADOW_SUPPORTED;
    if (role == CUI_BRIDGE_SHADOW_POPUP)
        flags |= CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION;
    assert(info.flags == flags);
    const cui_bridge_box_shadows_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 2, .sigma = 3, .rgba = color}},
    };
    assert(cui_bridge_set_target_box_shadows_v1(app, node, sizeof target, &target, sizeof style,
                                                &style) == CUI_BRIDGE_OK);
}

static void painted_choice_shadow(cui_context *ui, cui_id id, uint8_t color) {
    size_t count = 0;
    for (size_t i = 0; i < submitted.count; i++) {
        const cui_draw_command *draw = &submitted.commands[i];
        if (draw->type != CUI_DRAW_DROP_SHADOW || draw->shadow.layer.color.r != color ||
            draw->shadow.layer.color.g != 0x33)
            continue;
        assert(id);
        cui_rect bounds = cui_bounds(ui, id);
        cui_rect caster = draw->shadow.caster;
        assert(bounds.x == caster.x && bounds.y == caster.y && bounds.w == caster.w &&
               bounds.h == caster.h);
        count++;
    }
    assert(count == (id != 0));
}

static void test_composed_choice_shadows(void) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "Workspace");
    cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open Preferences");
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Preferences");
    const cui_bridge_dialog_config_v1 config = {.width = 340, .height = 230};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node body = make_slot(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1, "Options");
    cui_bridge_node scrolling = make_node(app, body, CUI_BRIDGE_SCROLLABLE, "Options scroller");
    assert(cui_bridge_set_visual_size(app, scrolling, 240, 100) == CUI_BRIDGE_OK);
    cui_bridge_node choice = make_node(app, scrolling, CUI_BRIDGE_SELECT, "Notifications");
    cui_bridge_node item = make_node(app, choice, CUI_BRIDGE_ITEM, "Important only");
    assert(cui_bridge_set_detail_text(app, choice, "Choose notifications") == CUI_BRIDGE_OK);
    choice_shadow(app, choice, CUI_BRIDGE_SHADOW_MAIN, 0x213344ff);
    choice_shadow(app, choice, CUI_BRIDGE_SHADOW_POPUP, 0x473344ff);
    cui_id choice_id = app->nodes[choice.slot].id;
    cui_id popup_id = app->nodes[choice.slot].choice_popup.overlay.id;

    step(app);
    painted_choice_shadow(app->ui, 0, 0x21);
    painted_choice_shadow(app->ui, 0, 0x47);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, dialog, true);
    painted_choice_shadow(app->ui, choice_id, 0x21);
    painted_choice_shadow(app->ui, 0, 0x47);
    click(app, choice);
    painted_choice_shadow(app->ui, popup_id, 0x47);
    click(app, item);
    assert(same_node(next_event(app, choice, CUI_BRIDGE_EVENT_CHANGE).selected, item));
    painted_choice_shadow(app->ui, 0, 0x47);
    click(app, choice);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(is_open(app, dialog) && cui_focused(app->ui) == choice_id);
    painted_choice_shadow(app->ui, choice_id, 0x21);
    painted_choice_shadow(app->ui, 0, 0x47);
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    painted_choice_shadow(app->ui, 0, 0x21);

    cui_bridge_node tabs = make_node(app, root, CUI_BRIDGE_TABS, "Views");
    cui_bridge_node primary = make_node(app, tabs, CUI_BRIDGE_ITEM, "Overview");
    cui_bridge_node secondary = make_node(app, tabs, CUI_BRIDGE_ITEM, "Status");
    cui_bridge_node menu = make_node(app, secondary, CUI_BRIDGE_MENU, "Status actions");
    (void)make_node(app, menu, CUI_BRIDGE_ITEM, "Review");
    choice_shadow(app, menu, CUI_BRIDGE_SHADOW_ROOT, 0x543344ff);
    assert(cui_bridge_set_selected(app, tabs, primary) == CUI_BRIDGE_OK);
    step(app);
    painted_choice_shadow(app->ui, 0, 0x54);
    assert(cui_bridge_set_selected(app, tabs, secondary) == CUI_BRIDGE_OK);
    step(app);
    painted_choice_shadow(app->ui, app->nodes[menu.slot].id, 0x54);
    assert(cui_bridge_set_selected(app, tabs, primary) == CUI_BRIDGE_OK);
    step(app);
    painted_choice_shadow(app->ui, 0, 0x54);

    cui_bridge_node list = make_node(app, primary, CUI_BRIDGE_LIST, "Unread messages");
    cui_bridge_node option = make_node(app, list, CUI_BRIDGE_ITEM, "A message");
    cui_bridge_node ignored = make_node(app, option, CUI_BRIDGE_COLUMN, "Unrendered children");
    cui_bridge_node hidden = make_node(app, ignored, CUI_BRIDGE_SELECT, "Unrendered choice");
    const cui_bridge_shadow_target_v1 panel = {sizeof panel, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, hidden, sizeof panel, &panel, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.flags == 0);
    assert(cui_bridge_reset_target_box_shadows_v1(app, hidden, sizeof panel, &panel) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    expect_empty(app);
    cui_bridge_destroy(app);
}

typedef enum {
    DIRECT_POPUP,
    SETTINGS_DESCRIPTION_POPUP,
    DOCK_TOOLBAR_POPUP,
    DATA_TABLE_CELL_POPUP
} popup_host;

static cui_bridge_node make_child_popup(cui_bridge_app *app, cui_bridge_node parent,
                                        cui_bridge_kind kind, popup_host host) {
    if (host == SETTINGS_DESCRIPTION_POPUP) {
        const cui_bridge_node settings =
            make_node(app, parent, CUI_BRIDGE_SETTINGS, "Export preferences");
        const cui_bridge_node page = make_node(app, settings, CUI_BRIDGE_ITEM, "Reports");
        const cui_bridge_node group = make_node(app, page, CUI_BRIDGE_ITEM, "File formats");
        const cui_bridge_node field = make_node(app, group, CUI_BRIDGE_CHECKBOX, "Save defaults");
        assert(cui_bridge_set_visual_size(app, settings, 560, 340) == CUI_BRIDGE_OK);
        cui_bridge_node popup;
        assert(cui_bridge_settings_live_description_create_v1(app, field, kind, "Export options",
                                                              &popup) == CUI_BRIDGE_OK);
        return popup;
    }
    if (host == DOCK_TOOLBAR_POPUP) {
        const cui_bridge_node dock = make_node(app, parent, CUI_BRIDGE_DOCK, "Reports");
        const cui_bridge_node panel = make_node(app, dock, CUI_BRIDGE_ITEM, "Reports pane");
        assert(cui_bridge_set_visual_size(app, dock, 390, 220) == CUI_BRIDGE_OK);
        cui_bridge_node toolbar;
        assert(cui_bridge_dock_panel_toolbar_create_v1(app, panel, "Export tools", &toolbar) ==
               CUI_BRIDGE_OK);
        parent = toolbar;
    }
    return make_node(app, parent, kind, "Export options");
}

static void open_child_popup(cui_bridge_app *app, cui_id trigger, popup_host host) {
    if (host == SETTINGS_DESCRIPTION_POPUP) {
        assert(cui_queue_accessibility_action(app->ui, trigger, CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
    } else {
        const cui_rect target = cui_bounds(app->ui, trigger);
        assert(target.w > 0 && target.h > 0);
        click_at(app, target.x + target.w / 2, target.y + target.h / 2);
    }
}

static void test_surface_closes_child_popup(cui_bridge_kind kind, cui_bridge_kind control,
                                            bool animated, popup_host host) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open preferences");
    cui_bridge_node surface = make_node(app, root, kind, "Preferences");
    cui_bridge_node actions;
    if (host != DIRECT_POPUP && kind == CUI_BRIDGE_SHEET) {
        const cui_bridge_sheet_config_v1 config = {.thickness = 610,
                                                   .animation_seconds = animated ? .16f : 0};
        assert(cui_bridge_sheet_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        actions = surface;
    } else if (kind == CUI_BRIDGE_SHEET) {
        const cui_bridge_sheet_config_v1 config = {.thickness = 300,
                                                   .animation_seconds = animated ? .16f : 0};
        assert(cui_bridge_sheet_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        assert((animated ? cui_bridge_sheet_header_create_v1(app, surface, "Actions", &actions)
                         : cui_bridge_sheet_footer_create_v1(app, surface, "Actions", &actions)) ==
               CUI_BRIDGE_OK);
    } else if (kind == CUI_BRIDGE_POPOVER) {
        const cui_bridge_popover_config_v1 config = {.width = 300, .height = 245};
        assert(cui_bridge_set_anchor(app, surface, launch) == CUI_BRIDGE_OK);
        assert(cui_bridge_popover_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        actions = surface;
    } else {
        const bool direct = host == DIRECT_POPUP;
        const cui_bridge_dialog_config_v1 config = {.width = direct ? 340 : 620,
                                                    .height = direct ? 245 : 420};
        assert(cui_bridge_dialog_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        actions =
            make_slot(app, surface,
                      direct ? CUI_BRIDGE_DIALOG_FOOTER_V1 : CUI_BRIDGE_DIALOG_BODY_V1, "Actions");
    }
    cui_bridge_node picker = make_child_popup(app, actions, control, host);
    if (control == CUI_BRIDGE_COMBOBOX) {
        assert(cui_bridge_set_text(app, picker, "") == CUI_BRIDGE_OK);
        assert(cui_bridge_set_detail_text(app, picker, "Export options") == CUI_BRIDGE_OK);
    }
    cui_bridge_node item = make_node(app, picker, CUI_BRIDGE_ITEM, "PDF");
    cui_bridge_node saved = make_node(app, picker, CUI_BRIDGE_ITEM, "PNG");
    assert(cui_bridge_set_selected(app, picker, saved) == CUI_BRIDGE_OK);
    cui_bridge_node_record *node = &app->nodes[picker.slot];
    cui_overlay *popup = bridge_popup_overlay(node);
    const cui_id trigger = bridge_popup_trigger(node);

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 1U); ++i)
        step(app);
    open_child_popup(app, trigger, host);
    assert(popup->open);
    step(app);
    expect_empty(app);

    assert(cui_bridge_set_open(app, surface, 0) == CUI_BRIDGE_OK);
    cui_bridge_rect old_item;
    assert(cui_bridge_node_bounds(app, item, &old_item) == CUI_BRIDGE_OK);
    /* Previous-frame input must not commit a child value in the close step. */
    click_at(app, old_item.x + old_item.width / 2, old_item.y + old_item.height / 2);
    assert(!popup->open);
    if (animated) {
        assert(is_open(app, surface));
        cui_bridge_rect hidden;
        assert(cui_bridge_node_bounds(app, item, &hidden) == CUI_BRIDGE_INVALID_STATE);
        expect_empty(app);
        for (unsigned i = 0; i < 12; ++i)
            step(app);
    }
    expect_close(app, surface, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, picker, &selected) == CUI_BRIDGE_OK);
    assert(same_node(selected, saved));
    expect_empty(app);

    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 1U); ++i)
        step(app);
    assert(!popup->open);
    cui_bridge_rect hidden;
    assert(cui_bridge_node_bounds(app, item, &hidden) == CUI_BRIDGE_INVALID_STATE);
    open_child_popup(app, trigger, host);
    assert(popup->open);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!popup->open && is_open(app, surface));
    assert(cui_focused(app->ui) == trigger);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void expect_picker_popup(cui_bridge_app *app, cui_bridge_node picker, bool open) {
    bool color = app->nodes[picker.slot].kind == CUI_BRIDGE_COLOR_PICKER;
    const uint32_t mask =
        color ? CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1 : CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[16];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && same_node(event.node, picker));
    uint32_t source =
        open ? CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 : CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    if (color) {
        assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP);
        cui_bridge_color_picker_popup_notice_v1 popup = event.payload.color_picker_popup;
        assert(popup.open == open && popup.source == source &&
               (popup.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
        assert(popup.reason == (open ? CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1
                                     : CUI_BRIDGE_COLOR_PICKER_POPUP_ESCAPE_V1));
    } else {
        assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP);
        cui_bridge_date_picker_popup_notice_v1 popup = event.payload.date_picker_popup;
        assert(popup.open == open && popup.source == source &&
               (popup.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
        assert(popup.reason == (open ? CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1
                                     : CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1));
    }
}

static void test_surface_closes_calendar_or_color(cui_bridge_kind control, bool animated,
                                                  bool date_actions, popup_host host) {
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open preferences");
    cui_bridge_node surface, parent;
    if (animated) {
        surface = make_node(app, root, CUI_BRIDGE_SHEET, "Preferences");
        const cui_bridge_sheet_config_v1 config = {
            .thickness = host == SETTINGS_DESCRIPTION_POPUP ? 610 : 325, .animation_seconds = .16f};
        assert(cui_bridge_sheet_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        parent = surface;
        if (control == CUI_BRIDGE_COLOR_PICKER)
            assert(cui_bridge_sheet_header_create_v1(app, surface, "Pick a value", &parent) ==
                   CUI_BRIDGE_OK);
    } else {
        surface = make_node(app, root, CUI_BRIDGE_DIALOG, "Preferences");
        const bool settings = host == SETTINGS_DESCRIPTION_POPUP;
        const cui_bridge_dialog_config_v1 config = {.width = settings ? 620 : 360,
                                                    .height = settings ? 420 : 245};
        assert(cui_bridge_dialog_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        parent = make_slot(app, surface, CUI_BRIDGE_DIALOG_BODY_V1, "Pick a value");
    }
    if (host == DATA_TABLE_CELL_POPUP) {
        const char *headers[] = {"Review time"};
        const char *cells[] = {"Team review"};
        const uint32_t rows[] = {7};
        cui_bridge_node table = make_node(app, parent, CUI_BRIDGE_DATA_TABLE, "Schedule");
        assert(cui_bridge_set_visual_size(app, table, 300, 90) == CUI_BRIDGE_OK);
        assert(cui_bridge_data_table_set_keyed(app, table, headers, 1, cells, rows, 1) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_data_table_cell_live_content_create_v1(app, table, rows[0], 0, "Review",
                                                                 &parent) == CUI_BRIDGE_OK);
    }
    cui_bridge_node picker = make_child_popup(app, parent, control, host);
    if (host != DIRECT_POPUP) {
        assert(cui_bridge_set_visual_size(app, picker, 120, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_design_size(app, picker, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    }
    cui_bridge_node_record *node = &app->nodes[picker.slot];
    const uint32_t original_color = UINT32_C(0x1f6c3eff);
    const cui_bridge_date_time_v1 original_date = {{2026, 5, 10}, {7, 25, 0}};
    cui_overlay *popup;
    if (control == CUI_BRIDGE_COLOR_PICKER) {
        const cui_bridge_color_picker_popup_config_v1 config = {
            .struct_size = sizeof config,
            .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
            .palette_count = 1,
            .palette_rgba = {UINT32_C(0x9e63f680)}};
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, &config) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_color_rgba(app, picker, original_color) == CUI_BRIDGE_OK);
        popup = &node->color_popup->state.overlay;
    } else {
        if (control == CUI_BRIDGE_DATE_TIME_PICKER) {
            assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &original_date) ==
                   CUI_BRIDGE_OK);
            popup = &node->date_time->state.actions.picker.overlay;
        } else {
            assert(cui_bridge_set_date(app, picker, original_date.date) == CUI_BRIDGE_OK);
            if (date_actions) {
                const cui_bridge_date_range_v1 range = {original_date.date, {2026, 5, 13}};
                assert(cui_bridge_date_picker_set_range_v1(app, picker, &range) == CUI_BRIDGE_OK);
                const cui_bridge_date_picker_actions_config_v1 config = {
                    .struct_size = sizeof config,
                    .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
                    .cleanable = true};
                assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, NULL) ==
                       CUI_BRIDGE_OK);
            }
            popup = &node->date_picker_state.overlay;
        }
        assert(cui_bridge_date_picker_set_popup_events_v1(app, picker, 1) == CUI_BRIDGE_OK);
    }

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 1U); ++i)
        step(app);
    click(app, picker);
    assert(popup->open);
    expect_picker_popup(app, picker, true);
    step(app);

    cui_id stale = 0;
    if (control == CUI_BRIDGE_COLOR_PICKER) {
        size_t count;
        const cui_semantic *semantics = cui_semantics(app->ui, &count);
        for (size_t i = 0; i < count; ++i)
            if (semantics[i].role == CUI_ROLE_RADIO && semantics[i].name.length == 9 &&
                !memcmp(semantics[i].name.data, "#9E63F680", 9))
                stale = semantics[i].id;
    } else {
        stale = cui_calendar_day_id(cui_date_picker_calendar_id(node->id), (cui_date){2026, 5, 11});
    }
    cui_rect old = cui_bounds(app->ui, stale);
    assert(stale && old.w > 0 && old.h > 0);
    if (host != DIRECT_POPUP && node->date_time)
        assert(node->date_time->state.time_submitted_frame);
    assert(cui_bridge_set_open(app, surface, 0) == CUI_BRIDGE_OK);
    click_at(app, old.x + old.w / 2, old.y + old.h / 2);
    assert(!popup->open && !popup->has_bounds);
    if (host != DIRECT_POPUP && node->date_time)
        assert(!node->date_time->state.time_submitted_frame);
    if (control != CUI_BRIDGE_COLOR_PICKER)
        assert(!is_open(app, picker));
    if (animated) {
        assert(is_open(app, surface));
        assert(cui_bounds(app->ui, stale).w == 0);
        expect_empty(app);
        if (control == CUI_BRIDGE_DATE_TIME_PICKER) {
            assert(cui_bridge_set_open(app, picker, 1) == CUI_BRIDGE_OK);
            step(app);
            assert(!is_open(app, picker) && cui_bounds(app->ui, stale).w == 0);
            expect_empty(app);
        }
        for (unsigned i = 0; i < 12; ++i)
            step(app);
    }
    expect_close(app, surface, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    expect_empty(app);
    if (control == CUI_BRIDGE_COLOR_PICKER) {
        uint32_t color;
        assert(cui_bridge_get_color_rgba(app, picker, &color) == CUI_BRIDGE_OK);
        assert(color == original_color);
    } else if (control == CUI_BRIDGE_DATE_TIME_PICKER) {
        cui_bridge_date_time_v1 value;
        assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
        assert(value.date.year == 2026 && value.date.month == 5 && value.date.day == 10 &&
               value.time.hour == 7 && value.time.minute == 25);
    } else if (date_actions) {
        cui_bridge_date_range_v1 range;
        assert(cui_bridge_date_picker_get_range_v1(app, picker, &range) == CUI_BRIDGE_OK);
        assert(range.start.year == 2026 && range.start.month == 5 && range.start.day == 10 &&
               range.end.year == 2026 && range.end.month == 5 && range.end.day == 13);
    } else {
        cui_bridge_date date;
        assert(cui_bridge_get_date(app, picker, &date) == CUI_BRIDGE_OK);
        assert(date.year == 2026 && date.month == 5 && date.day == 10);
    }

    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 1U); ++i)
        step(app);
    assert(!popup->open && cui_bounds(app->ui, stale).w == 0);
    click(app, picker);
    expect_picker_popup(app, picker, true);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_picker_popup(app, picker, false);
    assert(!popup->open && is_open(app, surface) && cui_focused(app->ui) == node->id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_surface_closes_anchored_child(cui_bridge_kind parent_kind, cui_bridge_kind kind) {
    const bool animated = parent_kind == CUI_BRIDGE_SHEET;
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root =
        make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open workspace");
    const cui_bridge_node surface = make_node(app, root, parent_kind, "Workspace settings");
    cui_bridge_node body;
    if (animated) {
        const cui_bridge_sheet_config_v1 config = {.thickness = 325, .animation_seconds = .16f};
        assert(cui_bridge_sheet_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_sheet_header_create_v1(app, surface, "Tools", &body) == CUI_BRIDGE_OK);
    } else if (parent_kind == CUI_BRIDGE_POPOVER) {
        const cui_bridge_popover_config_v1 config = {.width = 360, .height = 270};
        assert(cui_bridge_set_anchor(app, surface, launch) == CUI_BRIDGE_OK);
        assert(cui_bridge_popover_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        body = surface;
    } else {
        const cui_bridge_dialog_config_v1 config = {.width = 360, .height = 270};
        assert(cui_bridge_dialog_configure_v1(app, surface, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        body = make_slot(app, surface, CUI_BRIDGE_DIALOG_BODY_V1, "Tools");
    }
    /* Give the modal a different initial focus target from the Tooltip anchor. */
    (void)make_node(app, body, CUI_BRIDGE_BUTTON, "Overview");
    const cui_bridge_node anchor = make_node(app, body, CUI_BRIDGE_BUTTON, "Account");
    const cui_bridge_node panel = make_node(app, body, kind, "Account details");
    const cui_id anchor_id = app->nodes[anchor.slot].id;
    const bool tip = kind == CUI_BRIDGE_TOOLTIP;
    const bool popover = kind == CUI_BRIDGE_POPOVER;
    const cui_bridge_node_record *panel_node = &app->nodes[panel.slot];
    const cui_id panel_id = popover ? panel_node->surface_state.overlay.id : panel_node->id;
    cui_bridge_node action = {0};
    if (!tip)
        action = make_node(app, panel, CUI_BRIDGE_BUTTON, "View profile");
    assert(cui_bridge_set_anchor(app, panel, anchor) == CUI_BRIDGE_OK);
    if (popover) {
        const cui_bridge_popover_config_v1 config = {
            .flags = CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 | CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1,
            .width = 200,
            .height = 135};
        assert(cui_bridge_popover_configure_v1(app, panel, sizeof config, &config) ==
               CUI_BRIDGE_OK);
    } else if (!tip) {
        const cui_bridge_hover_card_config_v1 config = {
            .flags = CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1 | CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
                     CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1 | CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1,
            .width = 200,
            .height = 110};
        assert(cui_bridge_hover_card_configure_v1(app, panel, sizeof config, &config) ==
               CUI_BRIDGE_OK);
    }

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, app->width - 1,
                                    app->height - 1) == CUI_BRIDGE_OK);
    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 2U); ++i)
        step(app);
    expect_empty(app);
    if (popover) {
        set_open(app, panel, true);
    } else if (tip) {
        cui_focus(app->ui, anchor_id);
        step(app);
        assert(next_event(app, panel, CUI_BRIDGE_EVENT_CHANGE).checked);
    } else {
        click(app, anchor);
        next_event(app, anchor, CUI_BRIDGE_EVENT_CLICK);
        assert(next_event(app, panel, CUI_BRIDGE_EVENT_CHANGE).checked);
    }
    step(app);
    assert(is_open(app, panel) && cui_bounds(app->ui, panel_id).w > 0);
    expect_empty(app);

    if (!tip)
        cui_focus(app->ui, app->nodes[action.slot].id);
    assert(cui_bridge_set_open(app, surface, 0) == CUI_BRIDGE_OK);
    if (!tip) {
        /* The close step must reject a click at an action from the last successful frame. */
        click(app, action);
    } else {
        step(app);
    }
    assert(!is_open(app, panel) && cui_bounds(app->ui, panel_id).w == 0);
    if (animated) {
        assert(is_open(app, surface));
        expect_empty(app);
        if (popover) {
            /* Explicit requests while the parent is exiting are withdrawn too. */
            set_open(app, panel, true);
            assert(!is_open(app, panel) && cui_bounds(app->ui, panel_id).w == 0);
            expect_empty(app);
        }
        for (unsigned i = 0; i < 12; ++i)
            step(app);
    }
    expect_close(app, surface, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    expect_empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, app->width - 1,
                                    app->height - 1) == CUI_BRIDGE_OK);
    set_open(app, surface, true);
    for (unsigned i = 0; i < (animated ? 12U : 2U); ++i)
        step(app);
    assert(!is_open(app, panel) && cui_bounds(app->ui, panel_id).w == 0);
    expect_empty(app);
    if (popover) {
        set_open(app, panel, true);
    } else if (tip) {
        cui_focus(app->ui, anchor_id);
        step(app);
        assert(next_event(app, panel, CUI_BRIDGE_EVENT_CHANGE).checked);
    } else {
        click(app, anchor);
        next_event(app, anchor, CUI_BRIDGE_EVENT_CLICK);
        assert(next_event(app, panel, CUI_BRIDGE_EVENT_CHANGE).checked);
    }
    assert(is_open(app, panel) && cui_bounds(app->ui, panel_id).w > 0);
    if (!tip)
        key(app, CUI_BRIDGE_KEY_ESCAPE);
    if (popover) {
        cui_bridge_notification_v1 notice;
        uint32_t required;
        char text[1];
        assert(cui_bridge_poll_value_notification_v1(
                   app, sizeof notice, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &notice, text,
                   sizeof text, &required) == CUI_BRIDGE_OK);
        assert(same_node(notice.node, panel) && notice.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
               notice.payload.popover_dismiss.cause == CUI_BRIDGE_POPOVER_DISMISS_ESCAPE_V1 &&
               notice.payload.popover_dismiss.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
        assert(is_open(app, panel) && is_open(app, surface));
        set_open(app, panel, false);
        expect_close(app, panel, CUI_BRIDGE_SURFACE_CLOSED);
        assert(is_open(app, surface) && cui_focused(app->ui) == anchor_id);
        expect_empty(app);
    } else if (!tip) {
        assert(!next_event(app, panel, CUI_BRIDGE_EVENT_CHANGE).checked);
        assert(!is_open(app, panel) && is_open(app, surface));
        assert(cui_focused(app->ui) == anchor_id);
    }
    cui_bridge_destroy(app);
}

static void test_press_in_portaled_popover(bool guarded_parent) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open settings");
    const cui_bridge_node parent = make_node(app, root, CUI_BRIDGE_POPOVER, "Settings");
    const cui_bridge_node opener = make_node(app, parent, CUI_BRIDGE_BUTTON, "Edit access");
    const cui_bridge_node child = make_node(app, parent, CUI_BRIDGE_POPOVER, "Access");
    const cui_bridge_node action = make_node(app, child, CUI_BRIDGE_BUTTON, "Invite");
    const cui_bridge_popover_config_v1 parent_config = {
        .flags = CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1 |
                 (guarded_parent ? CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1 : 0u),
        .width = 210,
        .height = 150};
    const cui_bridge_popover_config_v1 child_config = {.flags = CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1 |
                                                                CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1,
                                                       .width = 150,
                                                       .height = 110,
                                                       .offset = 164};
    assert(cui_bridge_set_anchor(app, parent, launch) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, child, opener) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, parent, sizeof parent_config, &parent_config) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, child, sizeof child_config, &child_config) ==
           CUI_BRIDGE_OK);

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, parent, true);
    step(app);
    click(app, opener);
    next_event(app, opener, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, child, true);
    step(app);
    const cui_rect panel = cui_bounds(app->ui, app->nodes[parent.slot].surface_state.overlay.id);
    const cui_bridge_rect hit = bounds(app, action);
    assert(panel.h > 0 && hit.width > 0 && hit.height > 0 && hit.y >= panel.y + panel.h);

    click(app, action);
    assert(is_open(app, parent) && is_open(app, child));
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    cui_bridge_notification_v1 notice;
    uint32_t required;
    char payload[8];
    const uint32_t mask = CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, payload,
                                                 sizeof payload, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(notice.node, action));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, payload,
                                                 sizeof payload, &required) == CUI_BRIDGE_EMPTY);

    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, child, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(is_open(app, parent) && cui_focused(app->ui) == app->nodes[opener.slot].id);
    const float x = app->width - 8, y = app->height - 8;
    click_at(app, x, y);
    if (guarded_parent) {
        assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, payload,
                                                     sizeof payload, &required) == CUI_BRIDGE_OK);
        assert(notice.kind == CUI_BRIDGE_NOTIFY_REQUEST && same_node(notice.node, parent) &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS);
        assert(notice.payload.popover_dismiss.cause ==
                   CUI_BRIDGE_POPOVER_DISMISS_OUTSIDE_PRESS_V1 &&
               notice.payload.popover_dismiss.source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 &&
               notice.payload.popover_dismiss.x == x && notice.payload.popover_dismiss.y == y);
        assert(is_open(app, parent));
        set_open(app, parent, false);
    }
    expect_close(app, parent,
                 guarded_parent ? CUI_BRIDGE_SURFACE_CLOSED : CUI_BRIDGE_SURFACE_CANCELLED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_disable_sheet_actions(bool in_header) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node sheet = make_node(app, root, CUI_BRIDGE_SHEET, "Reports");
    const cui_bridge_sheet_config_v1 config = {.edge = CUI_SHEET_RIGHT, .thickness = 380};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node header, footer;
    assert(cui_bridge_sheet_header_create_v1(app, sheet, "Header", &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "Footer", &footer) == CUI_BRIDGE_OK);
    const cui_bridge_node actions = in_header ? header : footer;
    const cui_bridge_node other = in_header ? footer : header;
    const cui_bridge_node inner = make_node(app, actions, CUI_BRIDGE_COLUMN, "Export controls");
    const cui_bridge_node choice = make_node(app, inner, CUI_BRIDGE_SELECT, "Format");
    const cui_bridge_node pdf = make_node(app, choice, CUI_BRIDGE_ITEM, "PDF");
    const cui_bridge_node csv = make_node(app, choice, CUI_BRIDGE_ITEM, "CSV");
    const cui_bridge_node submit = make_node(app, actions, CUI_BRIDGE_BUTTON, "Export");
    const cui_bridge_node confirmation = make_node(app, inner, CUI_BRIDGE_DIALOG, "Confirm export");
    const cui_bridge_node confirm = make_node(app, confirmation, CUI_BRIDGE_BUTTON, "Confirm");
    const cui_bridge_node review = make_node(app, other, CUI_BRIDGE_BUTTON, "Review");
    const cui_bridge_node body = make_node(app, sheet, CUI_BRIDGE_BUTTON, "Details");
    const cui_id submit_id = app->nodes[submit.slot].id;
    const cui_overlay *popup = bridge_popup_overlay(&app->nodes[choice.slot]);
    assert(cui_bridge_set_selected(app, choice, csv) == CUI_BRIDGE_OK);

    set_open(app, sheet, true);
    click(app, submit);
    next_event(app, submit, CUI_BRIDGE_EVENT_CLICK);
    assert(cui_focused(app->ui) == submit_id);
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_focused(app->ui) != submit_id);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, actions, 0) == CUI_BRIDGE_OK);
    step(app);
    click(app, choice);
    assert(popup->open);
    const cui_bridge_rect previous = bounds(app, submit), old_option = bounds(app, pdf);
    const cui_id pdf_id = app->nodes[pdf.slot].id;
    assert(cui_queue_accessibility_action(app->ui, pdf_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    click_at(app, old_option.x + old_option.width / 2, old_option.y + old_option.height / 2);
    assert(is_open(app, sheet) && !popup->open);
    assert(!cui_accessibility_action_supported(app->ui, submit_id, CUI_ACCESSIBILITY_ACTIVATE));
    const cui_bridge_rect disabled = bounds(app, submit);
    assert(previous.x == disabled.x && previous.y == disabled.y &&
           previous.width == disabled.width && previous.height == disabled.height);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, choice, &selected) == CUI_BRIDGE_OK);
    assert(same_node(selected, csv));
    expect_empty(app);

    click(app, submit);
    expect_empty(app);
    click(app, review);
    next_event(app, review, CUI_BRIDGE_EVENT_CLICK);
    click(app, body);
    next_event(app, body, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    assert(cui_bridge_set_disabled(app, actions, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!popup->open);
    click(app, choice);
    assert(popup->open);
    click(app, pdf);
    assert(same_node(next_event(app, choice, CUI_BRIDGE_EVENT_CHANGE).selected, pdf));
    click(app, submit);
    next_event(app, submit, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, confirmation, true);
    click(app, confirm);
    next_event(app, confirm, CUI_BRIDGE_EVENT_CLICK);
    const cui_bridge_rect old_confirm = bounds(app, confirm);
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    click_at(app, old_confirm.x + old_confirm.width / 2, old_confirm.y + old_confirm.height / 2);
    assert(is_open(app, sheet) && !is_open(app, confirmation));
    assert(cui_focused(app->ui) != app->nodes[confirm.slot].id);
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CANCELLED);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_sheet_focus_reveal(void) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node sheet = make_node(app, root, CUI_BRIDGE_SHEET, "Preferences");
    const cui_bridge_sheet_config_v1 config = {.edge = CUI_SHEET_RIGHT,
                                               .flags = CUI_BRIDGE_SHEET_TRAP_FOCUS_V1 |
                                                        CUI_BRIDGE_SHEET_HIDE_CLOSE_V1,
                                               .thickness = 280};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node header, footer;
    assert(cui_bridge_sheet_header_create_v1(app, sheet, "Header", &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "Footer", &footer) == CUI_BRIDGE_OK);
    const cui_bridge_node title = make_node(app, header, CUI_BRIDGE_LABEL, "Settings");
    const cui_bridge_node first = make_node(app, sheet, CUI_BRIDGE_BUTTON, "First preference");
    for (unsigned i = 0; i < 32; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Preference section %u", i + 1);
        make_node(app, sheet, CUI_BRIDGE_LABEL, label);
    }
    const cui_bridge_node last = make_node(app, sheet, CUI_BRIDGE_BUTTON, "Last preference");
    const cui_bridge_node apply = make_node(app, footer, CUI_BRIDGE_BUTTON, "Apply");
    const cui_id first_id = app->nodes[first.slot].id, last_id = app->nodes[last.slot].id;
    const cui_surface_state *state = &app->nodes[sheet.slot].surface_state;

    set_open(app, sheet, true);
    assert(cui_queue_accessibility_action(app->ui, first_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == first_id);
    const cui_bridge_rect previous = bounds(app, last);
    const cui_bridge_rect pinned_title = bounds(app, title), pinned_action = bounds(app, apply);
    assert(previous.y > state->body_viewport.y + state->body_viewport.h);
    assert(state->body_scroll == 0);

    key(app, CUI_BRIDGE_KEY_TAB);
    const cui_bridge_rect revealed = bounds(app, last);
    assert(cui_focused(app->ui) == last_id && state->body_scroll > 0);
    assert(revealed.y >= state->body_viewport.y - .1f &&
           revealed.y + revealed.height <= state->body_viewport.y + state->body_viewport.h + .1f);
    assert(bounds(app, title).y == pinned_title.y && bounds(app, apply).y == pinned_action.y);
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ENTER);
    next_event(app, last, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_remove_open_legacy_surface(cui_bridge_kind kind, bool ancestor,
                                            bool opener_survives) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root =
        make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Open preferences");
    const cui_bridge_node group = make_node(app, root, CUI_BRIDGE_COLUMN, "Preferences subtree");
    const cui_bridge_node panel = make_node(app, group, kind, "Preferences");
    cui_bridge_node apply = {0};
    if (kind != CUI_BRIDGE_ALERT_DIALOG)
        apply = make_node(app, panel, CUI_BRIDGE_BUTTON, "Apply");
    if (kind == CUI_BRIDGE_POPOVER)
        assert(cui_bridge_set_anchor(app, panel, trigger) == CUI_BRIDGE_OK);
    const cui_id trigger_id = app->nodes[trigger.slot].id;
    const cui_id panel_id = app->nodes[panel.slot].surface_state.overlay.id;

    step(app);
    click(app, trigger);
    next_event(app, trigger, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, panel, true);
    if (kind == CUI_BRIDGE_POPOVER) {
        click(app, apply);
        next_event(app, apply, CUI_BRIDGE_EVENT_CLICK);
    }
    assert(cui_focus_within(app->ui, panel_id));
    expect_empty(app);

    assert(cui_bridge_node_remove(app, ancestor ? group : panel) == CUI_BRIDGE_OK);
    if (!opener_survives) {
        assert(cui_bridge_node_remove(app, trigger) == CUI_BRIDGE_OK);
        (void)make_node(app, root, CUI_BRIDGE_BUTTON, "Open preferences");
    }
    step(app);
    assert(cui_focused(app->ui) == (opener_survives ? trigger_id : 0));
    assert(cui_bounds(app->ui, panel_id).w == 0);
    expect_empty(app);
    if (opener_survives) {
        assert(cui_queue_accessibility_action(app->ui, trigger_id, CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
        next_event(app, trigger, CUI_BRIDGE_EVENT_CLICK);
        expect_empty(app);
    }
    cui_bridge_destroy(app);
}

static void test_remove_nested_sheet(bool remove_popover) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root =
        make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open tools");
    const cui_bridge_node popover = make_node(app, root, CUI_BRIDGE_POPOVER, "Account tools");
    const cui_bridge_node open_sheet = make_node(app, popover, CUI_BRIDGE_BUTTON, "Preferences");
    const cui_bridge_node sheet = make_node(app, popover, CUI_BRIDGE_SHEET, "Edit preferences");
    const cui_bridge_node apply = make_node(app, sheet, CUI_BRIDGE_BUTTON, "Apply");
    const cui_bridge_popover_config_v1 popup_options = {.width = 250, .height = 160};
    const cui_bridge_sheet_config_v1 sheet_options = {.flags = CUI_BRIDGE_SHEET_TRAP_FOCUS_V1,
                                                      .thickness = 270};
    assert(cui_bridge_set_anchor(app, popover, launch) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popover, sizeof popup_options, &popup_options) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof sheet_options, &sheet_options) ==
           CUI_BRIDGE_OK);
    step(app);
    set_open(app, popover, true);
    step(app);
    click(app, open_sheet);
    next_event(app, open_sheet, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, sheet, true);

    const cui_id sheet_id = app->nodes[sheet.slot].surface_state.overlay.id;
    const cui_id apply_id = app->nodes[apply.slot].id;
    const cui_id remaining_trigger = app->nodes[remove_popover ? launch.slot : open_sheet.slot].id;
    assert(cui_focus_within(app->ui, sheet_id));
    assert(cui_queue_accessibility_action(app->ui, apply_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_node_remove(app, remove_popover ? popover : sheet) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, sheet_id).w == 0);
    assert(cui_focused(app->ui) == remaining_trigger);
    if (!remove_popover)
        assert(is_open(app, popover));
    expect_empty(app);
    assert(cui_queue_accessibility_action(app->ui, remaining_trigger, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    next_event(app, remove_popover ? launch : open_sheet, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_parent_close_retires_nested_surface(cui_bridge_kind parent_kind,
                                                     cui_bridge_kind child_kind) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    const cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Open inspector");
    const cui_bridge_node parent = make_node(app, root, parent_kind, "Inspector");
    const bool animated = parent_kind == CUI_BRIDGE_SHEET;
    cui_bridge_node parent_body = parent;
    if (animated) {
        const cui_bridge_sheet_config_v1 config = {.thickness = 330, .animation_seconds = .16f};
        assert(cui_bridge_sheet_configure_v1(app, parent, sizeof config, &config) == CUI_BRIDGE_OK);
        assert(cui_bridge_sheet_header_create_v1(app, parent, "Inspector header", &parent_body) ==
               CUI_BRIDGE_OK);
    } else if (parent_kind == CUI_BRIDGE_POPOVER) {
        const cui_bridge_popover_config_v1 config = {.width = 210, .height = 130};
        assert(cui_bridge_set_anchor(app, parent, launch) == CUI_BRIDGE_OK);
        assert(cui_bridge_popover_configure_v1(app, parent, sizeof config, &config) ==
               CUI_BRIDGE_OK);
    } else {
        const cui_bridge_dialog_config_v1 config = {.width = 360, .height = 260};
        assert(cui_bridge_dialog_configure_v1(app, parent, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        parent_body = make_slot(app, parent, CUI_BRIDGE_DIALOG_BODY_V1, "Inspector body");
    }
    const cui_bridge_node open_child =
        make_node(app, parent_body, CUI_BRIDGE_BUTTON, "Open confirmation");
    const cui_bridge_node child = make_node(app, parent_body, child_kind, "Confirm changes");
    cui_bridge_node body = child;
    if (child_kind == CUI_BRIDGE_ALERT_DIALOG || animated) {
        const cui_bridge_dialog_config_v1 config = {.width = 270, .height = 190};
        assert(cui_bridge_dialog_configure_v1(app, child, sizeof config, &config) == CUI_BRIDGE_OK);
        body = make_slot(app, child, CUI_BRIDGE_DIALOG_BODY_V1, "Confirmation body");
    } else if (child_kind == CUI_BRIDGE_SHEET) {
        const cui_bridge_sheet_config_v1 config = {.thickness = 280, .animation_seconds = .12f};
        assert(cui_bridge_sheet_configure_v1(app, child, sizeof config, &config) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node keep = make_node(app, body, CUI_BRIDGE_CHECKBOX, "Keep settings");
    const cui_bridge_node apply = make_node(app, body, CUI_BRIDGE_BUTTON, "Apply");
    const cui_id apply_id = app->nodes[apply.slot].id;
    const cui_id child_scope = app->nodes[child.slot].surface_state.overlay.id;
    const unsigned settle_steps = 12;

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, parent, true);
    for (unsigned i = 0; i < (animated ? settle_steps : 1); ++i)
        step(app);
    click(app, open_child);
    next_event(app, open_child, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, child, true);
    for (unsigned i = 0; i < (child_kind == CUI_BRIDGE_SHEET ? settle_steps : 1); ++i)
        step(app);
    assert(modal_state(app->ui, child_scope) == CUI_SEMANTIC_MODAL_ROOT);
    assert(modal_state(app->ui, app->nodes[launch.slot].id) == CUI_SEMANTIC_MODAL_BLOCKED);
    click(app, keep);
    assert(next_event(app, keep, CUI_BRIDGE_EVENT_CHANGE).checked);
    assert(cui_focus_within(app->ui, child_scope));
    float resized_width = 0;
    if (child_kind == CUI_BRIDGE_SHEET) {
        cui_focus(app->ui, cui_surface_part_id(child_scope, 5));
        key(app, CUI_BRIDGE_KEY_RIGHT);
        resized_width = cui_bounds(app->ui, child_scope).w;
        assert(resized_width > 280);
    }
    const cui_bridge_rect previous_apply = bounds(app, apply);
    const float x = previous_apply.x + previous_apply.width / 2;
    const float y = previous_apply.y + previous_apply.height / 2;
    const bool held = !animated && child_kind == CUI_BRIDGE_DIALOG;
    if (held) {
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        step(app);
        expect_empty(app);
    }

    assert(cui_bridge_set_open(app, parent, 0) == CUI_BRIDGE_OK);
    if (held)
        step(app);
    else
        click_at(app, x, y);
    assert(!is_open(app, child));
    assert(cui_bounds(app->ui, apply_id).w == 0);
    assert(!cui_focus_within(app->ui, child_scope));
    if (animated) {
        assert(is_open(app, parent));
        expect_empty(app);
        /* A new open request during exit must not acquire the old modal scope. */
        set_open(app, child, true);
        assert(!is_open(app, child) && cui_bounds(app->ui, apply_id).w == 0);
        set_open(app, parent, true);
        for (unsigned i = 0; i < settle_steps; ++i)
            step(app);
        assert(is_open(app, parent) && !is_open(app, child));
        expect_empty(app);
        set_open(app, parent, false);
        for (unsigned i = 0; i < settle_steps; ++i)
            step(app);
    }
    expect_close(app, parent, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    expect_empty(app);

    set_open(app, parent, true);
    for (unsigned i = 0; i < (animated ? settle_steps : 1); ++i)
        step(app);
    assert(!is_open(app, child) && cui_bounds(app->ui, apply_id).w == 0);
    if (held)
        cui_focus(app->ui, app->nodes[open_child.slot].id);
    else {
        click(app, open_child);
        next_event(app, open_child, CUI_BRIDGE_EVENT_CLICK);
    }
    set_open(app, child, true);
    for (unsigned i = 0; i < (child_kind == CUI_BRIDGE_SHEET ? settle_steps : 1); ++i)
        step(app);
    if (held) {
        const cui_bridge_rect reopened = bounds(app, apply);
        assert(x > reopened.x && x < reopened.x + reopened.width);
        assert(y > reopened.y && y < reopened.y + reopened.height);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        step(app);
        expect_empty(app);
    }
    if (resized_width)
        assert(cui_bounds(app->ui, child_scope).w == resized_width);
    uint32_t checked;
    assert(cui_bridge_get_checked(app, keep, &checked) == CUI_BRIDGE_OK && checked);
    click(app, apply);
    next_event(app, apply, CUI_BRIDGE_EVENT_CLICK);
    assert(cui_focused(app->ui) == apply_id);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    for (unsigned i = 0; i < (child_kind == CUI_BRIDGE_SHEET ? settle_steps : 0); ++i)
        step(app);
    expect_close(app, child, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(is_open(app, parent) && cui_focused(app->ui) == app->nodes[open_child.slot].id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_parent_close_retires_command_slot_surface(uint32_t role) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root =
        make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_node launch = make_node(app, root, CUI_BRIDGE_BUTTON, "Search reports");
    const cui_bridge_node parent = make_node(app, root, CUI_BRIDGE_DIALOG, "Reports");
    const cui_bridge_dialog_config_v1 config = {.width = 540, .height = 400};
    assert(cui_bridge_dialog_configure_v1(app, parent, sizeof config, &config) == CUI_BRIDGE_OK);
    const cui_bridge_node body = make_slot(app, parent, CUI_BRIDGE_DIALOG_BODY_V1, "Reports body");
    const cui_bridge_node command = make_node(app, body, CUI_BRIDGE_COMMAND, "Search tools");
    cui_bridge_node content;
    assert(cui_bridge_command_slot_create_v1(app, command, role, "Search actions", &content) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node opener = make_node(app, content, CUI_BRIDGE_BUTTON, "Reset filters");
    const cui_bridge_node child = make_node(app, content, CUI_BRIDGE_DIALOG, "Confirm reset");
    const cui_bridge_node apply = make_node(app, child, CUI_BRIDGE_BUTTON, "Confirm");
    const cui_id child_scope = app->nodes[child.slot].surface_state.overlay.id;
    const cui_id apply_id = app->nodes[apply.slot].id;

    step(app);
    click(app, launch);
    next_event(app, launch, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, parent, true);
    click(app, opener);
    next_event(app, opener, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, child, true);
    assert(cui_focus_within(app->ui, child_scope) && bounds(app, apply).width > 0);
    assert(cui_queue_accessibility_action(app->ui, apply_id, CUI_ACCESSIBILITY_ACTIVATE));
    set_open(app, parent, false);
    expect_close(app, parent, CUI_BRIDGE_SURFACE_CLOSED);
    assert(!is_open(app, child) && cui_bounds(app->ui, apply_id).w == 0);
    assert(cui_focused(app->ui) == app->nodes[launch.slot].id);
    expect_empty(app);

    set_open(app, parent, true);
    assert(!is_open(app, child) && cui_bounds(app->ui, apply_id).w == 0);
    click(app, opener);
    next_event(app, opener, CUI_BRIDGE_EVENT_CLICK);
    set_open(app, child, true);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_close(app, child, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(is_open(app, parent) && cui_focused(app->ui) == app->nodes[opener.slot].id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_responsive_dialog_body(cui_bridge_kind kind) {
    cui_bridge_app *app = create_app(0);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node opener = make_node(app, root, CUI_BRIDGE_BUTTON, "Open review");
    const cui_bridge_node dialog = make_node(app, root, kind, "Report review");
    const cui_bridge_dialog_config_v1 placement = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 620, .height = 420, .margin = 16};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof placement, &placement) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node footer = make_slot(app, dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer");
    const cui_bridge_node close = make_node(app, footer, CUI_BRIDGE_BUTTON, "Done");
    assert(cui_bridge_dialog_set_action_v1(app, close, CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node body = make_slot(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1, "body");
    const cui_bridge_node reading = make_node(app, body, CUI_BRIDGE_COLUMN, "Reading");
    const cui_bridge_node actions = make_node(app, body, CUI_BRIDGE_COLUMN, "Actions");
    const cui_bridge_node report = make_node(app, reading, CUI_BRIDGE_TEXT_VIEW, "Draft");
    const cui_bridge_node preview = make_node(app, actions, CUI_BRIDGE_BUTTON, "Preview");
    assert(cui_bridge_set_visual_size(app, report, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, report,
                               "The draft still needs a second review. Compare the latest forecast "
                               "with the notes from the last meeting before publishing.") ==
           CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 body_padding = {
        .struct_size = sizeof body_padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 6,
        .padding_right = 8,
    };
    assert(cui_bridge_set_container_layout_v1(app, body, &body_padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_container_layout_v1(app, footer, &body_padding) ==
           CUI_BRIDGE_INVALID_STATE);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = reading, .minimum = 280, .grow = 1},
        {.pane = actions, .minimum = 150},
    };
    assert(cui_bridge_set_gap(app, body, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_responsive_panes_v1(app, body, panes, 2) == CUI_BRIDGE_OK);
    cui_bridge_node invalid;
    assert(cui_bridge_node_create(app, body, CUI_BRIDGE_BUTTON, "Invalid direct pane", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);

    step(app);
    const cui_id opener_id = bridge_node(app, opener)->id;
    cui_focus(app->ui, opener_id);
    set_open(app, dialog, true);
    const cui_bridge_rect wide = bounds(app, body);
    const cui_bridge_rect left = bounds(app, reading), right = bounds(app, actions);
    assert(left.x == wide.x + 6 && left.y == right.y);
    assert(left.width == wide.width - 6 - 8 - 12 - 150 && right.width == 150);
    assert(right.x == left.x + left.width + 12);
    const float footer_y = bounds(app, close).y;
    cui_text_view_state *view = &app->nodes[report.slot].text_view->state;
    assert(view->viewport.w == left.width);
    const float initial_height = view->height;
    assert(cui_text_view_select(view, 0, 3));
    expect_empty(app);

    app->width = 390;
    const cui_id preview_id = bridge_node(app, preview)->id;
    cui_focus(app->ui, preview_id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    const cui_bridge_rect narrow = bounds(app, body);
    const cui_bridge_rect top = bounds(app, reading), bottom = bounds(app, actions);
    assert(top.x == narrow.x + 6 && bottom.x == top.x && bottom.y == top.y + top.height + 12);
    assert(top.width == narrow.width - 6 - 8 && bottom.width == top.width);
    assert(view->viewport.w == top.width && view->height > initial_height);
    assert(bounds(app, close).y == footer_y);
    const cui_str selected = cui_text_view_selected_text(view);
    assert(selected.length == 3 && !memcmp(selected.data, "The", 3));
    assert(cui_focused(app->ui) == preview_id && is_open(app, dialog));
    (void)next_event(app, preview, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    app->width = 720;
    step(app);
    assert(bounds(app, reading).width == left.width && bounds(app, actions).x == right.x);
    assert(view->height == initial_height && cui_focused(app->ui) == preview_id);
    expect_empty(app);

    assert(cui_bridge_set_responsive_panes_v1(app, body, NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, body, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, reading, -1, 0) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect reset = bounds(app, reading);
    assert(reset.width == wide.width - 6 - 8 && view->viewport.w == reset.width);
    assert(bounds(app, actions).y == reset.y + reset.height + 12);
    assert(cui_focused(app->ui) == preview_id);
    expect_empty(app);

    key(app, CUI_BRIDGE_KEY_ESCAPE);
    (void)expect_close(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(cui_focused(app->ui) == opener_id);
    expect_empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    test_responsive_dialog_body(CUI_BRIDGE_DIALOG);
    test_responsive_dialog_body(CUI_BRIDGE_ALERT_DIALOG);
    test_tooltip_typography();
    test_modal_typography(CUI_BRIDGE_DIALOG);
    test_modal_typography(CUI_BRIDGE_ALERT_DIALOG);
    test_sheet_typography();
    test_press_in_portaled_popover(false);
    test_press_in_portaled_popover(true);
    test_sheet_focus_reveal();
    test_disable_sheet_actions(true);
    test_disable_sheet_actions(false);
    test_remove_open_legacy_surface(CUI_BRIDGE_DIALOG, false, true);
    test_remove_open_legacy_surface(CUI_BRIDGE_ALERT_DIALOG, false, true);
    test_remove_open_legacy_surface(CUI_BRIDGE_SHEET, true, true);
    test_remove_open_legacy_surface(CUI_BRIDGE_SHEET, true, false);
    test_remove_open_legacy_surface(CUI_BRIDGE_POPOVER, false, true);
    test_remove_nested_sheet(false);
    test_remove_nested_sheet(true);
    test_parent_close_retires_nested_surface(CUI_BRIDGE_DIALOG, CUI_BRIDGE_DIALOG);
    test_parent_close_retires_nested_surface(CUI_BRIDGE_DIALOG, CUI_BRIDGE_ALERT_DIALOG);
    test_parent_close_retires_nested_surface(CUI_BRIDGE_DIALOG, CUI_BRIDGE_SHEET);
    test_parent_close_retires_nested_surface(CUI_BRIDGE_SHEET, CUI_BRIDGE_DIALOG);
    test_parent_close_retires_nested_surface(CUI_BRIDGE_POPOVER, CUI_BRIDGE_DIALOG);
    test_parent_close_retires_command_slot_surface(CUI_BRIDGE_COMMAND_HEADER_V1);
    test_parent_close_retires_command_slot_surface(CUI_BRIDGE_COMMAND_FOOTER_V1);
    test_parent_close_retires_command_slot_surface(CUI_BRIDGE_COMMAND_EMPTY_V1);
    test_text_view_escape();
    test_text_view_typography();
    test_composed_choice_shadows();
    test_surface_closes_child_popup(CUI_BRIDGE_DIALOG, CUI_BRIDGE_SELECT, false, DIRECT_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_ALERT_DIALOG, CUI_BRIDGE_COMBOBOX, false,
                                    DIRECT_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_SHEET, CUI_BRIDGE_DROPDOWN_BUTTON, false,
                                    DIRECT_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_SHEET, CUI_BRIDGE_MENU, true, DIRECT_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_POPOVER, CUI_BRIDGE_MENU, false, DIRECT_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_SHEET, CUI_BRIDGE_SELECT, false,
                                    SETTINGS_DESCRIPTION_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_DIALOG, CUI_BRIDGE_SELECT, false,
                                    SETTINGS_DESCRIPTION_POPUP);
    test_surface_closes_child_popup(CUI_BRIDGE_SHEET, CUI_BRIDGE_SELECT, true, DOCK_TOOLBAR_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_DATE_PICKER, false, false, DIRECT_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_DATE_PICKER, false, true, DIRECT_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_DATE_TIME_PICKER, true, false, DIRECT_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_DATE_TIME_PICKER, false, false,
                                          DATA_TABLE_CELL_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_COLOR_PICKER, true, false, DIRECT_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_COLOR_PICKER, false, false,
                                          DATA_TABLE_CELL_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_DATE_TIME_PICKER, true, false,
                                          SETTINGS_DESCRIPTION_POPUP);
    test_surface_closes_calendar_or_color(CUI_BRIDGE_COLOR_PICKER, false, false,
                                          SETTINGS_DESCRIPTION_POPUP);
    test_surface_closes_anchored_child(CUI_BRIDGE_DIALOG, CUI_BRIDGE_POPOVER);
    test_surface_closes_anchored_child(CUI_BRIDGE_SHEET, CUI_BRIDGE_POPOVER);
    test_surface_closes_anchored_child(CUI_BRIDGE_POPOVER, CUI_BRIDGE_POPOVER);
    test_surface_closes_anchored_child(CUI_BRIDGE_ALERT_DIALOG, CUI_BRIDGE_HOVER_CARD);
    test_surface_closes_anchored_child(CUI_BRIDGE_SHEET, CUI_BRIDGE_HOVER_CARD);
    test_surface_closes_anchored_child(CUI_BRIDGE_SHEET, CUI_BRIDGE_TOOLTIP);
    cui_bridge_app *app = create_app(0);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Open settings");
    test_dialog(app, root, trigger);
    test_alert(app, root);
    test_nested_escape(app, root, trigger);
    test_dialog_actions(app, root);
    test_builtin_dismissals(app, root, false);
    test_builtin_dismissals(app, root, true);
    test_unclassified_dismissals(app, root, trigger);
    cui_bridge_node dialog = make_node(app, root, CUI_BRIDGE_DIALOG, "Legacy icon");
    set_open(app, dialog, true);
    cui_id dialog_id = app->nodes[dialog.slot].surface_state.overlay.id;
    cui_rect icon = cui_bounds(app->ui, cui_surface_part_id(dialog_id, 1));
    assert(icon.w > 0 && icon.h > 0);
    click_at(app, icon.x + icon.w * .5f, icon.y + icon.h * .5f);
    close_notice(app, dialog, CUI_BRIDGE_SURFACE_CLOSED, CUI_BRIDGE_DIALOG_CLOSE_ICON_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    expect_empty(app);
    cui_bridge_destroy(app);
    test_action_capacity(false);
    test_action_capacity(true);
    test_grouped_dialog_actions(false);
    test_grouped_dialog_actions(true);
    test_wrapped_footer_actions();
    test_guarded_dialog();
    test_guarded_alert_capacity();
    test_modal_style(CUI_BRIDGE_DIALOG);
    test_modal_style(CUI_BRIDGE_ALERT_DIALOG);
    test_modal_backdrop(CUI_BRIDGE_DIALOG);
    test_modal_backdrop(CUI_BRIDGE_ALERT_DIALOG);
}
