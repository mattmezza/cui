/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, dock, draft, issues;
    cui_id draft_tab, issues_tab, draft_close, issues_close;
} workspace;

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static workspace mount(uint32_t capacity) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 480,
                                        .max_events = capacity};
    workspace w = {.app = cui_bridge_create(&options, NULL)};
    cui_bridge_app *app = w.app;
    assert(app);
    w.root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    w.dock = add(app, w.root, CUI_BRIDGE_DOCK, "Reports");
    w.draft = add(app, w.dock, CUI_BRIDGE_ITEM, "Draft");
    w.issues = add(app, w.dock, CUI_BRIDGE_ITEM, "Issues");
    cui_id dock = bridge_node(app, w.dock)->id;
    cui_id draft = bridge_node(app, w.draft)->id, issues = bridge_node(app, w.issues)->id;
    w.draft_tab = cui_dock_tab_id(dock, draft);
    w.issues_tab = cui_dock_tab_id(dock, issues);
    w.draft_close = cui_dock_close_id(dock, draft);
    w.issues_close = cui_dock_close_id(dock, issues);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, w.draft_close).w == 0);
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.draft, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_enable_live_panels_v1(app, w.dock) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.draft, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.issues, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    return w;
}

static void click(cui_bridge_app *app, cui_id id) {
    cui_rect bounds = cui_bounds(app->ui, id);
    assert(bounds.w > 0 && bounds.h > 0);
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void shortcut(cui_bridge_app *app, unsigned modifiers, bool repeat) {
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                .key = CUI_KEY_W,
                                                .modifiers = modifiers,
                                                .repeat = repeat}));
}

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status poll(const workspace *w, cui_bridge_collection_notification_v1 *out) {
    char text = '!';
    uint32_t bytes, selected;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        w->app, sizeof *out, CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2, out, &text, 1, &bytes,
        NULL, 0, &selected, NULL);
    if (status == CUI_BRIDGE_OK)
        assert(!text && bytes == 1 && !selected);
    return status;
}

