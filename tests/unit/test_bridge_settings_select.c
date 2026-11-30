/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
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

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void click(cui_bridge_app *app, cui_bridge_rect r) {
    assert(r.width > 0 && r.height > 0);
    float x = r.x + r.width * .5f, y = r.y + r.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static void key(cui_bridge_app *app, cui_bridge_key code) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, code, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, code, 0, 0) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void expect_current(cui_bridge_app *app, cui_bridge_node field, cui_bridge_node expected) {
    cui_bridge_node actual;
    assert(cui_bridge_get_selected(app, field, &actual) == CUI_BRIDGE_OK && same(actual, expected));
}

static void show(cui_bridge_app *app, cui_bridge_node settings, cui_bridge_node field) {
    cui_bridge_rect trigger;
    assert(cui_bridge_settings_field_bounds(app, settings, field, &trigger) == CUI_BRIDGE_OK);
    click(app, trigger);
    assert(bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
}

static void event(cui_bridge_app *app, cui_bridge_node field, cui_bridge_node selection,
                  bool has_frame) {
    char text[1];
    uint32_t required;
    cui_bridge_notification_v1 n;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof n, CUI_BRIDGE_VALUE_SELECTION_V1, &n,
                                                 text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
           n.legacy.type == CUI_BRIDGE_EVENT_CHANGE && n.node_kind == CUI_BRIDGE_SELECT);
    assert(same(n.node, field) && same(n.legacy.node, field));
    assert(same(n.payload.selected, selection) && same(n.legacy.selected, selection));
    assert(!n.text_length && !text[0] && required == 1);
    assert((n.frame_sequence != 0) == has_frame &&
           n.flags == (has_frame ? CUI_BRIDGE_NOTIFY_HAS_FRAME : 0));
}

