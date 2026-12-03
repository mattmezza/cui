/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#undef NDEBUG
#include <assert.h>

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    cui_bridge_status status = cui_bridge_step(app, .016f);
    if (status != CUI_BRIDGE_OK) {
        cui_diagnostic diagnostic;
        if (cui_first_diagnostic(app->ui, &diagnostic))
            fprintf(stderr, "Frame %llu, node %llu: %s: %s\n",
                    (unsigned long long)diagnostic.frame_sequence,
                    (unsigned long long)diagnostic.id, diagnostic.operation, diagnostic.message);
        fprintf(stderr, "Sidebar step: %s\n", cui_bridge_status_message(status));
    }
    assert(status == CUI_BRIDGE_OK);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect result;
    assert(cui_bridge_node_bounds(app, node, &result) == CUI_BRIDGE_OK);
    return result;
}

static void click(cui_bridge_app *app, cui_bridge_rect rect) {
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void touch(cui_bridge_app *app, cui_event_type type, float x, float y) {
    assert(cui_queue_event(
        app->ui,
        (cui_event){
            .type = type, .x = x, .y = y, .pointer_type = CUI_POINTER_TOUCH, .pointer_id = 17}));
}

static void key(cui_bridge_app *app, cui_bridge_key value) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, value, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, value, 0, 0) == CUI_BRIDGE_OK);
}

static void select_is(cui_bridge_app *app, cui_bridge_node sidebar, cui_bridge_node item) {
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, sidebar, &selected) == CUI_BRIDGE_OK);
    assert(selected.slot == item.slot && selected.generation == item.generation);
}

static cui_bridge_status poll(cui_bridge_app *app, cui_bridge_event_ex *event) {
    char text[80];
    uint32_t required;
    return cui_bridge_poll_event_ex(app, event, text, sizeof text, &required);
}

static void event_is(cui_bridge_app *app, cui_bridge_event_type type, cui_bridge_node node) {
    cui_bridge_event_ex event;
    assert(poll(app, &event) == CUI_BRIDGE_OK && event.type == type);
    assert(event.node.slot == node.slot && event.node.generation == node.generation);
}

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    assert(poll(app, &event) == CUI_BRIDGE_EMPTY);
}

static void assert_fixed(cui_bridge_rect before, cui_bridge_rect after) {
    assert(before.x == after.x && before.y == after.y && before.width == after.width &&
           before.height == after.height);
}

