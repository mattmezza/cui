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
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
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

int main(void) {
    cui_bridge_status status;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 520,
                                  .height = 400,
                                  .max_nodes = 128};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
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
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_INPUT, "bad", &untouched) ==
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