static void empty(cui_bridge_app *app) {
    cui_bridge_event_ex e;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &e, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static void owner_page_change(cui_bridge_app *app, cui_bridge_node settings, cui_bridge_node page) {
    cui_bridge_event_ex e;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &e, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(e.type == CUI_BRIDGE_EVENT_CHANGE && same(e.node, settings) && same(e.selected, page));
}

static void run(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 800,
                                       .height = 640,
                                       .max_nodes = 128,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node region = add(app, root, CUI_BRIDGE_COLLAPSIBLE, "Preferences panel");
    cui_bridge_node settings = add(app, region, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node appearance = add(app, settings, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node interface = add(app, appearance, CUI_BRIDGE_ITEM, "Interface");
    cui_bridge_node scheme = add(app, interface, CUI_BRIDGE_SELECT, "Color scheme");
    cui_bridge_node light = add(app, scheme, CUI_BRIDGE_ITEM, "Light");
    cui_bridge_node dark = add(app, scheme, CUI_BRIDGE_ITEM, "Dark");
    cui_bridge_node high_contrast = add(app, scheme, CUI_BRIDGE_ITEM, "High contrast");
    cui_bridge_node other = add(app, settings, CUI_BRIDGE_ITEM, "Advanced");
    cui_bridge_node advanced = add(app, other, CUI_BRIDGE_ITEM, "Advanced options");
    (void)add(app, advanced, CUI_BRIDGE_CHECKBOX, "Logs");
    assert(cui_bridge_set_visual_size(app, settings, 752, 520) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, region, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, scheme, light) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, high_contrast, 1) == CUI_BRIDGE_OK);
    cui_bridge_node invalid;
    assert(cui_bridge_node_create(app, light, CUI_BRIDGE_LABEL, "Unexpected", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    for (unsigned i = 3; i < 64; i++) {
        char label[25];
        snprintf(label, sizeof label, "Temporary scheme %u", i);
        (void)add(app, scheme, CUI_BRIDGE_ITEM, label);
    }
    assert(cui_bridge_node_create(app, scheme, CUI_BRIDGE_ITEM, "Too many", &invalid) ==
           CUI_BRIDGE_CAPACITY);
    while (bridge_node(app, scheme)->last_child != high_contrast.slot) {
        uint32_t slot = bridge_node(app, scheme)->last_child;
        cui_bridge_node extra = {slot, app->nodes[slot].generation};
        assert(cui_bridge_node_remove(app, extra) == CUI_BRIDGE_OK);
    }
    step(app);
    step(app);
    empty(app);
    expect_current(app, scheme, light);
    assert(cui_bridge_node_remove(app, light) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_text(app, light, "Late rename") == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, scheme, CUI_BRIDGE_ITEM, "Late item", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    show(app, settings, scheme);
    cui_id id = bridge_node(app, high_contrast)->id;
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    click(app, bounds(app, high_contrast));
    expect_current(app, scheme, light);
    empty(app);
    click(app, bounds(app, dark));
    expect_current(app, scheme, dark);

    /* An owner write must leave the already copied user record untouched. */
    assert(cui_bridge_set_selected(app, scheme, light) == CUI_BRIDGE_OK);
    event(app, scheme, dark, true);
    empty(app);
    expect_current(app, scheme, light);
    step(app);
    show(app, settings, scheme);
    key(app, CUI_BRIDGE_KEY_HOME);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(app, CUI_BRIDGE_KEY_ENTER);
    event(app, scheme, dark, true);
    expect_current(app, scheme, dark);
    assert(cui_bridge_settings_reset_page(app, settings, appearance) == CUI_BRIDGE_OK);
    event(app, scheme, light, false);
    expect_current(app, scheme, light);
    empty(app);

    show(app, settings, scheme);
    assert(cui_bridge_settings_set_page(app, settings, other) == CUI_BRIDGE_OK);
    step(app);
    owner_page_change(app, settings, other);
    empty(app);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_settings_set_page(app, settings, appearance) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, appearance);
    step(app);
    show(app, settings, scheme);
    assert(cui_bridge_settings_set_query(app, settings, "Logs") == CUI_BRIDGE_OK);
    step(app);
    owner_page_change(app, settings, other);
    empty(app);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_set_page(app, settings, appearance) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, appearance);
    step(app);
    show(app, settings, scheme);
    assert(cui_bridge_set_open(app, region, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_set_open(app, region, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    empty(app);

    assert(cui_bridge_set_selected(app, scheme, (cui_bridge_node){0}) == CUI_BRIDGE_OK);
    expect_current(app, scheme, (cui_bridge_node){0});
    assert(cui_bridge_settings_reset_page(app, settings, appearance) == CUI_BRIDGE_OK);
    expect_current(app, scheme, light);
    assert(cui_bridge_node_remove(app, settings) == CUI_BRIDGE_OK);
    empty(app);
    assert(cui_bridge_get_selected(app, scheme, &invalid) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void grow_settings(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 840,
                                       .height = 600,
                                       .max_nodes = 32,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Interface");
    cui_bridge_node select = add(app, group, CUI_BRIDGE_SELECT, "Color scheme");
    cui_bridge_node light = add(app, select, CUI_BRIDGE_ITEM, "Light");
    cui_bridge_node dark = add(app, select, CUI_BRIDGE_ITEM, "Dark");
    assert(cui_bridge_set_selected(app, select, light) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, -2, 500) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, settings, -1, 500) == CUI_BRIDGE_OK);
    cui_id id = bridge_node(app, settings)->id;
    cui_id navigation = cui_settings_part_id(id, 0, 0, 0, 40);
    const float widths[] = {840, 356, 840};
    cui_bridge_node expected = light;
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        app->width = widths[i]; /* Host viewport input, without opening a window. */
        step(app);
        step(app);
        float width = widths[i] - 32;
        assert(bounds(app, settings).width == width);
        cui_rect nav = cui_bounds(app->ui, navigation);
        assert((nav.w == width) == (i == 1));
        expect_current(app, select, expected);
        empty(app);
        if (i == 1) {
            show(app, settings, select);
            click(app, bounds(app, dark));
            expect_current(app, select, dark);
            event(app, select, dark, true);
            empty(app);
            expected = dark;
        }
    }
    cui_bridge_destroy(app);
}

int main(void) {
    run();
    grow_settings();
}