static cui_bridge_app *make_app(void) {
    cui_bridge_status status;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 520,
                                  .height = 400,
                                  .max_nodes = 128};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static void test_pinned_regions(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "workspace");
    assert(cui_bridge_set_visual_size(app, sidebar, 240, 250) == CUI_BRIDGE_OK);
    cui_bridge_node items[64];
    items[0] = add(app, sidebar, CUI_BRIDGE_ITEM, "Overview");
    assert(cui_bridge_set_text(app, items[0], "Overview") == CUI_BRIDGE_OK);
    cui_bridge_node_record *owner = bridge_node(app, sidebar);
    step(app);
    step(app);
    float unpinned_height = owner->sidebar_state.viewport.h;

    cui_bridge_node header, footer, untouched = {71, 36};
    assert(cui_bridge_sidebar_slot_create_v1(app, root, CUI_BRIDGE_SIDEBAR_HEADER_V1, "bad",
                                             &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, 0, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "footer",
                                             &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1,
                                             "duplicate", &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == 71 && untouched.generation == 36);
    step(app);
    assert(owner->sidebar_state.viewport.h == unpinned_height);

    cui_bridge_node heading = add(app, header, CUI_BRIDGE_BUTTON, "Workspace");
    cui_bridge_node row = add(app, footer, CUI_BRIDGE_ROW, "account-row");
    cui_bridge_node account = add(app, row, CUI_BRIDGE_BUTTON, "Account");
    assert(cui_bridge_set_text(app, heading, "Workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, account, "Account settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_TEXTAREA, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_BUTTON, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    for (size_t i = 1; i < sizeof items / sizeof *items; i++) {
        char name[32];
        snprintf(name, sizeof name, "Project %zu", i);
        items[i] = add(app, sidebar, CUI_BRIDGE_ITEM, name);
        assert(cui_bridge_set_text(app, items[i], name) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_node_create(app, sidebar, CUI_BRIDGE_ITEM, "Overflow", &untouched) ==
           CUI_BRIDGE_CAPACITY);
    step(app);
    step(app);
    cui_bridge_rect header_rect = bounds(app, heading), footer_rect = bounds(app, account);
    cui_rect viewport = owner->sidebar_state.viewport;
    assert(viewport.h > 0 && viewport.h < unpinned_height);
    assert(header_rect.y + header_rect.height <= viewport.y);
    assert(footer_rect.y >= viewport.y + viewport.h);
    cui_id header_id = bridge_node(app, heading)->id;
    cui_id account_id = bridge_node(app, account)->id;
    assert(cui_accessibility_action_supported(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));

    assert(cui_queue_accessibility_action(app->ui, header_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == header_id);
    key(app, CUI_BRIDGE_KEY_TAB);
    step(app);
    /* The existing body traversal starts at the keyboard-accessible scrollbar. */
    assert(cui_focused(app->ui) == cui_scrollbar_id(cui_sidebar_part_id(owner->id, 1), true));
    key(app, CUI_BRIDGE_KEY_TAB);
    step(app);
    assert(cui_focused(app->ui) == bridge_node(app, items[0])->id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, items[0]);
    expect_empty(app);
    select_is(app, sidebar, items[0]);

    assert(cui_bridge_queue_scroll(app, viewport.x + 20, viewport.y + 10, 0, -4) == CUI_BRIDGE_OK);
    step(app);
    float scroll = owner->sidebar_state.scroll.y;
    assert(scroll > 0);
    assert_fixed(header_rect, bounds(app, heading));
    assert_fixed(footer_rect, bounds(app, account));
    click(app, footer_rect);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);
    select_is(app, sidebar, items[0]);
    assert(scroll == owner->sidebar_state.scroll.y);

    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    assert(cui_queue_accessibility_action(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);
    select_is(app, sidebar, items[0]);
    assert(scroll == owner->sidebar_state.scroll.y);

    float account_x = footer_rect.x + footer_rect.width / 2;
    float account_y = footer_rect.y + footer_rect.height / 2;
    touch(app, CUI_EVENT_POINTER_DOWN, account_x, account_y);
    touch(app, CUI_EVENT_POINTER_UP, account_x, account_y);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);
    assert(scroll == owner->sidebar_state.scroll.y);

    touch(app, CUI_EVENT_POINTER_DOWN, viewport.x + 40, viewport.y + 80);
    touch(app, CUI_EVENT_POINTER_MOVE, viewport.x + 40, viewport.y + 20);
    touch(app, CUI_EVENT_POINTER_UP, viewport.x + 40, viewport.y + 20);
    step(app);
    assert(owner->sidebar_state.scroll.y > scroll);
    assert_fixed(footer_rect, bounds(app, account));
    select_is(app, sidebar, items[0]);
    expect_empty(app);

    assert(cui_queue_accessibility_action(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, footer, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(!cui_accessibility_action_supported(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, footer, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, footer_rect);
    step(app);
    expect_empty(app);
    assert(!cui_accessibility_action_supported(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_focused(app->ui) != account_id);
    assert(!cui_accessibility_action_supported(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);
    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert_fixed(footer_rect, bounds(app, account));
    assert(cui_queue_accessibility_action(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_node_bounds(app, account, &footer_rect) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, header) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, items[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "new",
                                             &header) == CUI_BRIDGE_OK);
    select_is(app, sidebar, (cui_bridge_node){0});
    step(app);
    assert(owner->sidebar_state.viewport.h == unpinned_height);
    cui_bridge_destroy(app);
}

static void expect_menu_command(cui_bridge_app *app, cui_bridge_node menu, cui_bridge_node item,
                                uint32_t source) {
    cui_bridge_notification_v1 notice;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.node_kind == (uint32_t)bridge_node(app, menu)->kind &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND && notice.frame_sequence > 0 &&
           notice.node.slot == menu.slot && notice.node.generation == menu.generation);
    assert(notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           notice.legacy.selected.slot == item.slot &&
           notice.legacy.selected.generation == item.generation);
    assert(notice.payload.menu_command.command.slot == item.slot &&
           notice.payload.menu_command.command.generation == item.generation &&
           notice.payload.menu_command.source == source &&
           notice.payload.menu_command.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    expect_empty(app);
}

static void test_pinned_menus(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "workspace");
    assert(cui_bridge_set_visual_size(app, sidebar, 232, 300) == CUI_BRIDGE_OK);
    cui_bridge_node route = add(app, sidebar, CUI_BRIDGE_ITEM, "Inbox");
    assert(cui_bridge_set_text(app, route, "Inbox") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, sidebar, route) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 16; i++) {
        char name[20];
        snprintf(name, sizeof name, "Project %u", i);
        cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, name);
        assert(cui_bridge_set_text(app, item, name) == CUI_BRIDGE_OK);
    }

    cui_bridge_node footer, compact_footer, header;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "footer",
                                             &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1,
                                             "compact-footer", &compact_footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    cui_bridge_node profile = add(app, footer, CUI_BRIDGE_ROW, "profile");
    cui_bridge_node account = add(app, profile, CUI_BRIDGE_MENU, "account");
    cui_bridge_node settings = add(app, account, CUI_BRIDGE_ITEM, "account-settings");
    cui_bridge_node signout = add(app, account, CUI_BRIDGE_ITEM, "account-signout");
    cui_bridge_node compact = add(app, compact_footer, CUI_BRIDGE_MENU, "compact-account");
    cui_bridge_node compact_settings = add(app, compact, CUI_BRIDGE_ITEM, "compact-settings");
    cui_bridge_node workspace = add(app, header, CUI_BRIDGE_MENU, "workspace-menu");
    cui_bridge_node switcher = add(app, workspace, CUI_BRIDGE_ITEM, "switch-workspace");
    assert(cui_bridge_set_text(app, account, "Alex Morgan") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, settings, "Account settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, signout, "Sign out") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, compact, "AM") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, compact, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, compact_settings, "Account settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, workspace, "Workspaces") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, switcher, "Switch workspace") == CUI_BRIDGE_OK);
    cui_bridge_node rejected = {0};
    assert(cui_bridge_node_create(app, settings, CUI_BRIDGE_BUTTON, "invalid", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, footer, CUI_BRIDGE_ITEM, "invalid", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == 0 && rejected.generation == 0);
    step(app);
    step(app);

    cui_overlay *overlay = &bridge_node(app, account)->choice_popup.overlay;
    cui_id account_id = bridge_node(app, account)->id;
    cui_id settings_id = bridge_node(app, settings)->id;
    cui_bridge_rect trigger = bounds(app, account);
    click(app, trigger);
    step(app);
    assert(overlay->open && overlay->bounds.y + overlay->bounds.h <= trigger.y);
    expect_empty(app);

    cui_sidebar_state *rail = &bridge_node(app, sidebar)->sidebar_state;
    cui_rect viewport = rail->viewport;
    assert(cui_bridge_queue_scroll(app, viewport.x + 20, viewport.y + 8, 0, -4) == CUI_BRIDGE_OK);
    step(app);
    float scroll = rail->scroll.y;
    assert(scroll > 0 && overlay->open);
    assert_fixed(trigger, bounds(app, account));
    expect_empty(app);
    assert(cui_bridge_set_visual_size(app, sidebar, 232, 330) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_bridge_rect resized_trigger = bounds(app, account);
    assert(resized_trigger.y == trigger.y + 30 && overlay->open);
    assert(fabsf(overlay->bounds.y + overlay->bounds.h + 4 - resized_trigger.y) < .01f);
    trigger = resized_trigger;
    key(app, CUI_BRIDGE_KEY_END);
    step(app);
    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    expect_menu_command(app, account, signout, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(!overlay->open && cui_focused(app->ui) == account_id && rail->scroll.y == scroll);
    select_is(app, sidebar, route);

    click(app, trigger);
    step(app);
    assert(overlay->open);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!overlay->open && cui_focused(app->ui) == account_id);
    expect_empty(app);

    click(app, trigger);
    step(app);
    assert(overlay->open &&
           cui_queue_accessibility_action(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_menu_command(app, account, settings, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    select_is(app, sidebar, route);

    click(app, trigger);
    step(app);
    assert(overlay->open &&
           cui_queue_accessibility_action(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, footer, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open &&
           !cui_accessibility_action_supported(app->ui, account_id, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, footer, 0) == CUI_BRIDGE_OK);
    step(app);

    click(app, trigger);
    step(app);
    assert(overlay->open &&
           cui_queue_accessibility_action(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && cui_focused(app->ui) != settings_id);
    assert(cui_bridge_node_bounds(app, account, &trigger) == CUI_BRIDGE_INVALID_STATE);
    expect_empty(app);
    select_is(app, account, settings);
    select_is(app, sidebar, route);

    cui_bridge_rect tap = bounds(app, compact);
    touch(app, CUI_EVENT_POINTER_DOWN, tap.x + tap.width / 2, tap.y + tap.height / 2);
    touch(app, CUI_EVENT_POINTER_UP, tap.x + tap.width / 2, tap.y + tap.height / 2);
    step(app);
    cui_overlay *compact_popup = &bridge_node(app, compact)->choice_popup.overlay;
    assert(compact_popup->open && compact_popup->bounds.y + compact_popup->bounds.h <= tap.y);
    tap = bounds(app, compact_settings);
    touch(app, CUI_EVENT_POINTER_DOWN, tap.x + tap.width / 2, tap.y + tap.height / 2);
    touch(app, CUI_EVENT_POINTER_UP, tap.x + tap.width / 2, tap.y + tap.height / 2);
    step(app);
    expect_menu_command(app, compact, compact_settings, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    select_is(app, sidebar, route);

    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open &&
           cui_bridge_node_bounds(app, settings, &tap) == CUI_BRIDGE_INVALID_STATE);
    expect_empty(app);

    cui_bridge_rect workspace_trigger = bounds(app, workspace);
    click(app, workspace_trigger);
    step(app);
    cui_overlay *workspace_popup = &bridge_node(app, workspace)->choice_popup.overlay;
    assert(workspace_popup->open &&
           workspace_popup->bounds.y >= workspace_trigger.y + workspace_trigger.height);
    click(app, bounds(app, switcher));
    step(app);
    expect_menu_command(app, workspace, switcher, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);

    click(app, bounds(app, account));
    step(app);
    assert(overlay->open);
    click(app, bounds(app, account));
    step(app);
    assert(!overlay->open && cui_focused(app->ui) == account_id);
    expect_empty(app);

    click(app, bounds(app, account));
    step(app);
    assert(overlay->open);
    click(app, bounds(app, workspace));
    step(app);
    assert(!overlay->open && workspace_popup->open);
    assert(cui_focused(app->ui) == bridge_node(app, switcher)->id);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!workspace_popup->open);
    expect_empty(app);

    click(app, bounds(app, account));
    step(app);
    assert(overlay->open &&
           cui_queue_accessibility_action(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_node_bounds(app, account, &trigger) == CUI_BRIDGE_STALE_HANDLE);
    assert(!cui_accessibility_action_supported(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);
    select_is(app, sidebar, route);
    cui_bridge_destroy(app);
}

static cui_bridge_rect split_part(cui_bridge_app *app, cui_bridge_node node, uint32_t menu) {
    cui_bridge_rect rect;
    assert(cui_bridge_dropdown_part_bounds(app, node, menu, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void test_pinned_split_action(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "workspace");
    assert(cui_bridge_set_visual_size(app, sidebar, 232, 300) == CUI_BRIDGE_OK);
    cui_bridge_node route = add(app, sidebar, CUI_BRIDGE_ITEM, "Track activity");
    assert(cui_bridge_set_selected(app, sidebar, route) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 16; ++i) {
        char project[24];
        snprintf(project, sizeof project, "Project %u", i);
        add(app, sidebar, CUI_BRIDGE_ITEM, project);
    }

    cui_bridge_node footer, compact;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "footer",
                                             &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1,
                                             "compact", &compact) == CUI_BRIDGE_OK);
    cui_bridge_node row = add(app, footer, CUI_BRIDGE_ROW, "profile");
    cui_bridge_node account = add(app, row, CUI_BRIDGE_DROPDOWN_BUTTON, "Account split");
    cui_bridge_node settings = add(app, account, CUI_BRIDGE_ITEM, "Settings");
    cui_bridge_node signout = add(app, account, CUI_BRIDGE_ITEM, "Sign out");
    assert(cui_bridge_set_text(app, account, "Alex Morgan") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, account, "Account actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, settings, "Settings") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, signout, "Sign out") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, account, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, account, 150, 1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, account, 150, 0) == CUI_BRIDGE_OK);
    cui_bridge_node invalid = {0};
    assert(cui_bridge_node_create(app, settings, CUI_BRIDGE_BUTTON, "invalid", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, compact, CUI_BRIDGE_DROPDOWN_BUTTON, "invalid", &invalid) ==
               CUI_BRIDGE_INVALID_STATE &&
           !invalid.slot && !invalid.generation);
    step(app);
    step(app);

    cui_bridge_node_record *split = bridge_node(app, account);
    cui_overlay *overlay = &split->menu_state.overlay;
    const cui_id trigger = bridge_popup_trigger(split);
    const cui_id primary = bridge_dropdown_part_id(split->id, false);
    cui_bridge_rect main = split_part(app, account, 0), menu = split_part(app, account, 1);
    assert(main.width + menu.width == 150);
    click(app, main);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);
    assert(!overlay->open && cui_focused(app->ui) == primary);

    touch(app, CUI_EVENT_POINTER_DOWN, menu.x + menu.width / 2, menu.y + menu.height / 2);
    touch(app, CUI_EVENT_POINTER_UP, menu.x + menu.width / 2, menu.y + menu.height / 2);
    step(app);
    assert(overlay->open && !overlay->modal && overlay->bounds.w == 150);
    assert(overlay->bounds.y + overlay->bounds.h <= menu.y);
    expect_empty(app);
    cui_sidebar_state *rail = &bridge_node(app, sidebar)->sidebar_state;
    assert(cui_bridge_queue_scroll(app, rail->viewport.x + 140, rail->viewport.y + 8, 0, -4) ==
           CUI_BRIDGE_OK);
    step(app);
    float scroll = rail->scroll.y;
    assert(scroll > 0 && overlay->open);
    assert_fixed(menu, split_part(app, account, 1));
    assert(cui_bridge_set_visual_size(app, sidebar, 232, 325) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(split_part(app, account, 1).y == menu.y + 25 && overlay->open);
    menu = split_part(app, account, 1);
    main = split_part(app, account, 0);
    assert(fabsf(overlay->bounds.y + overlay->bounds.h + 4 - menu.y) < .01f);

    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!overlay->open && cui_focused(app->ui) == trigger);
    expect_empty(app);
    click(app, menu);
    step(app);
    click(app, main);
    step(app);
    assert(!overlay->open && cui_focused(app->ui) == primary);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);

    click(app, menu);
    step(app);
    const cui_id settings_id = bridge_node(app, settings)->id;
    assert(cui_queue_accessibility_action(app->ui, settings_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_menu_command(app, account, settings, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    assert(!overlay->open && cui_focused(app->ui) == trigger);
    select_is(app, sidebar, route);
    select_is(app, account, settings);
    assert(rail->scroll.y == scroll);

    const cui_id signout_id = bridge_node(app, signout)->id;
    click(app, menu);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, signout_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, footer, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open &&
           !cui_accessibility_action_supported(app->ui, trigger, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, footer, 0) == CUI_BRIDGE_OK);
    step(app);
    click(app, menu);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, signout_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open &&
           !cui_accessibility_action_supported(app->ui, primary, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);
    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!overlay->open && split_part(app, account, 1).width > 0);
    select_is(app, sidebar, route);
    select_is(app, account, settings);

    cui_bridge_node header;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    cui_bridge_node switcher = add(app, header, CUI_BRIDGE_DROPDOWN_BUTTON, "Switch workspace");
    cui_bridge_node harbor = add(app, switcher, CUI_BRIDGE_ITEM, "Harbor");
    assert(cui_bridge_set_text(app, switcher, "Switch workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, harbor, "Harbor") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 180, 300) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_bridge_rect header_main = split_part(app, switcher, 0);
    cui_bridge_rect header_menu = split_part(app, switcher, 1);
    assert(header_main.width + header_menu.width == 155);
    click(app, header_menu);
    step(app);
    cui_overlay *header_popup = bridge_popup_overlay(bridge_node(app, switcher));
    assert(header_popup->open && header_popup->bounds.w == 155);
    assert(header_popup->bounds.y >= header_menu.y + header_menu.height);
    click(app, bounds(app, harbor));
    step(app);
    expect_menu_command(app, switcher, harbor, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(!header_popup->open &&
           cui_focused(app->ui) == bridge_popup_trigger(bridge_node(app, switcher)));
    select_is(app, sidebar, route);
    cui_bridge_destroy(app);
}

static cui_bridge_notification_v1 pinned_notice(cui_bridge_app *app, cui_bridge_node node,
                                                uint32_t kind, uint32_t payload,
                                                const char *expected) {
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    const uint32_t views = CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
                           CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, views, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.node.slot == node.slot && notice.node.generation == node.generation);
    assert(notice.kind == kind && notice.payload_kind == payload);
    assert(required == strlen(expected) + 1 && !strcmp(text, expected));
    expect_empty(app);
    return notice;
}

static void test_pinned_editors(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "workspace");
    assert(cui_bridge_set_visual_size(app, sidebar, 232, 300) == CUI_BRIDGE_OK);
    cui_bridge_node route = add(app, sidebar, CUI_BRIDGE_ITEM, "Inbox");
    assert(cui_bridge_set_text(app, route, "Inbox") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, sidebar, route) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 18; i++) {
        char key[24];
        snprintf(key, sizeof key, "Page %u", i);
        cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, key);
        assert(cui_bridge_set_text(app, item, key) == CUI_BRIDGE_OK);
    }
    cui_bridge_node header, footer, compact;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "footer",
                                             &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1,
                                             "compact", &compact) == CUI_BRIDGE_OK);
    cui_bridge_node input = add(app, header, CUI_BRIDGE_INPUT, "Search all pages");
    assert(cui_bridge_input_set_submit_notifications_v1(app, input, 1) == CUI_BRIDGE_OK);
    cui_bridge_node group = add(app, header, CUI_BRIDGE_COLUMN, "View controls");
    cui_bridge_node select = add(app, group, CUI_BRIDGE_SELECT, "View");
    assert(cui_bridge_set_text(app, select, "View") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, select, 165, 0) == CUI_BRIDGE_OK);
    cui_bridge_node unread = add(app, select, CUI_BRIDGE_ITEM, "Unread");
    assert(cui_bridge_set_text(app, unread, "Unread") == CUI_BRIDGE_OK);
    cui_bridge_node all = add(app, select, CUI_BRIDGE_ITEM, "All messages");
    assert(cui_bridge_set_text(app, all, "All messages") == CUI_BRIDGE_OK);
    cui_bridge_node combo = add(app, footer, CUI_BRIDGE_COMBOBOX, "Find workspace");
    assert(cui_bridge_set_detail_text(app, combo, "Find workspace") == CUI_BRIDGE_OK);
    cui_bridge_node harbor = add(app, combo, CUI_BRIDGE_ITEM, "Harbor");
    assert(cui_bridge_set_text(app, harbor, "Harbor") == CUI_BRIDGE_OK);
    cui_bridge_node ferry = add(app, combo, CUI_BRIDGE_ITEM, "Ferry");
    assert(cui_bridge_set_text(app, ferry, "Ferry") == CUI_BRIDGE_OK);
    cui_bridge_node untouched = {71, 36};
    assert(cui_bridge_node_create(app, compact, CUI_BRIDGE_COMBOBOX, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, unread, CUI_BRIDGE_BUTTON, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == 71 && untouched.generation == 36);
    step(app);
    step(app);

    const cui_id input_id = bridge_node(app, input)->id;
    const cui_id combo_id = bridge_node(app, combo)->id;
    cui_overlay *select_popup = &bridge_node(app, select)->choice_popup.overlay;
    cui_overlay *combo_popup = &bridge_node(app, combo)->choice_popup.overlay;
    assert(bounds(app, select).width == 165);
    assert(bounds(app, input).width == 207 && bounds(app, combo).width == 207);
    click(app, bounds(app, input));
    step(app);
    assert(cui_focused(app->ui) == input_id);
    assert(cui_bridge_queue_text(app, "report") == CUI_BRIDGE_OK);
    step(app);
    pinned_notice(app, input, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_TEXT, "report");
    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    cui_bridge_notification_v1 submitted = pinned_notice(app, input, CUI_BRIDGE_NOTIFY_SUBMIT,
                                                         CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT, "report");
    assert(submitted.payload.input_submit.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);

    click(app, bounds(app, select));
    step(app);
    assert(select_popup->open && select_popup->bounds.w == bounds(app, select).width &&
           select_popup->bounds.y > bounds(app, select).y);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, unread)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(!select_popup->open && cui_focused(app->ui) == bridge_node(app, select)->id);
    cui_bridge_notification_v1 selection =
        pinned_notice(app, select, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_SELECTION, "");
    assert(selection.legacy.selected.slot == unread.slot);

    click(app, bounds(app, combo));
    step(app);
    assert(combo_popup->open && combo_popup->bounds.w == bounds(app, combo).width &&
           combo_popup->bounds.y + combo_popup->bounds.h <= bounds(app, combo).y);
    const cui_bridge_rect pinned = bounds(app, combo);
    const cui_sidebar_state *rail = &bridge_node(app, sidebar)->sidebar_state;
    assert(cui_bridge_queue_scroll(app, rail->viewport.x + 20, rail->viewport.y + 16, 0, -4) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(rail->scroll.y > 0 && combo_popup->open);
    assert_fixed(pinned, bounds(app, combo));
    assert(cui_bridge_queue_text(app, "Ferry") == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_notification_v1 query =
        pinned_notice(app, combo, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COMBOBOX, "Ferry");
    assert(query.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_QUERY_V1);
    click(app, bounds(app, ferry));
    step(app);
    assert(!combo_popup->open);
    cui_bridge_notification_v1 chosen =
        pinned_notice(app, combo, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COMBOBOX, "Ferry");
    assert(chosen.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1 &&
           chosen.payload.combobox.selected.slot == ferry.slot);
    select_is(app, sidebar, route);

    click(app, bounds(app, select));
    step(app);
    assert(select_popup->open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, all)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, header, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!select_popup->open);
    expect_empty(app);
    select_is(app, select, unread);
    assert(cui_bridge_set_disabled(app, header, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 154, 300) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, select).width == 129 && bounds(app, input).width == 129);

    click(app, bounds(app, combo));
    step(app);
    assert(combo_popup->open);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!combo_popup->open && cui_focused(app->ui) == combo_id);
    expect_empty(app);

    click(app, bounds(app, combo));
    step(app);
    assert(combo_popup->open);
    cui_text_input_state ime;
    assert(cui_get_text_input_config(app->ui, &ime) && ime.owner == combo_id);
    assert(cui_queue_text_input_event_v1(
        app->ui, ime.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = combo_id}));
    step(app);
    assert(cui_queue_text_input_event_v1(app->ui, ime.generation,
                                         (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                     .composition_target = combo_id,
                                                     .text_data = "stale",
                                                     .text_length = 5}));
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect unused;
    assert(!combo_popup->open && cui_focused(app->ui) != combo_id);
    assert(cui_bridge_node_bounds(app, combo, &unused) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!combo_popup->open &&
           !cui_accessibility_action_supported(app->ui, bridge_node(app, ferry)->id,
                                               CUI_ACCESSIBILITY_ACTIVATE));
    char query_text[32];
    uint32_t bytes;
    assert(cui_bridge_get_text(app, combo, query_text, sizeof query_text, &bytes) == CUI_BRIDGE_OK);
    assert(!strcmp(query_text, "Ferry"));
    select_is(app, combo, ferry);
    select_is(app, sidebar, route);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_pinned_choice_in_dialog(bool composed) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node launch = add(app, root, CUI_BRIDGE_BUTTON, "Open workspace");
    assert(cui_bridge_set_text(app, launch, "Open workspace") == CUI_BRIDGE_OK);
    cui_bridge_node dialog = add(app, root, CUI_BRIDGE_DIALOG, "Workspace");
    cui_bridge_node body = dialog;
    if (composed) {
        const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
                                                    .width = 320};
        assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof config, &config) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_dialog_slot_create_v1(app, dialog, CUI_BRIDGE_DIALOG_BODY_V1,
                                                "Workspace body", &body) == CUI_BRIDGE_OK);
    }
    cui_bridge_node sidebar = add(app, body, CUI_BRIDGE_SIDEBAR, "Navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 190, 145) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 16; ++i) {
        char key[24];
        snprintf(key, sizeof key, "Workspace %u", i);
        cui_bridge_node route = add(app, sidebar, CUI_BRIDGE_ITEM, key);
        assert(cui_bridge_set_text(app, route, key) == CUI_BRIDGE_OK);
    }
    cui_bridge_node header;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    cui_bridge_node choice = add(app, header, CUI_BRIDGE_SELECT, "Workspace chooser");
    assert(cui_bridge_set_detail_text(app, choice, "Choose a workspace") == CUI_BRIDGE_OK);
    cui_bridge_node option = add(app, choice, CUI_BRIDGE_ITEM, "Harbor");
    assert(cui_bridge_set_text(app, option, "Harbor") == CUI_BRIDGE_OK);
    step(app);
    click(app, bounds(app, launch));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, launch);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, sidebar).height == 145);
    step(app);
    const cui_bridge_rect original = bounds(app, choice);
    const cui_sidebar_state *rail = &bridge_node(app, sidebar)->sidebar_state;
    assert(cui_bridge_queue_scroll(app, rail->viewport.x + 20, rail->viewport.y + 16, 0, -3) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(rail->scroll.y > 0);
    assert_fixed(original, bounds(app, choice));
    click(app, bounds(app, choice));
    step(app);
    cui_overlay *popup = &bridge_node(app, choice)->choice_popup.overlay;
    assert(popup->open);
    assert(cui_bridge_set_visual_size(app, sidebar, 176, 118) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect resized = bounds(app, sidebar), anchor = bounds(app, choice);
    assert(resized.width == 176 && resized.height == 118 && anchor.width < original.width);
    step(app);
    assert(popup->open && popup->bounds.w == anchor.width);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    uint32_t open;
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && open);
    assert(!popup->open && cui_focused(app->ui) == bridge_node(app, choice)->id);
    expect_empty(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && !open);
    assert(cui_focused(app->ui) == bridge_node(app, launch)->id);
    event_is(app, CUI_BRIDGE_EVENT_CLOSE, dialog);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void assert_item_label(cui_bridge_app *app, cui_id item, cui_id icon, const char *label) {
    size_t count, matches = 0;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; i++) {
        assert(nodes[i].id != icon);
        if (nodes[i].id == item) {
            assert(nodes[i].role == CUI_ROLE_TREEITEM);
            assert(nodes[i].name.length == strlen(label));
            assert(!memcmp(nodes[i].name.data, label, nodes[i].name.length));
            ++matches;
        }
    }
    assert(matches == 1);
}

