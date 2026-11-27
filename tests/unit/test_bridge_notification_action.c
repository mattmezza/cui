/* SPDX-License-Identifier: MIT */
#include <assert.h>

#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

static cui_bridge_app *create(uint32_t max_nodes) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 220,
                                  .height = 400,
                                  .max_nodes = max_nodes};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (text)
        assert(cui_bridge_set_text(app, node, text) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .4f) == CUI_BRIDGE_OK);
}

static cui_id id(cui_bridge_app *app, cui_bridge_node node) {
    return app->nodes[node.slot].id;
}

static cui_id part(cui_bridge_app *app, cui_bridge_node note, cui_notification_part kind) {
    return cui_notification_part_id(UINT64_C(0x4e4f544946594255),
                                    (cui_notification_id){1, id(app, note)}, kind);
}

static void tap(cui_bridge_app *app, cui_id target, cui_pointer_type type) {
    cui_rect b = cui_bounds(app->ui, target);
    assert(b.w > 0 && b.h > 0);
    cui_event e = {.type = CUI_EVENT_POINTER_DOWN,
                   .x = b.x + b.w / 2,
                   .y = b.y + b.h / 2,
                   .pointer_type = type,
                   .pointer_id = 1};
    assert(cui_queue_event(app->ui, e));
    e.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, e));
}

static bool open(cui_bridge_app *app, cui_bridge_node note) {
    uint32_t value;
    assert(cui_bridge_get_open(app, note, &value) == CUI_BRIDGE_OK);
    return value != 0;
}

static void expect_event_at(cui_bridge_app *app, cui_bridge_node node, cui_bridge_event_type type,
                            int line) {
    cui_bridge_event_ex event;
    char payload[1];
    uint32_t required;
    cui_bridge_status status =
        cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "line %d: expected bridge event %d for slot %u, status %d\n", line, type,
                node.slot, status);
    assert(status == CUI_BRIDGE_OK);
    assert(event.type == type && event.node.slot == node.slot &&
           event.node.generation == node.generation);
}

#define expect_event(app, node, type) expect_event_at(app, node, type, __LINE__)

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    char payload[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
}

