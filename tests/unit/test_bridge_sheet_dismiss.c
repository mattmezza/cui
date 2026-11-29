/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, background, sheet, save;
    cui_id close_id;
} drawer;

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_COLUMN)
        assert(cui_bridge_set_text(app, node, key) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app, float dt) {
    assert(cui_bridge_step(app, dt) == CUI_BRIDGE_OK);
}

static drawer mount(uint32_t flags, uint32_t capacity, float motion) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 480,
                                        .max_events = capacity};
    drawer d = {.app = cui_bridge_create(&options, NULL)};
    assert(d.app);
    d.root = add(d.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    d.background = add(d.app, d.root, CUI_BRIDGE_BUTTON, "Refresh");
    d.sheet = add(d.app, d.root, CUI_BRIDGE_SHEET, "Preferences");
    cui_bridge_node footer;
    assert(cui_bridge_sheet_footer_create_v1(d.app, d.sheet, "actions", &footer) == CUI_BRIDGE_OK);
    d.save = add(d.app, footer, CUI_BRIDGE_BUTTON, "Save");
    const cui_bridge_sheet_config_v1 config = {.edge = CUI_BRIDGE_SHEET_RIGHT_V1,
                                               .flags = CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1 |
                                                        CUI_BRIDGE_SHEET_NO_RESIZE_V1 | flags,
                                               .thickness = 260,
                                               .animation_seconds = motion};
    assert(cui_bridge_sheet_configure_v1(d.app, d.sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_CLOSED) ==
           CUI_BRIDGE_INVALID_STATE);
    d.close_id = cui_surface_part_id(bridge_node(d.app, d.sheet)->surface_state.overlay.id, 1);
    step(d.app, 0);
    cui_focus(d.app->ui, bridge_node(d.app, d.background)->id);
    assert(cui_bridge_set_open(d.app, d.sheet, 1) == CUI_BRIDGE_OK);
    step(d.app, motion);
    return d;
}

static bool open(const drawer *d) {
    uint32_t value;
    assert(cui_bridge_get_open(d->app, d->sheet, &value) == CUI_BRIDGE_OK);
    return value != 0;
}

static void escape(const drawer *d, uint32_t repeat) {
    assert(cui_bridge_queue_key(d->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, repeat) ==
           CUI_BRIDGE_OK);
}

static void click(const drawer *d, cui_id id) {
    cui_rect r = cui_bounds(d->app->ui, id);
    assert(r.w > 0 && r.h > 0);
    float x = r.x + r.w * .5f, y = r.y + r.h * .5f;
    assert(cui_bridge_queue_pointer(d->app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(d->app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static cui_bridge_status poll(const drawer *d, cui_bridge_notification_v1 *out) {
    cui_bridge_collection_notification_v1 record;
    char text[1] = {'!'};
    uint32_t needed, selected;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        d->app, sizeof record, CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2, &record, text, sizeof text,
        &needed, NULL, 0, &selected, NULL);
    if (status == CUI_BRIDGE_OK) {
        assert(!text[0] && needed == 1 && selected == 0);
        *out = record.notification;
    }
    return status;
}

static uint64_t request(const drawer *d, uint32_t cause, uint32_t result, uint32_t source,
                        uint32_t index) {
    cui_bridge_notification_v1 n;
    assert(poll(d, &n) == CUI_BRIDGE_OK);
    assert(n.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           n.payload_kind == CUI_BRIDGE_PAYLOAD_SHEET_DISMISS);
    assert(n.node_kind == CUI_BRIDGE_SHEET && n.node.slot == d->sheet.slot &&
           n.node.generation == d->sheet.generation && n.legacy.type == CUI_BRIDGE_EVENT_REQUEST);
    const cui_bridge_sheet_dismiss_notice_v1 evidence = n.payload.sheet_dismiss;
    assert(evidence.cause == cause && evidence.result == result);
    assert(evidence.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(evidence.source == source && evidence.event_index == index);
    assert(n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && n.frame_sequence > 0);
    return n.frame_sequence;
}

static void empty(const drawer *d) {
    cui_bridge_notification_v1 n;
    assert(poll(d, &n) == CUI_BRIDGE_EMPTY);
}

static void modal(void) {
    drawer d = mount(0, 8, .25f);
    escape(&d, 1);
    escape(&d, 0);
    click(&d, bridge_node(d.app, d.background)->id);
    assert(cui_queue_accessibility_action(d.app->ui, d.close_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(d.app, 0);
    assert(open(&d));
    uint64_t frame = request(&d, CUI_BRIDGE_SHEET_DISMISS_ESCAPE_V1, CUI_BRIDGE_SURFACE_CANCELLED,
                             CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    assert(request(&d, CUI_BRIDGE_SHEET_DISMISS_OUTSIDE_PRESS_V1, CUI_BRIDGE_SURFACE_CANCELLED,
                   CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 2) == frame);
    assert(request(&d, CUI_BRIDGE_SHEET_DISMISS_CLOSE_V1, CUI_BRIDGE_SURFACE_CLOSED,
                   CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 4) == frame);
    empty(&d);
    click(&d, d.close_id);
    step(d.app, 0);
    request(&d, CUI_BRIDGE_SHEET_DISMISS_CLOSE_V1, CUI_BRIDGE_SURFACE_CLOSED,
            CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&d);
    assert(open(&d));
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, 42) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_CANCELLED) ==
           CUI_BRIDGE_OK);
    step(d.app, 0);
    assert(open(&d));
    empty(&d);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_ACCEPTED) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_open(d.app, d.sheet, 1) == CUI_BRIDGE_OK);
    step(d.app, .25f);
    empty(&d);

    click(&d, bridge_node(d.app, d.save)->id);
    step(d.app, 0);
    cui_bridge_notification_v1 n;
    assert(poll(&d, &n) == CUI_BRIDGE_OK && n.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           n.node.slot == d.save.slot && open(&d));
    empty(&d);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_CANCELLED) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_ACCEPTED) == CUI_BRIDGE_OK);
    step(d.app, 0);
    step(d.app, .125f);
    assert(open(&d));
    empty(&d);
    step(d.app, .125f);
    assert(!open(&d));
    assert(poll(&d, &n) == CUI_BRIDGE_OK && n.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           n.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE &&
           n.payload.surface_result == CUI_BRIDGE_SURFACE_ACCEPTED && n.frame_sequence > frame);
    empty(&d);
    cui_bridge_destroy(d.app);
}