static void test_compact_rail(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "navigation");
    cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, "projects");
    assert(cui_bridge_set_text(app, item, "Projects") == CUI_BRIDGE_OK);
    cui_bridge_node art = add(app, item, CUI_BRIDGE_ICON, "projects-icon");
    cui_bridge_node untouched = {71, 36};
    assert(cui_bridge_node_create(app, item, CUI_BRIDGE_ICON, "another-icon", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, item, CUI_BRIDGE_BUTTON, "unrelated", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == 71 && untouched.generation == 36);
    step(app); /* A new Icon can be configured in a later step. */
    assert(cui_bridge_set_text(app, art, "folder") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, art, 16, 16) == CUI_BRIDGE_OK);

    cui_bridge_node expanded, compact_header, compact_footer;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1,
                                             "profile-footer", &expanded) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1,
                                             "compact-header", &compact_header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1,
                                             "compact-footer", &compact_footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1,
                                             "duplicate", &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1 + 1,
                                             "invalid", &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_node profile = add(app, expanded, CUI_BRIDGE_BUTTON, "profile");
    assert(cui_bridge_set_text(app, profile, "Account settings") == CUI_BRIDGE_OK);
    cui_bridge_node monogram = add(app, compact_footer, CUI_BRIDGE_BUTTON, "monogram");
    assert(cui_bridge_set_text(app, monogram, "AM") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, monogram, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    cui_bridge_node logo = add(app, compact_header, CUI_BRIDGE_ICON, "logo");
    assert(cui_bridge_set_text(app, logo, "building-2") == CUI_BRIDGE_OK);

    cui_id profile_id = bridge_node(app, profile)->id, monogram_id = bridge_node(app, monogram)->id;
    cui_id item_id = bridge_node(app, item)->id, icon_id = bridge_node(app, art)->id;
    step(app);
    assert_item_label(app, item_id, icon_id, "Projects");
    assert(cui_accessibility_action_supported(app->ui, profile_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(app->ui, monogram_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, profile_id, CUI_ACCESSIBILITY_ACTIVATE));

    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    expect_empty(app);
    assert(!cui_accessibility_action_supported(app->ui, profile_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_accessibility_action_supported(app->ui, monogram_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert_item_label(app, item_id, icon_id, "Projects");
    const cui_rect body = bridge_node(app, sidebar)->sidebar_state.viewport;
    const cui_bridge_rect header = bounds(app, logo), footer = bounds(app, monogram);
    assert(header.y + header.height <= body.y);
    assert(footer.y >= body.y + body.h);
    const cui_bridge_rect row = bounds(app, item), icon = bounds(app, art);
    assert(icon.width == 16 && icon.height == 16);
    assert(icon.x >= row.x && icon.x + icon.width <= row.x + row.width);
    assert(icon.y >= row.y && icon.y + icon.height <= row.y + row.height);
    click(app, icon);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, item);
    expect_empty(app);
    select_is(app, sidebar, item);

    float x = icon.x + icon.width / 2, y = icon.y + icon.height / 2;
    touch(app, CUI_EVENT_POINTER_DOWN, x, y);
    touch(app, CUI_EVENT_POINTER_UP, x, y);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, item);
    expect_empty(app);

    assert(cui_queue_accessibility_action(app->ui, item_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == item_id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, item);
    expect_empty(app);

    static const char svg[] = "<svg width='16' height='16'><circle cx='8' cy='8' r='6'/></svg>";
    cui_bridge_icon_limits_v1 limits = {.struct_size = sizeof limits, .schema_version = 1};
    cui_bridge_icon_handle_v1 resource;
    assert(cui_bridge_icon_create_v1(app, &limits, &resource) == CUI_BRIDGE_OK);
    assert(cui_bridge_icon_set_source_v1(app, resource, CUI_BRIDGE_ICON_DATA_V1, svg,
                                         sizeof svg - 1) == CUI_BRIDGE_OK);
    cui_bridge_icon_options_v1 options = {.struct_size = sizeof options,
                                          .schema_version = 1,
                                          .flags =
                                              CUI_BRIDGE_ICON_WIDTH_V1 | CUI_BRIDGE_ICON_HEIGHT_V1,
                                          .width = 16,
                                          .height = 16};
    assert(cui_bridge_icon_configure_node_v1(app, art, resource, &options, "Projects icon", 13) ==
           CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, item_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, item);
    expect_empty(app);
    click(app, icon);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, item);
    expect_empty(app);
    assert_item_label(app, item_id, icon_id, "Projects");
    cui_bridge_icon_result_v1 result = {.struct_size = sizeof result, .schema_version = 1};
    assert(cui_bridge_icon_get_node_result_v1(app, art, &result) == CUI_BRIDGE_OK);
    assert(result.icon_error == CUI_ICON_OK);

    click(app, footer);
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, monogram);
    expect_empty(app);
    select_is(app, sidebar, item);
    assert(cui_bridge_set_disabled(app, compact_footer, 1) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, monogram_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, monogram_id, CUI_ACCESSIBILITY_ACTIVATE));
    expect_empty(app);

    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_accessibility_action_supported(app->ui, profile_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(app->ui, monogram_id, CUI_ACCESSIBILITY_ACTIVATE));
    select_is(app, sidebar, item);
    assert(cui_bridge_node_remove(app, art) == CUI_BRIDGE_OK);
    assert(cui_bridge_icon_destroy_v1(app, resource) == CUI_BRIDGE_OK);
    cui_bridge_rect removed;
    assert(cui_bridge_node_bounds(app, art, &removed) == CUI_BRIDGE_STALE_HANDLE);
    art = add(app, item, CUI_BRIDGE_ICON, "replacement-icon");
    step(app);
    assert_item_label(app, item_id, bridge_node(app, art)->id, "Projects");
    cui_bridge_destroy(app);
}