static void ownership(void) {
    cui_bridge_app *app = create(3);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Updates");
    cui_bridge_node out = {99, 100};
    assert(cui_bridge_notification_action_create_v1(app, root, "wrong-parent", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_action_create_v1(app, note, "", &out) ==
           CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_node_create(app, note, CUI_BRIDGE_BUTTON, "ordinary", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(out.slot == 99 && out.generation == 100);
    char key[] = "review";
    assert(cui_bridge_notification_action_create_v1(app, note, key, &out) == CUI_BRIDGE_OK);
    key[0] = 'x';
    assert(strcmp(app->nodes[out.slot].key, "review") == 0);
    cui_bridge_node other = {99, 100};
    assert(cui_bridge_notification_action_create_v1(app, note, "duplicate", &other) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(app, out) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &other) == CUI_BRIDGE_OK);
    assert(other.slot == out.slot && other.generation != out.generation);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, other) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_notification_action_create_v1(app, note, "stale", &out) ==
           CUI_BRIDGE_STALE_HANDLE);
    note = add(app, root, CUI_BRIDGE_NOTIFICATION, "replacement", NULL);
    (void)add(app, root, CUI_BRIDGE_BUTTON, "fills-capacity", NULL);
    out = (cui_bridge_node){99, 100};
    assert(cui_bridge_notification_action_create_v1(app, note, "no-room", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(out.slot == 99 && out.generation == 100);
    cui_bridge_destroy(app);
}

static void render_and_dispatch(bool responsive) {
    cui_bridge_app *app = create(12);
    assert(cui_bridge_set_responsive_notifications_v1(app, responsive) == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Review workspace");
    assert(cui_bridge_set_detail_text(app, note, "Three tasks are ready for your review.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_bridge_node action;
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Open review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_variant(app, action, CUI_BRIDGE_BUTTON_OUTLINE) == CUI_BRIDGE_OK);
    step(app);
    step(app);

    cui_id action_id = id(app, action), close_id = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    cui_rect b = cui_bounds(app->ui, action_id);
    cui_rect close = cui_bounds(app->ui, close_id);
    cui_rect content = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CONTENT));
    assert(b.w > 0 && b.h > 0 && b.x >= content.x && b.x + b.w <= close.x &&
           b.y >= content.y + content.h && close.h > 0);
    tap(app, action_id, CUI_POINTER_MOUSE);
    tap(app, action_id, CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, action, CUI_BRIDGE_EVENT_CLICK);
    expect_event(app, action, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    assert(open(app, note));

    cui_focus(app->ui, action_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, action_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_event(app, action, CUI_BRIDGE_EVENT_CLICK);
    expect_event(app, action, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    assert(cui_queue_accessibility_action(app->ui, action_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, action, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, action, 0) == CUI_BRIDGE_OK);
    step(app);

    tap(app, action_id, CUI_POINTER_MOUSE);
    step(app);
    assert(cui_bridge_node_remove(app, action) == CUI_BRIDGE_OK);
    expect_empty(app); /* The queued click cannot reach a replacement generation. */
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Review tasks") == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, action_id).w == 0 && id(app, action) != action_id);
    tap(app, close_id, CUI_POINTER_MOUSE);
    step(app);
    assert(!open(app, note));
    tap(app, id(app, action), CUI_POINTER_MOUSE); /* During the exit the action is inert. */
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    tap(app, part(app, note, CUI_NOTIFICATION_PART_CONTENT), CUI_POINTER_MOUSE);
    step(app);
    assert(!open(app, note));
    expect_event(app, note, CUI_BRIDGE_EVENT_CLICK);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void auto_hide(void) {
    cui_bridge_app *app = create(8);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Saving finished");
    cui_bridge_node action;
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Review") == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_auto_hide_v1(app, action, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(app->notifications->count == 1 && app->notification_wake_seconds > app->now_seconds);
    cui_notification_entry *entry = &app->notifications->entries[0];
    assert(entry->phase == CUI_NOTIFICATION_PRESENT && entry->remaining == 5);

    assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(entry->remaining == 4);
    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 0) == CUI_BRIDGE_OK);
    assert(entry->remaining == 4);
    cui_focus(app->ui, id(app, action));
    assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(entry->remaining == 4); /* Focus can pause an explicit timer on an action card. */

    cui_rect card = entry->bounds;
    cui_focus(app->ui, 0);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                                .x = card.x + card.w / 2,
                                                .y = card.y + card.h / 2}));
    assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(entry->remaining == 4);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 0, .y = 0}));
    for (int i = 0; i < 3; ++i)
        assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(entry->remaining == 1 && open(app, note));
    assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(!open(app, note) && entry->phase == CUI_NOTIFICATION_ENDING);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    assert(app->notifications->count == 0);
    step(app);
    expect_empty(app);
    assert(app->notification_wake_seconds == 0);

    /* Reopen with the policy configured while the prior instance was visible. */
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    for (int i = 0; i < 7; ++i)
        assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    assert(entry->remaining == -1 && open(app, note));
    expect_empty(app);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 1) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static cui_bridge_node add_slot(cui_bridge_app *app, cui_bridge_node card, uint32_t role,
                                const char *key) {
    cui_bridge_node slot;
    assert(cui_bridge_notification_slot_create_v1(app, card, role, key, &slot) == CUI_BRIDGE_OK);
    return slot;
}

