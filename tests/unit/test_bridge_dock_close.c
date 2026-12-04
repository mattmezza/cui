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

static void touch(cui_bridge_app *app, cui_id id) {
    const cui_rect bounds = cui_bounds(app->ui, id);
    assert(bounds.w > 0 && bounds.h > 0);
    cui_event event = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = bounds.x + bounds.w * .5f,
                       .y = bounds.y + bounds.h * .5f,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 1};
    assert(cui_queue_event(app->ui, event));
    event.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, event));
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

static void open_panel_menu(workspace *w, cui_bridge_node panel) {
    cui_id dock = bridge_node(w->app, w->dock)->id;
    cui_id key = bridge_node(w->app, panel)->id;
    click(w->app, cui_dock_menu_id(dock, key));
    assert(cui_bridge_step(w->app, .016f) == CUI_BRIDGE_OK);
}

static void test_panel_controls(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    cui_id dock = bridge_node(app, w.dock)->id;
    cui_id draft = bridge_node(app, w.draft)->id;
    cui_id zoom = cui_dock_zoom_id(dock, draft), trigger = cui_dock_menu_id(dock, draft);
    cui_id menu_zoom = cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_ZOOM);
    cui_id menu_close = cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_CLOSE);
    cui_bridge_collection_notification_v1 record;
    assert(cui_bounds(app->ui, zoom).w > 0 && cui_bounds(app->ui, trigger).w == 0);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.root, 0, 0) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, 4, 0) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, 0, 4) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    const uint32_t placements[] = {CUI_BRIDGE_DOCK_ZOOM_TOOLBAR_V1, CUI_BRIDGE_DOCK_ZOOM_MENU_V1,
                                   CUI_BRIDGE_DOCK_ZOOM_BOTH_V1, CUI_BRIDGE_DOCK_ZOOM_NONE_V1};
    for (size_t i = 0; i < sizeof placements / sizeof placements[0]; ++i) {
        uint32_t placement = placements[i];
        assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, placement, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const bool toolbar = placement == CUI_BRIDGE_DOCK_ZOOM_TOOLBAR_V1 ||
                             placement == CUI_BRIDGE_DOCK_ZOOM_BOTH_V1;
        const bool menu =
            placement == CUI_BRIDGE_DOCK_ZOOM_MENU_V1 || placement == CUI_BRIDGE_DOCK_ZOOM_BOTH_V1;
        assert((cui_bounds(app->ui, zoom).w > 0) == toolbar);
        assert((cui_bounds(app->ui, trigger).w > 0) == menu);
        if (menu) {
            open_panel_menu(&w, w.draft);
            assert(cui_bounds(app->ui, menu_zoom).w > 0);
            assert(cui_bounds(app->ui, menu_close).w > 0);
            assert(cui_bounds(app->ui,
                              cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_CLOSE_OTHERS))
                       .w == 0);
            assert(
                cui_bounds(app->ui, cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_CLOSE_ALL))
                    .w == 0);
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
            assert(cui_bounds(app->ui, menu_zoom).w == 0);
        }
    }
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);

    const uint32_t menu_only = CUI_BRIDGE_DOCK_PANEL_CLOSE_MENU_ONLY_V1;
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, CUI_BRIDGE_DOCK_ZOOM_NONE_V1,
                                                 menu_only) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, w.draft_close).w == 0 && cui_bounds(app->ui, w.issues_close).w > 0);
    assert(cui_bounds(app->ui, zoom).w == 0);
    open_panel_menu(&w, w.draft);
    assert(cui_bounds(app->ui, menu_zoom).w == 0);
    click(app, menu_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_MENU_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);

    open_panel_menu(&w, w.draft);
    assert(cui_focused(app->ui) == menu_close);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_MENU_V1, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0,
            0, 0);

    open_panel_menu(&w, w.draft);
    assert(cui_queue_accessibility_action(app->ui, menu_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_MENU_V1,
            CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0, 0, 0);
    open_panel_menu(&w, w.draft);
    cui_rect close_bounds = cui_bounds(app->ui, menu_close);
    cui_event tap = {.type = CUI_EVENT_POINTER_DOWN,
                     .x = close_bounds.x + close_bounds.w / 2,
                     .y = close_bounds.y + close_bounds.h / 2,
                     .pointer_button = CUI_POINTER_PRIMARY,
                     .pointer_type = CUI_POINTER_TOUCH,
                     .pointer_id = 11};
    assert(cui_queue_event(app->ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, tap));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_MENU_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1);
    assert(bridge_node(app, w.draft)); /* The app declined each request. */

    open_panel_menu(&w, w.draft);
    assert(cui_queue_accessibility_action(app->ui, menu_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, w.draft, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY && cui_bounds(app->ui, menu_close).w == 0);
    assert(cui_bridge_set_disabled(app, w.draft, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, menu_close).w == 0);

    cui_focus(app->ui, w.draft_tab);
    shortcut(app, CUI_MOD_CTRL, false);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_SHORTCUT_V1,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0, CUI_BRIDGE_MOD_CTRL, 0);

    open_panel_menu(&w, w.draft);
    assert(cui_queue_accessibility_action(app->ui, menu_close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, menu_close).w == 0 && !cui_bounds(app->ui, trigger).w);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, CUI_BRIDGE_DOCK_ZOOM_MENU_V1, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, menu_close).w == 0 && cui_bounds(app->ui, trigger).w > 0);

    open_panel_menu(&w, w.draft);
    click(app, menu_zoom);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, zoom).w == 0);
    open_panel_menu(&w, w.draft);
    assert(cui_bounds(app->ui, menu_zoom).w > 0); /* Restore is still in the menu. */
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, CUI_BRIDGE_DOCK_ZOOM_NONE_V1,
                                                 menu_only) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, zoom).w > 0 && cui_bounds(app->ui, menu_zoom).w == 0 &&
           cui_bounds(app->ui, menu_close).w == 0);
    click(app, zoom);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, zoom).w == 0);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);

    open_panel_menu(&w, w.draft);
    click(app, menu_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_MENU_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    assert(cui_bridge_node_remove(app, w.draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, trigger).w == 0);
    cui_bridge_node active;
    assert(cui_bridge_dock_get_active(app, w.dock, &active) == CUI_BRIDGE_OK &&
           same(active, w.issues));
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
    assert(cui_bridge_node_create(app, toolbar, CUI_BRIDGE_TEXTAREA, "Multiline", &result) ==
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

static void expect_toolbar_text(workspace *w, cui_bridge_node node, uint32_t kind, uint32_t payload,
                                uint32_t reason, const char *expected) {
    cui_bridge_collection_notification_v1 record;
    uint32_t bytes, selected;
    char text[32];
    assert(cui_bridge_poll_collection_notification_v2(
               w->app, sizeof record,
               CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2 | CUI_BRIDGE_VALUE_TEXT_V1 |
                   CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
                   CUI_BRIDGE_VALUE_SELECTION_V1,
               &record, text, sizeof text, &bytes, NULL, 0, &selected, NULL) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 notice = record.notification;
    assert(same(notice.node, node) && notice.kind == kind && notice.payload_kind == payload);
    if (payload == CUI_BRIDGE_PAYLOAD_COMBOBOX)
        assert(notice.payload.combobox.reason == reason);
    if (payload == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT)
        assert(notice.payload.input_submit.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(bytes == strlen(expected) + 1 && strcmp(text, expected) == 0 && selected == 0);
}

static cui_bridge_node toolbar_option(cui_bridge_app *app, cui_bridge_node owner,
                                      const char *name) {
    cui_bridge_node option = add(app, owner, CUI_BRIDGE_ITEM, name);
    assert(cui_bridge_set_text(app, option, name) == CUI_BRIDGE_OK);
    return option;
}

static void expect_toolbar_command(workspace *w, cui_bridge_node owner, cui_bridge_node item,
                                   cui_bridge_kind kind, uint8_t source) {
    cui_bridge_notification_v1 notice;
    char text[1];
    uint32_t bytes;
    assert(cui_bridge_poll_value_notification_v1(w->app, sizeof notice,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                                                 sizeof text, &bytes) == CUI_BRIDGE_OK);
    assert(same(notice.node, owner) && notice.node_kind == (uint32_t)kind &&
           notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND);
    assert(same(notice.payload.menu_command.command, item) &&
           notice.payload.menu_command.source == source &&
           notice.payload.menu_command.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE && same(notice.legacy.selected, item));
    cui_bridge_collection_notification_v1 record;
    assert(poll(w, &record) == CUI_BRIDGE_EMPTY);
}

static void test_panel_toolbar_menus(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_set_visual_size(app, w.dock, 520, 320) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, CUI_BRIDGE_DOCK_ZOOM_BOTH_V1, 0) ==
           CUI_BRIDGE_OK);
    cui_bridge_node toolbar;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Report tools", &toolbar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, toolbar, 8) == CUI_BRIDGE_OK);
    cui_bridge_node menu = add(app, toolbar, CUI_BRIDGE_MENU, "View actions");
    assert(cui_bridge_set_text(app, menu, "View actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, menu, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, menu, 116, 0) == CUI_BRIDGE_OK);
    cui_bridge_node archived = toolbar_option(app, menu, "View archived");
    cui_bridge_node split = add(app, toolbar, CUI_BRIDGE_DROPDOWN_BUTTON, "Publish");
    assert(cui_bridge_set_text(app, split, "Publish") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, split, "Publish options") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, split, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, split, 124, 0) == CUI_BRIDGE_OK);
    cui_bridge_node draft = toolbar_option(app, split, "Save as draft");
    cui_bridge_node rejected = {77, 19};
    assert(cui_bridge_node_create(app, split, CUI_BRIDGE_BUTTON, "Invalid", &rejected) ==
               CUI_BRIDGE_INVALID_STATE &&
           rejected.slot == 77 && rejected.generation == 19);
    assert(cui_bridge_node_create(app, draft, CUI_BRIDGE_ITEM, "Invalid", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);

    const cui_id toolbar_id = bridge_node(app, toolbar)->id;
    const cui_id menu_id = bridge_node(app, menu)->id;
    const cui_id split_id = bridge_node(app, split)->id;
    const cui_id primary = bridge_dropdown_part_id(split_id, false);
    const cui_id trigger = bridge_dropdown_part_id(split_id, true);
    const cui_id draft_id = bridge_node(app, draft)->id;
    cui_overlay *menu_popup = &bridge_node(app, menu)->choice_popup.overlay;
    cui_overlay *split_popup = &bridge_node(app, split)->menu_state.overlay;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, menu_id).w == 116 && cui_bounds(app->ui, split_id).w == 124);
    const cui_rect strip = cui_bounds(app->ui, toolbar_id);
    const cui_rect a = cui_bounds(app->ui, primary), b = cui_bounds(app->ui, trigger);
    assert(a.w > 0 && b.w > 0 && fabsf(a.x + a.w - b.x) < .01f && b.x + b.w <= strip.x + strip.w);

    click(app, menu_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && menu_popup->open && !menu_popup->modal);
    assert(menu_popup->bounds.w == 116 && menu_popup->bounds.y >= strip.y + strip.h);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, archived)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !menu_popup->open);
    expect_toolbar_command(&w, menu, archived, CUI_BRIDGE_MENU,
                           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    assert(cui_focused(app->ui) == menu_id);

    click(app, menu_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && menu_popup->open);
    touch(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && split_popup->open &&
           !split_popup->modal);
    assert(!menu_popup->open);
    assert(split_popup->bounds.w == 124 && split_popup->bounds.y >= strip.y + strip.h &&
           split_popup->bounds.x == a.x);
    click(app, primary);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    expect_toolbar_event(&w, split, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);

    click(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && split_popup->open);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    cui_bridge_collection_notification_v1 record;
    assert(cui_focused(app->ui) == trigger && poll(&w, &record) == CUI_BRIDGE_EMPTY);

    click(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && split_popup->open);
    touch(app, draft_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    expect_toolbar_command(&w, split, draft, CUI_BRIDGE_DROPDOWN_BUTTON,
                           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);

    click(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && split_popup->open);
    assert(cui_queue_accessibility_action(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    assert(poll(&w, &record) == CUI_BRIDGE_OK && same(record.notification.node, w.dock) &&
           record.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_dock_activate(app, w.dock, w.draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    assert(poll(&w, &record) == CUI_BRIDGE_OK && same(record.notification.node, w.dock) &&
           record.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    click(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && split_popup->open);
    assert(cui_queue_accessibility_action(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_gap(app, toolbar, 700) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !split_popup->open);
    assert(!cui_accessibility_action_supported(app->ui, trigger, CUI_ACCESSIBILITY_ACTIVATE));
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, toolbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, draft, "gone") == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_panel_toolbar_editing(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_set_visual_size(app, w.dock, 560, 320) == CUI_BRIDGE_OK);
    cui_bridge_node toolbar;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Draft tools", &toolbar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, toolbar, 8) == CUI_BRIDGE_OK);
    cui_bridge_node input = add(app, toolbar, CUI_BRIDGE_INPUT, "Report title");
    const cui_bridge_input_layout_v1 layout = {.struct_size = sizeof layout,
                                               .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                               .width = 106,
                                               .design_size = CUI_BRIDGE_SIZE_SM};
    assert(cui_bridge_input_configure_layout_v1(app, input, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, input, 1) == CUI_BRIDGE_OK);
    cui_bridge_node row = add(app, toolbar, CUI_BRIDGE_ROW, "Report filters");
    assert(cui_bridge_set_gap(app, row, 8) == CUI_BRIDGE_OK);
    cui_bridge_node select = add(app, row, CUI_BRIDGE_SELECT, "State");
    assert(cui_bridge_set_design_size(app, select, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, select, 102, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, select, "State") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, select, "Any state") == CUI_BRIDGE_OK);
    cui_bridge_node ready = toolbar_option(app, select, "Ready");
    cui_bridge_node reviewed = toolbar_option(app, select, "Reviewed");
    cui_bridge_node combo = add(app, row, CUI_BRIDGE_COMBOBOX, "Find owner");
    assert(cui_bridge_set_design_size(app, combo, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, combo, 112, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, combo, "Find owner") == CUI_BRIDGE_OK);
    cui_bridge_node robin = toolbar_option(app, combo, "Robin");
    toolbar_option(app, combo, "Sam");
    cui_bridge_node rejected = {77, 19};
    assert(cui_bridge_node_create(app, ready, CUI_BRIDGE_LABEL, "Invalid", &rejected) ==
               CUI_BRIDGE_INVALID_STATE &&
           rejected.slot == 77 && rejected.generation == 19);
    const cui_id input_id = bridge_node(app, input)->id;
    const cui_id select_id = bridge_node(app, select)->id;
    const cui_id combo_id = bridge_node(app, combo)->id;
    cui_overlay *select_popup = &bridge_node(app, select)->choice_popup.overlay;
    cui_overlay *combo_popup = &bridge_node(app, combo)->choice_popup.overlay;
    cui_bridge_collection_notification_v1 record;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    click(app, input_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && cui_focused(app->ui) == input_id);
    assert(cui_bridge_queue_text(app, "Report") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, input, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_TEXT, 0, "Report");
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, input, CUI_BRIDGE_NOTIFY_SUBMIT, CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT, 0,
                        "Report");

    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    const cui_rect strip = cui_bounds(app->ui, bridge_node(app, toolbar)->id);
    assert(select_popup->bounds.y >= strip.y + strip.h);
    assert(select_popup->bounds.w == cui_bounds(app->ui, select_id).w);
    click(app, bridge_node(app, ready)->id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    expect_toolbar_text(&w, select, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_SELECTION, 0, "");
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, select, &selected) == CUI_BRIDGE_OK &&
           same(selected, ready));

    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    cui_bridge_text_defaults_v2 typography = {.struct_size = sizeof typography,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_COLOR,
                                              .color_rgba = 0x315466FF};
    assert(cui_bridge_set_text_defaults_v2(app, w.root, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, reviewed)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    typography.fields |= CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT;
    typography.line_height = 28;
    assert(cui_bridge_set_text_defaults_v2(app, w.root, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(cui_bridge_get_selected(app, select, &selected) == CUI_BRIDGE_OK &&
           same(selected, ready));
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_text_defaults_v2(app, w.root, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    click(app, combo_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && combo_popup->open);
    assert(cui_bridge_queue_text(app, "Rob") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, combo, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COMBOBOX,
                        CUI_BRIDGE_COMBOBOX_QUERY_V1, "Rob");
    click(app, bridge_node(app, robin)->id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !combo_popup->open);
    expect_toolbar_text(&w, combo, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COMBOBOX,
                        CUI_BRIDGE_COMBOBOX_SELECTION_V1, "Rob");

    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, reviewed)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_gap(app, toolbar, 700) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_core_previous_pointer_region(app->ui, select_id) &&
           poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_selected(app, select, &selected) == CUI_BRIDGE_OK &&
           same(selected, ready));
    assert(cui_bridge_set_gap(app, toolbar, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_core_previous_pointer_region(app->ui, select_id));

    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    click(app, bridge_node(app, reviewed)->id);
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(!cui_core_previous_pointer_region(app->ui, select_id));
    assert(poll(&w, &record) == CUI_BRIDGE_OK && same(record.notification.node, w.dock));
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_selected(app, select, &selected) == CUI_BRIDGE_OK &&
           same(selected, ready));
    assert(cui_bridge_dock_activate(app, w.dock, w.draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_OK && same(record.notification.node, w.dock));
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);

    click(app, combo_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && combo_popup->open);
    cui_text_input_state ime;
    assert(cui_get_text_input_config(app->ui, &ime) && ime.owner == combo_id);
    assert(cui_queue_text_input_event_v1(
        app->ui, ime.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = combo_id}));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bridge_node(app, combo)->choice_popup.query_behavior.composition->active);
    assert(cui_queue_text_input_event_v1(app->ui, ime.generation,
                                         (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                     .composition_target = combo_id,
                                                     .text_data = "old",
                                                     .text_length = 3}));
    assert(cui_bridge_dock_move_split(app, w.dock, w.draft, w.issues, 1, .5, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !combo_popup->open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_edit_get_text(bridge_node(app, combo)->edit).length == 3);
    assert(cui_focused(app->ui) != combo_id);

    const float old_y = cui_bounds(app->ui, select_id).y;
    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, reviewed)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    cui_dock *model = bridge_node(app, w.dock)->dock->model;
    assert(cui_dock_set_ratio(model, cui_dock_root(model), .6) == CUI_DOCK_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, select_id).y > old_y);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);

    click(app, select_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && select_popup->open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, reviewed)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, toolbar, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !select_popup->open);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_selected(app, select, &selected) == CUI_BRIDGE_OK &&
           same(selected, ready));
    assert(cui_bridge_node_remove(app, toolbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, input, "stale") == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static workspace mount_fill(cui_bridge_kind root_kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 640,
                                        .height = 480};
    workspace w = {.app = cui_bridge_create(&options, NULL)};
    assert(w.app);
    w.root = add(w.app, (cui_bridge_node){0}, root_kind, "Responsive workspace");
    w.dock = add(w.app, w.root, CUI_BRIDGE_DOCK, "Reports");
    w.draft = add(w.app, w.dock, CUI_BRIDGE_ITEM, "Draft");
    w.issues = add(w.app, w.dock, CUI_BRIDGE_ITEM, "Issues");
    assert(cui_bridge_set_gap(w.app, w.root, 12.8f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(w.app, w.dock, -1, -1) == CUI_BRIDGE_OK);
    return w;
}

static void expect_dock_extent(workspace *w, float width, float height) {
    cui_bridge_rect allocated;
    assert(cui_bridge_node_bounds(w->app, w->dock, &allocated) == CUI_BRIDGE_OK);
    assert(fabsf(allocated.width - width) < .01f && fabsf(allocated.height - height) < .01f);
    cui_rect actual = cui_bounds(w->app->ui, bridge_node(w->app, w->dock)->id);
    assert(actual.w == allocated.width && actual.h == allocated.height);
}

static cui_bridge_status poll_toolbar_calendar(cui_bridge_app *app,
                                               cui_bridge_notification_v1 *event) {
    uint32_t bytes;
    char text[32];
    return cui_bridge_poll_value_notification_v1(app, sizeof *event,
                                                 CUI_BRIDGE_VALUE_DATE_V1 |
                                                     CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 |
                                                     CUI_BRIDGE_VALUE_DATE_TIME_V1,
                                                 event, text, sizeof text, &bytes);
}

static void expect_calendar_edge(cui_bridge_app *app, cui_bridge_node picker, bool open,
                                 uint32_t reason, uint32_t source) {
    cui_bridge_notification_v1 event;
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK);
    assert(same(event.node, picker) && event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP);
    const cui_bridge_date_picker_popup_notice_v1 edge = event.payload.date_picker_popup;
    assert(edge.open == open && edge.reason == reason && edge.source == source &&
           edge.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
}

static void test_panel_toolbar_calendars(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_set_visual_size(app, w.dock, 560, 360) == CUI_BRIDGE_OK);
    cui_bridge_node toolbar;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Draft tools", &toolbar) ==
           CUI_BRIDGE_OK);
    cui_bridge_node outside = add(app, w.root, CUI_BRIDGE_BUTTON, "Other task");
    assert(cui_bridge_set_text(app, outside, "Other task") == CUI_BRIDGE_OK);
    cui_bridge_node date = add(app, toolbar, CUI_BRIDGE_DATE_PICKER, "Review date");
    cui_bridge_node time = add(app, toolbar, CUI_BRIDGE_DATE_TIME_PICKER, "Appointment");
    assert(cui_bridge_set_visual_size(app, date, 126, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, time, 172, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, date, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, time, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, date, (cui_bridge_date){2026, 12, 1}) == CUI_BRIDGE_OK);
    const cui_bridge_date_time_v1 appointment = {.date = {2026, 12, 1}, .time = {9, 30, 0}};
    assert(cui_bridge_date_time_picker_set_value_v1(app, time, &appointment) == CUI_BRIDGE_OK);
    const cui_bridge_date_picker_actions_config_v1 actions = {
        .struct_size = sizeof actions,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
        .cleanable = 1};
    assert(cui_bridge_date_picker_set_actions_v1(app, date, &actions, NULL) == CUI_BRIDGE_OK);
    const cui_bridge_date_picker_entry_config_v1 entry = {
        .struct_size = sizeof entry, .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
    assert(cui_bridge_date_picker_set_entry_v1(app, date, &entry) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_node_record *date_node = bridge_node(app, date);
    const cui_id date_id = date_node->id, time_id = bridge_node(app, time)->id;
    const cui_id clear = date_node->date_actions->clear_id;
    cui_overlay *date_popup = bridge_popup_overlay(date_node);
    const cui_rect strip = cui_bounds(app->ui, bridge_node(app, toolbar)->id);
    assert(cui_core_previous_pointer_region(app->ui, clear));
    touch(app, date_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && date_popup->open && !date_popup->modal);
    expect_calendar_edge(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(date_popup->bounds.y >= strip.y + strip.h - 4);
    assert(date_popup->bounds.y >= cui_bounds(app->ui, clear).y + cui_bounds(app->ui, clear).h);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    expect_calendar_edge(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(cui_focused(app->ui) == date_id);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && date_popup->open);
    const cui_id outside_id = bridge_node(app, outside)->id;
    click(app, outside_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    expect_calendar_edge(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    cui_bridge_notification_v1 event;
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK && same(event.node, outside) &&
           event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && cui_focused(app->ui) == outside_id);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && date_popup->open);
    const cui_id calendar = cui_date_picker_calendar_id(date_id);
    const cui_id next_day = cui_calendar_day_id(calendar, (cui_date){2026, 12, 2});
    assert(cui_queue_accessibility_action(app->ui, next_day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK && same(event.node, date) &&
           event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE && event.payload.date.day == 2);
    expect_calendar_edge(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && date_popup->open);
    const cui_id stale_day = cui_calendar_day_id(calendar, (cui_date){2026, 12, 3});
    assert(cui_queue_accessibility_action(app->ui, stale_day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    assert(!cui_accessibility_action_supported(app->ui, date_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK && same(event.node, w.dock));
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    assert(cui_bridge_dock_activate(app, w.dock, w.draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK && same(event.node, w.dock));
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_EMPTY);

    cui_bridge_node_record *time_node = bridge_node(app, time);
    cui_overlay *time_popup = bridge_popup_overlay(time_node);
    const cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(time_id), 0);
    assert(cui_bridge_set_open(app, time, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && time_popup->open && !time_popup->modal);
    assert(cui_queue_accessibility_action(app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && cui_focused(app->ui) == hour);
    assert(cui_bridge_queue_text(app, "1") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll_toolbar_calendar(app, &event) == CUI_BRIDGE_OK && same(event.node, time) &&
           event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_TIME &&
           event.payload.date_time.time.hour == 1);
    assert(time_node->date_time->state.time_field.digit_count == 1);

    /* The new split moves/resizes the toolbar before it can reduce the queued digit. */
    assert(cui_bridge_queue_text(app, "2") == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_move_split(app, w.dock, w.draft, w.issues, 1, .5, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !time_popup->open);
    assert(!time_node->date_time->state.time_field.digit_count && cui_focused(app->ui) != hour);
    cui_bridge_date_time_v1 value;
    assert(cui_bridge_date_time_picker_get_value_v1(app, time, &value) == CUI_BRIDGE_OK &&
           value.time.hour == 1);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, time, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && time_popup->open);
    assert(cui_bridge_set_disabled(app, time, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !time_popup->open);
    assert(!cui_accessibility_action_supported(app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_set_disabled(app, time, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && date_popup->open);
    assert(cui_bridge_set_gap(app, toolbar, 500) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !date_popup->open);
    assert(!cui_core_previous_pointer_region(app->ui, time_id));
    assert(cui_bridge_set_open(app, time, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && !time_popup->open);
    cui_bridge_date retained;
    assert(cui_bridge_get_date(app, date, &retained) == CUI_BRIDGE_OK && retained.day == 2);
    cui_bridge_destroy(app);
}

static void test_fixed_panel_menu(void) {
    workspace w = mount_fill(CUI_BRIDGE_ROW);
    cui_bridge_app *app = w.app;
    cui_id dock = bridge_node(app, w.dock)->id, draft = bridge_node(app, w.draft)->id;
    cui_id trigger = cui_dock_menu_id(dock, draft);
    cui_id zoom = cui_dock_zoom_id(dock, draft);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, trigger).w == 0 && cui_bounds(app->ui, zoom).w > 0);
    assert(cui_bridge_dock_set_panel_controls_v1(app, w.draft, CUI_BRIDGE_DOCK_ZOOM_NONE_V1,
                                                 CUI_BRIDGE_DOCK_PANEL_MENU_V1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, trigger).w > 0 && cui_bounds(app->ui, zoom).w == 0);
    open_panel_menu(&w, w.draft);
    assert(cui_bounds(app->ui, cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_CLOSE)).w == 0);
    cui_id split = cui_dock_menu_action_id(dock, draft, CUI_DOCK_MENU_SPLIT_HORIZONTAL);
    click(app, split);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, split).w == 0);
    cui_bridge_rect first, second;
    assert(cui_bridge_dock_panel_bounds(app, w.dock, w.draft, &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_panel_bounds(app, w.dock, w.issues, &second) == CUI_BRIDGE_OK);
    assert(first.x != second.x && cui_bounds(app->ui, trigger).w > 0);
    cui_bridge_destroy(app);
}

static void test_root_fill(void) {
    workspace w = mount_fill(CUI_BRIDGE_ROW);
    cui_bridge_app *app = w.app;
    cui_bridge_node sidebar = add(app, w.root, CUI_BRIDGE_SIDEBAR, "Navigation");
    add(app, sidebar, CUI_BRIDGE_ITEM, "Overview route");
    assert(cui_bridge_set_visual_size(app, sidebar, 192, 320) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, w.dock, -1, -2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 404, 448);
    cui_bridge_rect nav;
    assert(cui_bridge_node_bounds(app, sidebar, &nav) == CUI_BRIDGE_OK);
    assert(nav.x == 432 && nav.width == 192); /* The later sibling reserves space before paint. */
    assert(cui_bridge_dock_move_split(app, w.dock, w.issues, w.draft, 0, .5, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_activate(app, w.dock, w.issues) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 event;
    assert(poll(&w, &event) == CUI_BRIDGE_OK &&
           event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    assert(poll(&w, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect old_tab, right_tab;
    assert(cui_bridge_dock_panel_bounds(app, w.dock, w.issues, &old_tab) == CUI_BRIDGE_OK);
    app->width = 772;
    app->height = 510;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 536, 478);
    assert(cui_bridge_dock_panel_bounds(app, w.dock, w.issues, &right_tab) == CUI_BRIDGE_OK);
    assert(right_tab.x > old_tab.x + 50);
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 680, 478);
    assert(cui_bridge_node_bounds(app, sidebar, &nav) == CUI_BRIDGE_OK && nav.width == 48);

    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 24.5f,
        .padding_right = 28,
        .padding_top = 8,
        .padding_bottom = 12,
    };
    assert(cui_bridge_set_container_layout_v1(app, w.root, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 660, 490);
    assert(cui_bridge_node_bounds(app, sidebar, &nav) == CUI_BRIDGE_OK && nav.x == 696 &&
           nav.y == 8);
    assert(cui_bridge_set_container_layout_v1(app, w.root, NULL) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    app->width = 100;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, w.dock, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_dock_panel_bounds(app, w.dock, w.issues, &omitted) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(!cui_accessibility_action_supported(app->ui, bridge_node(app, w.dock)->id,
                                               CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_node selected;
    assert(cui_bridge_dock_get_active(app, w.dock, &selected) == CUI_BRIDGE_OK &&
           same(selected, w.issues));
    app->width = 640;
    assert(cui_bridge_set_visual_size(app, w.dock, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 404, 200);
    assert(cui_bridge_set_visual_size(app, w.dock, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 608, 478);
    assert(poll(&w, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_measured_fill(void) {
    workspace w = mount_fill(CUI_BRIDGE_COLUMN);
    cui_bridge_app *app = w.app;
    cui_bridge_node sidebar = add(app, w.root, CUI_BRIDGE_SIDEBAR, "Navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 192, 64) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 608, 372);

    cui_bridge_node message = add(app, w.root, CUI_BRIDGE_BUTTON, "Working status");
    assert(cui_bridge_set_text(app, message, "Working status") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect measured, status;
    assert(cui_bridge_node_bounds(app, w.dock, &measured) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, message, &status) == CUI_BRIDGE_OK);
    assert(fabsf(measured.height - (372 - status.height - 12)) < .01f);
    assert(cui_needs_redraw(app->ui));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 608, measured.height);
    assert(!cui_needs_redraw(app->ui));

    app->height = 520;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_needs_redraw(app->ui));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_dock_extent(&w, 608, measured.height + 40);
    assert(!cui_needs_redraw(app->ui));
    cui_bridge_collection_notification_v1 event;
    assert(poll(&w, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_title_typography(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    const cui_rect legacy = cui_bounds(app->ui, w.draft_tab);
    const cui_bridge_text_defaults_v2 scope = {.struct_size = sizeof scope,
                                               .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                               .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                         CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                               .font_size = 24,
                                               .line_height = 28};
    assert(cui_bridge_set_text_defaults_v2(app, w.root, &scope) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_rect styled = cui_bounds(app->ui, w.draft_tab);
    assert(styled.w > legacy.w && styled.h == legacy.h);

    assert(cui_bridge_node_remove(app, w.issues) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_rect single = cui_bounds(app->ui, w.draft_tab);
    assert(single.w == styled.w && single.h == styled.h);
    click(app, w.draft_close);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    request(&w, w.draft, CUI_BRIDGE_DOCK_CLOSE_ICON_V1, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
            0, CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    cui_bridge_destroy(app);
}

static void assert_editor_text(cui_edit *editor, const char *expected) {
    const cui_str text = cui_edit_get_text(editor);
    assert(text.length == strlen(expected) && !memcmp(text.data, expected, text.length));
}

static void test_panel_toolbar_compound_editors(void) {
    workspace w = mount(16);
    cui_bridge_app *app = w.app;
    assert(cui_bridge_set_visual_size(app, w.dock, 540, 310) == CUI_BRIDGE_OK);
    cui_bridge_node toolbar;
    assert(cui_bridge_dock_panel_toolbar_create_v1(app, w.draft, "Editor tools", &toolbar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, toolbar, 8) == CUI_BRIDGE_OK);
    cui_bridge_node query = add(app, toolbar, CUI_BRIDGE_INPUT_GROUP, "Filter issues");
    cui_bridge_node apply = toolbar_option(app, query, "Apply");
    assert(cui_bridge_set_step_status(app, apply, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, query, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, query, 150, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, query, 1) == CUI_BRIDGE_OK);
    cui_bridge_node number = add(app, toolbar, CUI_BRIDGE_NUMBER_INPUT, "Result limit");
    assert(cui_bridge_set_visual_size(app, number, 110, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, number, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_range(app, number, 1, 100, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 5) == CUI_BRIDGE_OK);
    const cui_id query_id = bridge_input_group_field_id(bridge_node(app, query)->id);
    const cui_id apply_id = bridge_node(app, apply)->id;
    const cui_id number_id = bridge_node(app, number)->id;
    const cui_id increment = cui_numeric_part_id(number_id, 2);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_rect field = cui_bounds(app->ui, query_id);
    const cui_rect addon = cui_bounds(app->ui, apply_id);
    assert(field.w > 0 && addon.w > 0 && field.x + field.w <= addon.x + 1);
    assert(fabsf((field.y + field.h / 2) - (addon.y + addon.h / 2)) < 2);
    assert(cui_core_previous_pointer_region(app->ui, increment));

    click(app, query_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && cui_focused(app->ui) == query_id);
    assert(cui_bridge_queue_text(app, "review") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, query, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_TEXT, 0, "review");
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, query, CUI_BRIDGE_NOTIFY_SUBMIT, CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT, 0,
                        "review");
    click(app, apply_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_toolbar_text(&w, apply, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE, 0, "");

    click(app, increment);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &notice, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && same(notice.node, number) &&
           notice.payload.scalar_value == 6);
    click(app, number_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && cui_focused(app->ui) == number_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "-") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_node_record *numeric = bridge_node(app, number);
    assert(numeric->value == 6);
    assert_editor_text(numeric->number_state.edit, "-");
    assert(cui_queue_accessibility_action(app->ui, increment, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_gap(app, toolbar, 700) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_core_previous_pointer_region(app->ui, increment) &&
           cui_focused(app->ui) != number_id);
    cui_bridge_collection_notification_v1 record;
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_gap(app, toolbar, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_core_previous_pointer_region(app->ui, increment));
    assert(numeric->value == 6);
    assert_editor_text(numeric->number_state.edit, "-");

    click(app, query_id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && cui_focused(app->ui) == query_id);
    cui_text_input_state ime;
    assert(cui_get_text_input_config(app->ui, &ime) && ime.owner == query_id);
    assert(cui_queue_text_input_event_v1(
        app->ui, ime.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = query_id}));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_queue_text_input_event_v1(app->ui, ime.generation,
                                         (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                     .composition_target = query_id,
                                                     .text_data = "stale",
                                                     .text_length = 5}));
    assert(cui_queue_accessibility_action(app->ui, apply_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_dock_move_split(app, w.dock, w.draft, w.issues, 1, .5, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll(&w, &record) == CUI_BRIDGE_EMPTY && cui_focused(app->ui) != query_id);
    assert_editor_text(bridge_node(app, query)->edit, "review");
    assert(cui_accessibility_action_supported(app->ui, apply_id, CUI_ACCESSIBILITY_ACTIVATE));

    assert(cui_bridge_set_visual_size(app, query, 420, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, w.dock, 180, 310) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_rect narrow_group = cui_bounds(app->ui, bridge_node(app, query)->id);
    assert(narrow_group.w > 0 && narrow_group.w <= 180);
    assert(!cui_core_previous_pointer_region(app->ui, increment));
    assert(cui_bridge_set_visual_size(app, w.dock, 540, 310) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, query, 150, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, toolbar, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(app->ui, apply_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(app->ui, increment, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_node_remove(app, query) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, toolbar, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, number, 420, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, w.dock, 180, 310) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_rect narrow_number = cui_bounds(app->ui, cui_numeric_part_id(number_id, 0));
    assert(narrow_number.w > 0 && narrow_number.w <= 180);
    assert(cui_bridge_node_remove(app, toolbar) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 9) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_input_set_submit_notifications_v1(app, query, 1) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

int main(void) {
    test_title_typography();
    test_close_requests();
    test_panel_controls();
    test_suppression_and_capacity();
    test_modal_blocks_requests();
    test_panel_toolbar();
    test_panel_toolbar_editing();
    test_panel_toolbar_compound_editors();
    test_panel_toolbar_menus();
    test_panel_toolbar_calendars();
    test_fixed_panel_menu();
    test_root_fill();
    test_measured_fill();
}