static const cui_semantic *semantic_for(cui_bridge_app *app, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; i++)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}

static cui_bridge_rect part_bounds(cui_bridge_app *app, cui_id id) {
    const cui_semantic *node = semantic_for(app, id);
    assert(node && node->bounds.w > 0 && node->bounds.h > 0);
    return (cui_bridge_rect){node->bounds.x, node->bounds.y, node->bounds.w, node->bounds.h};
}

static void disclosure(cui_bridge_app *app, cui_bridge_node sidebar, cui_bridge_node item,
                       bool previous, bool expanded, uint16_t source, uint32_t index) {
    cui_bridge_notification_v1 event;
    char text;
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_DISCLOSURE_V1,
                                                 &event, &text, 1, &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.node_kind == CUI_BRIDGE_ITEM &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE && required == 1 && !text);
    assert(event.node.slot == item.slot && event.node.generation == item.generation);
    assert(event.legacy.checked == expanded && !event.legacy.selected.slot);
    const cui_bridge_disclosure_notice_v1 notice = event.payload.disclosure;
    assert(notice.owner.slot == sidebar.slot && notice.owner.generation == sidebar.generation);
    assert(notice.previous == previous && notice.expanded == expanded);
    assert((notice.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1) && notice.source == source);
    assert((notice.flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1) && notice.event_index == index);
}