static void slot_ownership(void) {
    cui_bridge_app *app = create(6);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Publish");
    cui_bridge_node out = {99, 100};
    assert(cui_bridge_notification_slot_create_v1(app, root, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                  "wrong-parent",
                                                  &out) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_slot_create_v1(app, note, 99, "bad-role", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    char body_key[] = "status";
    cui_bridge_node body = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1, body_key);
    body_key[0] = 'x';
    assert(strcmp(app->nodes[body.slot].key, "status") == 0);
    cui_bridge_node row = add(app, body, CUI_BRIDGE_ROW, "row", NULL);
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_DIALOG, "nested", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_NOTIFICATION, "nested", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_slot_create_v1(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                  "duplicate", &out) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, note, CUI_BRIDGE_COLUMN, "ordinary", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(out.slot == 99 && out.generation == 100);
    cui_bridge_node legacy;
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &legacy) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_slot_create_v1(app, note, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1,
                                                  "conflict", &out) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(app, legacy) == CUI_BRIDGE_OK);
    cui_bridge_node actions = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    assert(actions.slot == legacy.slot && actions.generation != legacy.generation);
    assert(cui_bridge_notification_action_create_v1(app, note, "conflict", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node button = add(app, actions, CUI_BRIDGE_BUTTON, "publish", "Publish");
    assert(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "over-capacity", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(out.slot == 99 && out.generation == 100);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, button) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, row) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void render_slots(void) {
    cui_bridge_app *app = create(16);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Report ready");
    assert(cui_bridge_set_detail_text(app, note, "There are two recommendations.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_node actions = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    cui_bridge_node body = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    assert(cui_bridge_set_gap(app, actions, 5.f) == CUI_BRIDGE_OK);
    cui_bridge_node label = add(app, body, CUI_BRIDGE_LABEL, "status", "Visibility: private");
    cui_bridge_node check = add(app, body, CUI_BRIDGE_CHECKBOX, "pin", "Pin report");
    cui_bridge_node review = add(app, actions, CUI_BRIDGE_BUTTON, "review", "Review");
    cui_bridge_node share = add(app, actions, CUI_BRIDGE_BUTTON, "share", "Share");
    step(app);
    step(app);

    cui_id close_id = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    cui_rect close = cui_bounds(app->ui, close_id);
    cui_rect body_bounds = cui_bounds(app->ui, id(app, body));
    cui_rect label_bounds = cui_bounds(app->ui, id(app, label));
    cui_rect first = cui_bounds(app->ui, id(app, review));
    cui_rect second = cui_bounds(app->ui, id(app, share));
    assert(close.w > 0 && label_bounds.h > 0 && body_bounds.h > label_bounds.h);
    assert(first.h > 0 && second.h > 0 && first.y >= body_bounds.y + body_bounds.h);
    assert(second.y >= first.y + first.h + 4 && second.x + second.w <= close.x);

    tap(app, id(app, review), CUI_POINTER_MOUSE);
    tap(app, id(app, share), CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, review, CUI_BRIDGE_EVENT_CLICK);
    expect_event(app, share, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    assert(open(app, note));
    tap(app, id(app, check), CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, check, CUI_BRIDGE_EVENT_CHANGE);
    expect_empty(app);
    assert(open(app, note));

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 0, 0) == CUI_BRIDGE_OK);
    cui_focus(app->ui, id(app, share));
    cui_notification_entry *entry = bridge_notification_entry(app, id(app, note));
    assert(entry);
    double remaining = entry->remaining;
    step(app);
    assert(entry->remaining == remaining);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    expect_event(app, share, CUI_BRIDGE_EVENT_CLICK);
    assert(cui_queue_accessibility_action(app->ui, id(app, review), CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, actions, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, id(app, review), CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_event(app, review, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    tap(app, id(app, share), CUI_POINTER_MOUSE);
    step(app);
    cui_id stale_action = id(app, share);
    assert(cui_bridge_node_remove(app, actions) == CUI_BRIDGE_OK);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, share) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_notification_action_create_v1(app, note, "legacy", &review) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, review, "Review report") == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, id(app, body)).h > 0 && cui_bounds(app->ui, stale_action).h == 0);
    tap(app, close_id, CUI_POINTER_MOUSE);
    step(app);
    assert(!open(app, note));
    tap(app, id(app, review), CUI_POINTER_TOUCH);
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    tap(app, id(app, review), CUI_POINTER_MOUSE);
    step(app);
    expect_event(app, review, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    assert(open(app, note));
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, close_id).w == 0 && app->notifications->count == 0);
    assert(cui_bridge_node_remove(app, check) == CUI_BRIDGE_STALE_HANDLE);
    expect_empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    ownership();
    auto_hide();
    render_and_dispatch(false);
    render_and_dispatch(true);
    slot_ownership();
    render_slots();
    return 0;
}