static void request(const workspace *w, cui_bridge_node panel, uint8_t cause, uint8_t source,
                    uint32_t index, uint16_t modifiers, uint8_t pointer_type) {
    cui_bridge_collection_notification_v1 record;
    assert(poll(w, &record) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 frame = record.notification;
    assert(frame.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           frame.payload_kind == CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST);
    assert(frame.node_kind == CUI_BRIDGE_DOCK && same(frame.node, w->dock));
    assert(frame.legacy.type == CUI_BRIDGE_EVENT_REQUEST && frame.frame_sequence > 0);
    cui_bridge_dock_close_notice_v1 notice = frame.payload.dock_close_request;
    assert(same(notice.panel, panel) && notice.cause == cause && notice.source == source);
    assert(notice.event_index == index && notice.modifiers == modifiers &&
           notice.pointer_type == pointer_type && !notice.reserved);
    assert(notice.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(poll(w, &record) == CUI_BRIDGE_EMPTY);
}

static void test_close_requests(void) {
    workspace w = mount(8);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2);
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.draft, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.root, 1) == CUI_BRIDGE_INVALID_STATE);
    click(app, w.draft_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_ICON_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    assert(bridge_node(app, w.draft) && cui_bounds(app->ui, w.draft_close).w > 0);

    cui_focus(app->ui, w.draft_tab);
    shortcut(app, CUI_MOD_CTRL, true);
    shortcut(app, 0, false);
    shortcut(app, CUI_MOD_CTRL | CUI_MOD_SHIFT, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_SHORTCUT_V1,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2, CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_SHIFT,
            0);

    assert(cui_queue_accessibility_action(app->ui, w.draft_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, w.issues_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.issues, CUI_BRIDGE_DOCK_CLOSE_ICON_V1,
            CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 1, 0, 0);

    cui_focus(app->ui, w.draft_close);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_ICON_V1, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0,
            0, 0);
    assert(cui_bridge_node_remove(app, w.draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == w.issues_tab);
    cui_bridge_node active;
    assert(cui_bridge_dock_get_active(app, w.dock, &active) == CUI_BRIDGE_OK &&
           same(active, w.issues));

    click(app, w.issues_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex old;
    char text;
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &old, &text, 1, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_collection_notification_v1 record;
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_suppression_and_capacity(void) {
    workspace w = mount(1);
    cui_bridge_app *app = w.app;
    cui_bridge_collection_notification_v1 record;
    click(app, w.draft_close);
    assert(cui_bridge_set_disabled(app, w.draft, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_disabled(app, w.draft, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, w.draft_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_set_panel_closable_v1(app, w.draft, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY && cui_bounds(app->ui, w.draft_close).w == 0);

    assert(cui_bridge_dock_set_panel_closable_v1(app, w.draft, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    click(app, w.draft_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(poll(&w, &record) == CUI_BRIDGE_OK &&
           record.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY && bridge_node(app, w.draft));
    click(app, w.draft_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, w.draft) == CUI_BRIDGE_OK);
    cui_bridge_node current = add(app, w.dock, CUI_BRIDGE_ITEM, "Draft");
    assert(!same(current, w.draft));
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_ICON_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    assert(cui_bridge_node_remove(app, w.draft) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_modal_blocks_requests(void) {
    workspace w = mount(8);
    cui_bridge_app *app = w.app;
    cui_focus(app->ui, w.draft_tab);
    cui_bridge_node modal = add(app, w.root, CUI_BRIDGE_DIALOG, "Modal");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
                                                .width = 320};
    assert(cui_bridge_dialog_configure_v1(app, modal, sizeof config, &config) == CUI_BRIDGE_OK);
    cui_bridge_node footer;
    assert(cui_bridge_dialog_slot_create_v1(app, modal, CUI_BRIDGE_DIALOG_FOOTER_V1,
                                            "Modal actions", &footer) == CUI_BRIDGE_OK);
    add(app, footer, CUI_BRIDGE_BUTTON, "Done");
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) != w.draft_tab);
    assert(!cui_accessibility_action_supported(app->ui, w.draft_close, CUI_ACCESSIBILITY_ACTIVATE));
    shortcut(app, CUI_MOD_META, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 record;
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(bridge_node(app, w.draft));
    cui_bridge_destroy(app);
}

static void expect_toolbar_event(workspace *w, cui_bridge_node node, uint32_t kind,
                                 uint32_t payload_kind) {
    cui_bridge_collection_notification_v1 record;
    assert(poll(w, &record) == CUI_BRIDGE_OK);
    const cui_bridge_notification_v1 event = record.notification;
    assert(same(event.node, node) && event.kind == kind && event.payload_kind == payload_kind);
    assert(event.flags & CUI_BRIDGE_NOTIFY_HAS_FRAME);
    if (payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN)
        assert(event.payload.boolean_value == 1);
    assert(poll(w, &record) == CUI_BRIDGE_EMPTY);
}

static void test_panel_toolbar(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_set_visual_size(app, w.dock, 420, 320) == CUI_BRIDGE_OK);
    cui_bridge_node toolbar, other_toolbar, result;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.dock, "Invalid", &result) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Draft tools", &toolbar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Duplicate", &result) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, toolbar, CUI_BRIDGE_SELECT, "Popup", &result) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.issues, "Issue tools", &other_toolbar) ==
           CUI_BRIDGE_OK);
    cui_bridge_node save = add(app, toolbar, CUI_BRIDGE_BUTTON, "Save draft");
    cui_bridge_node pin = add(app, toolbar, CUI_BRIDGE_CHECKBOX, "Pin draft");
    cui_bridge_node body = add(app, w.draft, CUI_BRIDGE_BUTTON, "Edit draft");
    cui_bridge_node triage = add(app, other_toolbar, CUI_BRIDGE_BUTTON, "Triage issue");
    assert(cui_bridge_set_text(app, body, "Edit draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Save draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, pin, "Pin draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, triage, "Triage issue") == CUI_BRIDGE_OK);
    const cui_id save_id = bridge_node(app, save)->id, pin_id = bridge_node(app, pin)->id;
    const cui_id triage_id = bridge_node(app, triage)->id;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_rect tools = cui_bounds(app->ui, bridge_node(app, toolbar)->id);
    assert(tools.w > 0 && tools.h == 32);
    assert(cui_bounds(app->ui, bridge_node(app, body)->id).y >= tools.y + tools.h);
    assert(cui_accessibility_action_supported(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bounds(app->ui, triage_id).w == 0);
    click(app, save_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_event(&w, save, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_focused(app->ui) == save_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_event(&w, save, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_queue_accessibility_action(app->ui, pin_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_event(&w, pin, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_BOOLEAN);

    assert(cui_bridge_set_gap(app, toolbar, 500) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(app->ui, pin_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_accessibility_action_supported(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, toolbar, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_collection_notification_v1 record;
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_disabled(app, toolbar, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, toolbar, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    assert(cui_queue_accessibility_action(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_OK && same(record.notification.node, w.dock) &&
           record.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bounds(app->ui, save_id).w == 0 && cui_focused(app->ui) != save_id);
    assert(cui_accessibility_action_supported(app->ui, triage_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_move_split(app, w.dock, w.draft, w.issues, 0, .5, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_accessibility_action_supported(app->ui, save_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_accessibility_action_supported(app->ui, triage_id, CUI_ACCESSIBILITY_ACTIVATE));
    uint32_t checked;
    assert(cui_bridge_get_checked(app, pin, &checked) == CUI_BRIDGE_OK && checked == 1);

    assert(cui_bridge_node_remove(app, toolbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, save, "Stale") == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_text(app, body, "Still mounted") == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "New tools", &toolbar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, other_toolbar) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_text(app, triage, "Stale") == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, triage_id).w == 0);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

int main(void) {
    test_close_requests();
    test_suppression_and_capacity();
    test_modal_blocks_requests();
    test_panel_toolbar();
}