static void branch_open_is(cui_bridge_app *app, cui_bridge_node item, bool expected) {
    uint32_t open;
    assert(cui_bridge_get_open(app, item, &open) == CUI_BRIDGE_OK && open == expected);
}

static void test_hierarchy(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "navigation");
    cui_bridge_node branch = add(app, sidebar, CUI_BRIDGE_ITEM, "Work");
    assert(cui_bridge_set_open(app, branch, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    branch_open_is(app, branch, false);
    cui_bridge_node projects = add(app, branch, CUI_BRIDGE_ITEM, "Projects");
    cui_bridge_node released = add(app, projects, CUI_BRIDGE_ITEM, "Released");
    cui_bridge_node logo = add(app, branch, CUI_BRIDGE_ICON, "branch-icon");
    assert(cui_bridge_set_text(app, branch, "Work") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, logo, "folder") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, projects, "Projects") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, released, "Released") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, projects, 1) == CUI_BRIDGE_OK);
    cui_bridge_node other = add(app, root, CUI_BRIDGE_SIDEBAR, "other-navigation");
    cui_bridge_node foreign = add(app, other, CUI_BRIDGE_ITEM, "Foreign");
    assert(cui_bridge_set_text(app, foreign, "Other") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, sidebar, foreign) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_selected(app, sidebar, logo) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_selected(app, sidebar, released) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    expect_empty(app);
    select_is(app, sidebar, released);

    const cui_id branch_id = bridge_node(app, branch)->id;
    const cui_id caret = cui_sidebar_part_id(branch_id, 0);
    const cui_id projects_id = bridge_node(app, projects)->id;
    const cui_id released_id = bridge_node(app, released)->id;
    assert(!semantic_for(app, projects_id) && !semantic_for(app, released_id));
    const cui_bridge_rect toggle = part_bounds(app, caret);
    click(app, toggle);
    click(app, toggle);
    step(app);
    disclosure(app, sidebar, branch, false, true, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    disclosure(app, sidebar, branch, true, false, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    expect_empty(app);
    branch_open_is(app, branch, false);
    assert(!semantic_for(app, released_id));
    select_is(app, sidebar, released);

    assert(cui_queue_accessibility_action(app->ui, caret, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    disclosure(app, sidebar, branch, false, true, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    expect_empty(app);
    branch_open_is(app, branch, true);
    branch_open_is(app, projects, true);
    const cui_semantic *released_sem = semantic_for(app, released_id);
    assert(released_sem && released_sem->details.level == 3 && released_sem->details.selected);
    assert(cui_accessibility_action_supported(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, released_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == released_id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    cui_bridge_event_ex selected;
    assert(poll(app, &selected) == CUI_BRIDGE_OK && selected.node.slot == sidebar.slot &&
           selected.type == CUI_BRIDGE_EVENT_CHANGE && selected.selected.slot == released.slot &&
           selected.selected.generation == released.generation);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, released);
    expect_empty(app);

    click(app, bounds(app, branch));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, branch);
    branch_open_is(app, branch, true);
    select_is(app, sidebar, branch);
    expect_empty(app);
    assert(cui_queue_accessibility_action(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(poll(app, &selected) == CUI_BRIDGE_OK && selected.node.slot == sidebar.slot &&
           selected.type == CUI_BRIDGE_EVENT_CHANGE && selected.selected.slot == released.slot &&
           selected.selected.generation == released.generation);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, released);
    expect_empty(app);
    select_is(app, sidebar, released);
    branch_open_is(app, branch, true);
    assert(cui_focused(app->ui) == branch_id);
    step(app);
    expect_empty(app);

    assert(cui_bridge_set_disabled(app, branch, 1) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, caret, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_empty(app);
    assert(!cui_accessibility_action_supported(app->ui, caret, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(app->ui, released_id, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_accessibility_action_supported(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, branch, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, caret, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, sidebar, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(!semantic_for(app, caret) && !semantic_for(app, released_id));
    assert(!cui_accessibility_action_supported(app->ui, released_id, CUI_ACCESSIBILITY_ACTIVATE));
    branch_open_is(app, branch, true);
    select_is(app, sidebar, released);

    assert(cui_bridge_set_open(app, sidebar, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, released_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == released_id);
    assert(cui_bridge_set_open(app, projects, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!semantic_for(app, released_id));
    assert(cui_focused(app->ui) != released_id);
    expect_empty(app);
    select_is(app, sidebar, released);
    assert(cui_bridge_set_open(app, projects, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    click(app, bounds(app, released));
    step(app);
    assert(cui_bridge_node_remove(app, projects) == CUI_BRIDGE_OK);
    select_is(app, sidebar, (cui_bridge_node){0});
    assert(cui_bridge_set_selected(app, sidebar, released) == CUI_BRIDGE_STALE_HANDLE);
    /* The Sidebar Change is history. The removed Item's queued Click is stale. */
    assert(poll(app, &selected) == CUI_BRIDGE_OK && selected.node.slot == sidebar.slot &&
           selected.type == CUI_BRIDGE_EVENT_CHANGE && selected.selected.slot == released.slot &&
           selected.selected.generation == released.generation);
    step(app);
    assert(!semantic_for(app, caret));
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_hierarchy_capacity(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "navigation");
    cui_bridge_node broad = add(app, sidebar, CUI_BRIDGE_ITEM, "broad");
    cui_bridge_node icon = add(app, broad, CUI_BRIDGE_ICON, "optional-icon");
    assert(cui_bridge_set_text(app, icon, "folder") == CUI_BRIDGE_OK);
    for (size_t i = 0; i < 64; i++) {
        char key[24];
        snprintf(key, sizeof key, "child-%zu", i);
        (void)add(app, broad, CUI_BRIDGE_ITEM, key);
    }
    cui_bridge_node untouched = {70, 22};
    assert(cui_bridge_node_create(app, broad, CUI_BRIDGE_ITEM, "child-64", &untouched) ==
           CUI_BRIDGE_CAPACITY);
    cui_bridge_node deep = add(app, sidebar, CUI_BRIDGE_ITEM, "deep");
    for (size_t i = 1; i < BRIDGE_SIDEBAR_DEPTH_LIMIT; i++) {
        char key[24];
        snprintf(key, sizeof key, "deep-%zu", i);
        assert(cui_bridge_set_open(app, deep, 1) == CUI_BRIDGE_OK);
        deep = add(app, deep, CUI_BRIDGE_ITEM, key);
    }
    assert(cui_bridge_node_create(app, deep, CUI_BRIDGE_ITEM, "one-too-many", &untouched) ==
           CUI_BRIDGE_CAPACITY);
    assert(untouched.slot == 70 && untouched.generation == 22);
    assert(cui_bridge_set_visual_size(app, sidebar, 1100, 300) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_offscreen_branch_extent(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 240, 120) == CUI_BRIDGE_OK);
    for (size_t i = 0; i < 20; i++) {
        char name[24];
        snprintf(name, sizeof name, "Page %zu", i);
        cui_bridge_node page = add(app, sidebar, CUI_BRIDGE_ITEM, name);
        assert(cui_bridge_set_text(app, page, name) == CUI_BRIDGE_OK);
    }
    cui_bridge_node branch = add(app, sidebar, CUI_BRIDGE_ITEM, "Reports");
    (void)add(app, branch, CUI_BRIDGE_ITEM, "Weekly");
    (void)add(app, branch, CUI_BRIDGE_ITEM, "Annual");
    step(app);
    step(app);
    cui_bridge_node_record *owner = bridge_node(app, sidebar);
    cui_id branch_id = bridge_node(app, branch)->id;
    assert(!semantic_for(app, branch_id));
    const size_t branch_index = owner->sidebar_state.count - 1;
    const float closed = owner->sidebar_state.cache[branch_index].height;
    assert(cui_bridge_set_open(app, branch, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!semantic_for(app, branch_id));
    assert(owner->sidebar_state.cache[branch_index].height > closed);
    assert(owner->sidebar_state.scroll.y == 0);
    assert(cui_bridge_set_open(app, branch, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(owner->sidebar_state.cache[branch_index].height == closed);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_scoped_navigation_estimates(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 200, 170) == CUI_BRIDGE_OK);
    cui_bridge_node first = {0};
    for (size_t i = 0; i < 22; ++i) {
        char label[24];
        snprintf(label, sizeof label, "Project %zu", i);
        cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, label);
        assert(cui_bridge_set_text(app, item, label) == CUI_BRIDGE_OK);
        if (i == 0)
            first = item;
    }
    step(app);
    step(app);
    const cui_bridge_node_record *owner = bridge_node(app, sidebar);
    const cui_sidebar_cache *last = &owner->sidebar_state.cache[21];
    assert(last->height == 40 && !last->measured && bounds(app, first).height == 28);
    const cui_bridge_text_defaults_v2 typography = {.struct_size = sizeof typography,
                                                    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                                    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                              CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                                                              CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
                                                    .font_size = 24,
                                                    .line_height = 37,
                                                    .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD};
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    step(app);
    assert(last->height == 65 && !last->measured && bounds(app, first).height == 53);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    cui_focus(app->ui, bridge_node(app, first)->id);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(last->height == 40 && !last->measured && bounds(app, first).height == 28);
    event_is(app, CUI_BRIDGE_EVENT_CHANGE, sidebar);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, first);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_sidebar_fills_workspace_height(bool in_row) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node toolbar = add(app, root, CUI_BRIDGE_ROW, "toolbar");
    cui_bridge_node title = add(app, toolbar, CUI_BRIDGE_LABEL, "Projects");
    assert(cui_bridge_set_text(app, title, "Projects") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, toolbar, -1, 44) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 12) == CUI_BRIDGE_OK);
    cui_bridge_node workspace = in_row ? add(app, root, CUI_BRIDGE_ROW, "workspace") : root;
    cui_bridge_node sidebar = add(app, workspace, CUI_BRIDGE_SIDEBAR, "navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 200, -1) == CUI_BRIDGE_OK);
    if (in_row) {
        cui_bridge_node page = add(app, workspace, CUI_BRIDGE_COLUMN, "page");
        assert(cui_bridge_set_visual_size(app, workspace, -1, -1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, page, -1, -1) == CUI_BRIDGE_OK);
    }
    cui_bridge_node header, footer;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "header",
                                             &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1, "footer",
                                             &footer) == CUI_BRIDGE_OK);
    cui_bridge_node menu = add(app, header, CUI_BRIDGE_BUTTON, "Switch workspace");
    cui_bridge_node account = add(app, footer, CUI_BRIDGE_BUTTON, "Account");
    assert(cui_bridge_set_text(app, menu, "Switch workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, account, "Account") == CUI_BRIDGE_OK);
    cui_bridge_node first = {0};
    for (unsigned i = 0; i < 16; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Project %u", i + 1);
        cui_bridge_node item = add(app, sidebar, CUI_BRIDGE_ITEM, label);
        assert(cui_bridge_set_text(app, item, label) == CUI_BRIDGE_OK);
        if (i == 0)
            first = item;
    }
    assert(cui_bridge_set_selected(app, sidebar, first) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, sidebar).height == 312);
    step(app);
    const cui_bridge_node_record *owner = bridge_node(app, sidebar);
    const cui_sidebar_state *state = &owner->sidebar_state;
    const cui_id bar = cui_scrollbar_id(cui_sidebar_part_id(owner->id, 1), true);
    const cui_id account_id = bridge_node(app, account)->id;
    const cui_bridge_rect original_header = bounds(app, menu);
    const cui_bridge_rect original_footer = bounds(app, account);
    const float original_viewport_height = state->viewport.h;
    assert(original_viewport_height > 120);

    app->height -= 120;
    step(app);
    const cui_bridge_rect compact_footer = bounds(app, account);
    assert(bounds(app, sidebar).height == 192);
    assert_fixed(original_header, bounds(app, menu));
    assert(compact_footer.y == original_footer.y - 120);
    assert(state->viewport.h == original_viewport_height - 120);
    const cui_semantic *scrollbar = semantic_for(app, bar);
    assert(scrollbar && scrollbar->bounds.h == state->viewport.h &&
           scrollbar->details.maximum == cui_sidebar_content_height(state) - state->viewport.h);
    expect_empty(app);

    cui_focus(app->ui, bar);
    key(app, CUI_BRIDGE_KEY_END);
    step(app);
    step(app); /* Commit newly mounted rows' height measurements. */
    assert(state->scroll.y > 0);
    const float scroll = state->scroll.y;
    click(app, bounds(app, account));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    assert(state->scroll.y == fminf(scroll, cui_sidebar_content_height(state) - state->viewport.h));
    select_is(app, sidebar, first);

    const float x = compact_footer.x + compact_footer.width / 2;
    const float y = compact_footer.y + compact_footer.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pressed(app->ui, account_id));
    app->height = 88;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
    assert(!semantic_for(app, account_id) && !cui_pressed(app->ui, account_id));
    select_is(app, sidebar, first);
    expect_empty(app);

    app->height = 400;
    step(app);
    assert_fixed(original_footer, bounds(app, account));
    assert(state->viewport.h == original_viewport_height);
    assert(state->scroll.y < scroll);
    click(app, bounds(app, account));
    step(app);
    event_is(app, CUI_BRIDGE_EVENT_CLICK, account);
    expect_empty(app);

    const cui_rect track = cui_bounds(app->ui, bar);
    const cui_rect thumb = cui_scrollbar_thumb_ex(track, state->scroll.y, state->viewport.h,
                                                  cui_sidebar_content_height(state), true,
                                                  app->theme.scrollbar.min_thumb);
    const float bar_x = thumb.x + thumb.w / 2;
    const float bar_y = thumb.y + thumb.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, bar_x, bar_y) == CUI_BRIDGE_OK);
    step(app);
    assert(state->scroll.dragging_y && cui_pressed(app->ui, bar));
    app->height = 88;
    step(app);
    assert(!cui_pressed(app->ui, bar));
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, bar_x, bar_y) == CUI_BRIDGE_OK);
    app->height = 400;
    step(app);
    assert(!state->scroll.dragging_y);
    expect_empty(app);

    /* A natural-height toolbar uses the ordinary layout measurement. */
    assert(cui_bridge_set_visual_size(app, toolbar, -1, 0) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(bounds(app, sidebar).height == app->height - 44 - bounds(app, toolbar).height);
    assert(bounds(app, account).y > state->viewport.y + state->viewport.h - 1);
    expect_empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    test_pinned_regions();
    test_pinned_menus();
    test_pinned_split_action();
    test_pinned_editors();
    test_pinned_choice_in_dialog(false);
    test_pinned_choice_in_dialog(true);
    test_compact_rail();
    test_hierarchy();
    test_hierarchy_capacity();
    test_offscreen_branch_extent();
    test_scoped_navigation_estimates();
    test_sidebar_fills_workspace_height(false);
    test_sidebar_fills_workspace_height(true);
}