static void inspector(void) {
    drawer d = mount(CUI_BRIDGE_SHEET_NONMODAL_V1, 4, 0);
    cui_bridge_notification_v1 n;
    click(&d, bridge_node(d.app, d.background)->id);
    step(d.app, 0);
    assert(poll(&d, &n) == CUI_BRIDGE_OK && n.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           n.node.slot == d.background.slot);
    empty(&d);
    assert(open(&d));
    click(&d, d.close_id);
    step(d.app, 0);
    assert(d.app->event_count == 1);
    cui_bridge_event_ex legacy;
    char text[1];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(d.app, &legacy, text, sizeof text, &needed) ==
           CUI_BRIDGE_EMPTY);
    assert(open(&d));
    click(&d, d.close_id);
    step(d.app, 0);
    assert(d.app->event_count == 1);
    assert(cui_bridge_node_remove(d.app, d.sheet) == CUI_BRIDGE_OK);
    empty(&d);
    assert(cui_bridge_sheet_close_v1(d.app, d.sheet, CUI_BRIDGE_SURFACE_CLOSED) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(d.app);
}

static void disabled_controls(void) {
    drawer d = mount(CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 | CUI_BRIDGE_SHEET_NO_ESCAPE_DISMISS_V1 |
                         CUI_BRIDGE_SHEET_NO_OUTSIDE_DISMISS_V1,
                     4, 0);
    assert(!cui_accessibility_action_supported(d.app->ui, d.close_id, CUI_ACCESSIBILITY_ACTIVATE));
    escape(&d, 0);
    click(&d, bridge_node(d.app, d.background)->id);
    step(d.app, 0);
    assert(open(&d));
    empty(&d);
    cui_bridge_destroy(d.app);
}

static void capacity(void) {
    drawer d = mount(0, 1, 0);
    escape(&d, 0);
    escape(&d, 0);
    assert(cui_bridge_step(d.app, 0) == CUI_BRIDGE_CAPACITY);
    assert(open(&d));
    cui_bridge_collection_notification_v1 sentinel = {.struct_size = 123};
    uint32_t needed = 0, selected = 0;
    assert(cui_bridge_poll_collection_notification_v2(
               d.app, sizeof sentinel, CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2, &sentinel, NULL, 0,
               &needed, NULL, 0, &selected, NULL) == CUI_BRIDGE_CAPACITY);
    assert(needed == 1 && sentinel.struct_size == 123);
    request(&d, CUI_BRIDGE_SHEET_DISMISS_ESCAPE_V1, CUI_BRIDGE_SURFACE_CANCELLED,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&d);
    assert(cui_bridge_set_open(d.app, d.sheet, 0) == CUI_BRIDGE_OK);
    step(d.app, 0);
    cui_bridge_notification_v1 n;
    assert(!open(&d) && poll(&d, &n) == CUI_BRIDGE_OK && n.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           n.payload.surface_result == CUI_BRIDGE_SURFACE_CLOSED);
    empty(&d);
    cui_bridge_destroy(d.app);
}

int main(void) {
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2);
    modal();
    inspector();
    disabled_controls();
    capacity();
}
