/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include "cui/cui_software.h"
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

static cui_bridge_app *create_with_queue(uint32_t max_nodes, uint32_t max_events) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 220,
                                  .height = 400,
                                  .max_nodes = max_nodes,
                                  .max_events = max_events};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_app *create(uint32_t max_nodes) {
    return create_with_queue(max_nodes, 0);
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

static const cui_draw_command *notification_copy(const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == length &&
            memcmp(cmd->text.data, text, length) == 0)
            return cmd;
    }
    assert(!"missing notification text");
    return NULL;
}

static void notification_scoped_type(bool responsive) {
    cui_bridge_app *app = create(10);
    assert(cui_bridge_set_responsive_notifications_v1(app, responsive) == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node section = add(app, root, CUI_BRIDGE_COLUMN, "section", NULL);
    cui_bridge_node card = add(app, section, CUI_BRIDGE_NOTIFICATION, "report", "Report");
    cui_bridge_node peer = add(app, root, CUI_BRIDGE_NOTIFICATION, "other", "Other");
    assert(cui_bridge_set_detail_text(app, card, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v1(app, root, 18, 0x223344bb, 1) == CUI_BRIDGE_OK);
    cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY |
                                                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
                                        .family = 2,
                                        .weight = CUI_BRIDGE_FONT_WEIGHT_LIGHT};
    assert(cui_bridge_set_text_defaults_v2(app, section, &type) == CUI_BRIDGE_OK);
    type.fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT;
    type.font_size = 25;
    type.weight = CUI_BRIDGE_FONT_WEIGHT_NORMAL;
    assert(cui_bridge_set_text_defaults_v2(app, card, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, peer, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = true;
    step(app);
    step(app);
    const cui_draw_command *title = notification_copy("Report");
    const cui_draw_command *body = notification_copy("Draft");
    const cui_draw_command *other = notification_copy("Other");
    assert(title->font_size == 25 && body->font_size == 25 && other->font_size == 18);
    assert(title->text_style.family == 2 && body->text_style.family == 2 &&
           other->text_style.family == 0);
    assert(title->text_style.weight == CUI_TEXT_WEIGHT_NORMAL &&
           other->text_style.weight ==
               (responsive ? CUI_TEXT_WEIGHT_SEMIBOLD : CUI_TEXT_WEIGHT_NORMAL));
    assert(title->color.r == 0x22 && title->color.a == 0xbb);
    assert(cui_bridge_set_text_defaults_v2(app, card, NULL) == CUI_BRIDGE_OK);
    step(app);
    title = notification_copy("Report");
    assert(title->font_size == 18 && title->text_style.weight == CUI_TEXT_WEIGHT_LIGHT);
    if (responsive) {
        cui_bridge_node slot;
        assert(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                      "body", &slot) == CUI_BRIDGE_OK);
        (void)add(app, slot, CUI_BRIDGE_LABEL, "summary", "Slot label");
        type.fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE;
        type.font_size = 16;
        assert(cui_bridge_set_text_defaults_v2(app, slot, &type) == CUI_BRIDGE_OK);
        step(app);
        const cui_draw_command *label = notification_copy("Slot label");
        assert(label->font_size == 16 && label->text_style.family == 2 &&
               label->text_style.weight == CUI_TEXT_WEIGHT_LIGHT && label->color.r == 0x22);
        assert(notification_copy("Report")->font_size == 18);
    }
    expect_empty(app);
    cui_bridge_destroy(app);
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
    assert(app->notifications->count == 1 && app->presentation_wake_seconds > app->now_seconds);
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
    assert(app->presentation_wake_seconds == 0);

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

static void notification_text_view(uint32_t role) {
    const char document[] =
        "**Release notes**\n\n- Resolve the export name before publishing the "
        "workspace report.\n- Send the PDF to the review team when the report is approved.";
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "release", "Report ready");
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_TEXT_VIEW));
    cui_bridge_node slot = add_slot(app, card, role, "notes");
    cui_bridge_node column = add(app, slot, CUI_BRIDGE_COLUMN, "document-column", NULL);
    assert(cui_bridge_set_visual_size(app, column, 120, 0) == CUI_BRIDGE_OK);
    cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                            .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                            .padding_left = 8,
                                            .padding_right = 9};
    assert(cui_bridge_set_container_layout_v1(app, column, &inset) == CUI_BRIDGE_OK);
    const cui_bridge_node view = add(app, column, CUI_BRIDGE_TEXT_VIEW, "checklist", document);
    assert(cui_bridge_set_visual_size(app, view, 600, 68) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    expect_empty(app);

    const cui_id view_id = id(app, view);
    cui_text_view_state *state = &app->nodes[view.slot].text_view->state;
    cui_rect viewport = cui_bounds(app->ui, view_id);
    cui_rect column_bounds = cui_bounds(app->ui, id(app, column));
    assert(viewport.x == column_bounds.x + 8);
    assert(viewport.w == 103 && viewport.h == 68 && state->height > 68);
    assert(state->workspace.glyphs[0].flags & CUI_TEXT_VIEW_BOLD);
    cui_rect close = cui_bounds(app->ui, part(app, card, CUI_NOTIFICATION_PART_CLOSE));
    assert(close.w > 0 && viewport.x + viewport.w <= close.x);
    size_t semantic_count;
    const cui_semantic *semantics = cui_semantics(app->ui, &semantic_count);
    bool readable = false;
    for (size_t i = 0; i < semantic_count; ++i)
        if (semantics[i].id == view_id)
            readable = semantics[i].role == CUI_ROLE_GROUP && semantics[i].details.readonly &&
                       semantics[i].details.focusable && !semantics[i].disabled;
    assert(readable);

    /* Give the document pointer focus without moving its collapsed selection. */
    float x = viewport.x + 1, y = viewport.y + 5;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_focused(app->ui) == view_id && open(app, card));
    expect_empty(app);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_event_ex change;
    char copied[256];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &change, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(change.type == CUI_BRIDGE_EVENT_CHANGE && change.node.slot == view.slot &&
           change.node.generation == view.generation);
    assert(strstr(copied, "Release notes") == copied && strstr(copied, "review team"));
    expect_empty(app);

    assert(cui_bridge_queue_scroll(app, x + 12, y, 0, -1) == CUI_BRIDGE_OK);
    step(app);
    const float wheel_offset = state->scroll.y;
    assert(wheel_offset > 0 && open(app, card));
    expect_empty(app);
    const size_t anchor = state->anchor, cursor = state->cursor;
    const cui_event_type pan[] = {CUI_EVENT_POINTER_DOWN, CUI_EVENT_POINTER_MOVE,
                                  CUI_EVENT_POINTER_UP};
    for (size_t i = 0; i < sizeof pan / sizeof *pan; ++i) {
        assert(cui_queue_event(app->ui, (cui_event){.type = pan[i],
                                                    .x = x + 12,
                                                    .y = viewport.y + (i ? 12 : 40),
                                                    .pointer_type = CUI_POINTER_TOUCH,
                                                    .pointer_id = 18}));
        step(app);
        assert(state->anchor == anchor && state->cursor == cursor && open(app, card));
        expect_empty(app);
    }
    const float offset = state->scroll.y;
    assert(offset > wheel_offset);
    cui_event tap_event = {.type = CUI_EVENT_POINTER_DOWN,
                           .x = x + 12,
                           .y = viewport.y + 12,
                           .pointer_type = CUI_POINTER_TOUCH,
                           .pointer_id = 19};
    assert(cui_queue_event(app->ui, tap_event));
    step(app);
    assert(state->anchor == anchor && state->cursor == cursor);
    expect_empty(app);
    tap_event.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, tap_event));
    step(app);
    assert(state->anchor == state->cursor);
    expect_event(app, view, CUI_BRIDGE_EVENT_CHANGE);
    expect_empty(app);
    assert(cui_bridge_text_view_select(app, view, 0, 13) == CUI_BRIDGE_OK);

    /* An inert slot must reject selection changes without clearing the document. */
    assert(cui_bridge_set_disabled(app, slot, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_focused(app->ui) != view_id && state->anchor != state->cursor);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, slot, 0) == CUI_BRIDGE_OK);
    step(app);

    /* A selection gesture started in the card cannot continue across closure. */
    viewport = cui_bounds(app->ui, view_id);
    x = viewport.x + 12;
    y = viewport.y + 24;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step(app);
    assert(state->selecting);
    assert(cui_bridge_poll_event_ex(app, &change, copied, sizeof copied, &needed) == CUI_BRIDGE_OK);
    assert(change.type == CUI_BRIDGE_EVENT_CHANGE && change.node.slot == view.slot);
    assert(cui_bridge_text_view_select(app, view, 0, 13) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_event(app, card, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_focused(app->ui) != view_id);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!state->selecting && open(app, card) && state->scroll.y == offset);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x + 25, y + 10) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_text_view_copy_selection(app, view, copied, sizeof copied, &needed) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(copied, "Release notes"));
    cui_bridge_destroy(app);
}

static const cui_draw_command *expect_status_text(const char *text, cui_color ink) {
    const size_t length = strlen(text);
    for (size_t i = 0; i < submitted.count; i++) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == length &&
            !memcmp(cmd->text.data, text, length)) {
            assert(!memcmp(&cmd->color, &ink, sizeof ink));
            return cmd;
        }
    }
    fprintf(stderr, "Expected the status text %s in the draw list.\n", text);
    assert(false);
    return NULL;
}

static void status_severities(void) {
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "checks", "Release review");
    cui_bridge_node body = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    cui_bridge_node alert = add(app, body, CUI_BRIDGE_ALERT, "checks-alert", "Review");
    assert(cui_bridge_set_detail_text(app, alert, "Read the check results.") == CUI_BRIDGE_OK);
    cui_bridge_node bubble = add(app, root, CUI_BRIDGE_BUBBLE, "feedback", "Build");
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    expect_status_text("Review", app->theme.info);
    expect_status_text("Build", app->theme.on_primary);
    expect_empty(app);

    for (unsigned dark = 0; dark < 2; ++dark) {
        app->theme = dark ? cui_theme_dark() : cui_theme_light();
        const cui_theme *theme = &app->theme;
        const struct {
            uint32_t severity;
            cui_color alert, bubble;
        } cases[] = {
            {CUI_BRIDGE_SEVERITY_NEUTRAL_V1, theme->text, theme->text},
            {CUI_BRIDGE_SEVERITY_INFO_V1, theme->info, theme->info},
            {CUI_BRIDGE_SEVERITY_SUCCESS_V1, theme->success, theme->success},
            {CUI_BRIDGE_SEVERITY_WARNING_V1, theme->warning, theme->warning},
            {CUI_BRIDGE_SEVERITY_ERROR_V1, theme->danger, theme->danger},
        };
        for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
            assert(cui_bridge_set_severity_v1(app, alert, cases[i].severity) == CUI_BRIDGE_OK);
            assert(cui_bridge_set_severity_v1(app, bubble, cases[i].severity) == CUI_BRIDGE_OK);
            step(app);
            expect_status_text("Review", cases[i].alert);
            expect_status_text("Build", cases[i].bubble);
            expect_empty(app);
        }

        assert(cui_bridge_set_severity_v1(app, alert, UINT32_MAX) == CUI_BRIDGE_INVALID_ARGUMENT);
        assert(cui_bridge_set_severity_v1(app, bubble, UINT32_MAX) == CUI_BRIDGE_INVALID_ARGUMENT);
        assert(cui_bridge_set_severity_v1(app, root, CUI_BRIDGE_SEVERITY_SUCCESS_V1) ==
               CUI_BRIDGE_INVALID_STATE);
        step(app);
        expect_status_text("Review", theme->danger);
        expect_status_text("Build", theme->danger);
        expect_empty(app);
        assert(cui_bridge_set_severity_v1(app, alert, CUI_BRIDGE_SEVERITY_DEFAULT_V1) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_severity_v1(app, bubble, CUI_BRIDGE_SEVERITY_DEFAULT_V1) ==
               CUI_BRIDGE_OK);
        step(app);
        expect_status_text("Review", theme->info);
        expect_status_text("Build", theme->on_primary);
        expect_empty(app);
    }
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .family = 3,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .font_size = 22,
        .line_height = 28,
        .color_rgba = 0xff7500ff,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    step(app);
    const cui_draw_command *heading = expect_status_text("Review", app->theme.info);
    const cui_draw_command *message = expect_status_text("Build", app->theme.on_primary);
    assert(heading->font_size == 22 && message->font_size == 22);
    assert(heading->bounds.h == 28 && message->bounds.h == 28);
    assert(heading->text_style.family == 3 && message->text_style.family == 3);
    assert(heading->text_style.weight == CUI_TEXT_WEIGHT_BOLD &&
           message->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, bubble) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_severity_v1(app, bubble, CUI_BRIDGE_SEVERITY_INFO_V1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void expanded_slot_content(void) {
    const cui_bridge_kind eligible[] = {
        CUI_BRIDGE_COLUMN,    CUI_BRIDGE_BUTTON,      CUI_BRIDGE_BADGE_CONFIGURED, CUI_BRIDGE_ALERT,
        CUI_BRIDGE_GROUP_BOX, CUI_BRIDGE_COLLAPSIBLE, CUI_BRIDGE_RATING,
    };
    for (size_t i = 0; i < sizeof eligible / sizeof eligible[0]; ++i)
        assert(cui_bridge_notification_slot_supports_kind_v1(eligible[i]) == 1);
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DIALOG) == 0);
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_NOTIFICATION) == 0);
    assert(cui_bridge_notification_slot_supports_kind_v1(UINT32_MAX) == 0);

    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Build ready");
    cui_bridge_node body = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    cui_bridge_node group = add(app, body, CUI_BRIDGE_GROUP_BOX, "checks", "Checks");
    cui_bridge_node alert = add(app, group, CUI_BRIDGE_ALERT, "result", "Passed");
    assert(cui_bridge_set_detail_text(app, alert, "All tests passed.") == CUI_BRIDGE_OK);
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .layers = {{1, 2, 1, 0, CUI_BOX_SHADOW_DROP, 0x8c1234ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, group, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    shadow.layers[0].rgba = 0x8d1234ff;
    assert(cui_bridge_set_target_box_shadows_v1(app, alert, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    cui_bridge_node fold = add(app, group, CUI_BRIDGE_COLLAPSIBLE, "details", "Details");
    cui_bridge_node rate = add(app, fold, CUI_BRIDGE_RATING, "rating", "Rate this build");
    assert(cui_bridge_set_total(app, rate, 3) == CUI_BRIDGE_OK);

    cui_bridge_node out = {99, 100};
    assert(cui_bridge_node_create(app, fold, CUI_BRIDGE_DIALOG, "portal", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_NOTIFICATION, "another", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(out.slot == 99 && out.generation == 100);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);

    cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    cui_rect banner = cui_bounds(app->ui, id(app, alert));
    cui_rect box = cui_bounds(app->ui, id(app, group));
    assert(banner.w > 0 && banner.x >= box.x && banner.x + banner.w <= box.x + box.w);
    assert(box.w > 0 && close.w > 0 && box.x + box.w <= close.x);
    unsigned group_shadow = 0, alert_shadow = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type != CUI_DRAW_DROP_SHADOW)
            continue;
        if (cmd->shadow.layer.color.r == 0x8c) {
            assert(!memcmp(&cmd->shadow.caster, &box, sizeof box));
            ++group_shadow;
        } else if (cmd->shadow.layer.color.r == 0x8d) {
            assert(!memcmp(&cmd->shadow.caster, &banner, sizeof banner));
            ++alert_shadow;
        }
    }
    assert(group_shadow == 1 && alert_shadow == 1);
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    bool has_alert = false;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == id(app, alert) && semantics[i].role == CUI_ROLE_ALERT)
            has_alert = true;
    assert(has_alert && !open(app, fold) && cui_bounds(app->ui, id(app, rate)).w == 0);
    expect_empty(app);

    tap(app, id(app, fold), CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, fold, CUI_BRIDGE_EVENT_CHANGE);
    expect_empty(app);
    assert(open(app, note) && open(app, fold));
    cui_rect rating = cui_bounds(app->ui, id(app, rate));
    assert(rating.w > 0 && rating.x + rating.w <= close.x);

    cui_focus(app->ui, id(app, rate));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    cui_bridge_notification_v1 event;
    char payload[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, payload, sizeof payload,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_EVENT_CHANGE && event.node_kind == CUI_BRIDGE_RATING &&
           event.node.slot == rate.slot && event.node.generation == rate.generation &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && event.payload.scalar_value == 1);
    expect_empty(app);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, body, 1) == CUI_BRIDGE_OK);
    step(app);
    double value;
    assert(cui_bridge_get_value(app, rate, &value) == CUI_BRIDGE_OK && value == 1);
    assert(open(app, note) && open(app, fold));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, body, 0) == CUI_BRIDGE_OK);
    step(app);

    assert(cui_bridge_set_open(app, fold, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, id(app, rate)).w == 0);
    assert(cui_bridge_set_open(app, fold, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_get_value(app, rate, &value) == CUI_BRIDGE_OK && value == 1);
    expect_empty(app);
    cui_focus(app->ui, id(app, rate));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_get_value(app, rate, &value) == CUI_BRIDGE_OK && value == 2);
    assert(cui_bridge_node_remove(app, group) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, rate) == CUI_BRIDGE_STALE_HANDLE);
    expect_empty(app);
    assert(open(app, note));
    cui_bridge_destroy(app);
}

static void choice_key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
}

static void notification_edit_fields(uint32_t role) {
    cui_bridge_app *app = create(8);
    app->width = 390;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Draft review");
    cui_bridge_node slot = add_slot(app, note, role, "review");
    cui_bridge_node input = add(app, slot, CUI_BRIDGE_INPUT, "reviewer", "Reviewer");
    cui_bridge_node area = add(app, slot, CUI_BRIDGE_TEXTAREA, "draft", "Review comment");
    const char *draft = "Compare this review comment with the draft.";
    assert(cui_bridge_set_text(app, area, draft) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = true;
    step(app);
    step(app);
    const cui_id field_id = id(app, area), input_id = id(app, input), slot_id = id(app, slot);
    const cui_rect original = cui_bounds(app->ui, field_id);
    assert(original.w > 220 && original.w == cui_bounds(app->ui, slot_id).w);
    assert(cui_bounds(app->ui, input_id).w == original.w);

    const cui_bridge_input_layout_v1 single = {
        .struct_size = sizeof single, .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1, .width = 120};
    cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                            .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                            .width = 120,
                                            .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                            .min_rows = 1,
                                            .max_rows = 12};
    assert(cui_bridge_input_configure_layout_v1(app, input, &single) == CUI_BRIDGE_OK);
    assert(cui_bridge_textarea_configure_layout_v1(app, area, &layout) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, field_id).w == 120 && cui_bounds(app->ui, input_id).w == 120);
    float capped_height = cui_bounds(app->ui, field_id).h;
    tap(app, field_id, CUI_POINTER_TOUCH);
    choice_key(app, CUI_BRIDGE_KEY_END);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    step(app);
    assert(cui_focused(app->ui) == field_id);
    const cui_edit_state edited = cui_edit_get_state(app->nodes[area.slot].edit);
    assert(edited.length == strlen(draft) + 1);
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[128];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_TEXT_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT && event.node.slot == area.slot &&
           strlen(text) == edited.length);
    expect_empty(app);

    app->width = 174;
    step(app);
    cui_rect fitted = cui_bounds(app->ui, field_id);
    const cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    assert(fitted.w > 40 && fitted.w < 120 && fitted.h > capped_height &&
           fitted.w == cui_bounds(app->ui, input_id).w && fitted.x + fitted.w <= close.x);
    assert(cui_focused(app->ui) == field_id);
    expect_empty(app);

    cui_text_input_state ime;
    assert(cui_get_text_input_config(app->ui, &ime) && ime.owner == field_id);
    assert(cui_queue_text_input_event_v1(
        app->ui, ime.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = field_id}));
    step(app);
    assert(app->nodes[area.slot].textarea_state.composition->active);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = field_id,
                              .text_data = "stale",
                              .text_length = 5};
    assert(cui_queue_text_input_event_v1(app->ui, ime.generation, commit));
    app->width = 60;
    step(app);
    assert(cui_bounds(app->ui, field_id).w == 0 && cui_focused(app->ui) != field_id);
    assert(!cui_queue_text_input_event_v1(app->ui, ime.generation, commit));
    expect_empty(app);

    app->width = 390;
    layout.width = -1;
    assert(cui_bridge_textarea_configure_layout_v1(app, area, &layout) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, field_id).w == original.w);
    cui_focus(app->ui, field_id);
    assert(cui_bridge_queue_text(app, " closing") == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = false;
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) != field_id);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_edit_get_state(app->nodes[area.slot].edit).revision == edited.revision);
    assert(cui_bounds(app->ui, field_id).w == original.w);
    cui_bridge_destroy(app);
}

static void expect_number_change(cui_bridge_app *app, cui_bridge_node number, double value) {
    cui_bridge_notification_v1 event;
    uint32_t required;
    char payload[1];
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, payload, sizeof payload,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
           event.node_kind == CUI_BRIDGE_NUMBER_INPUT && event.node.slot == number.slot &&
           event.node.generation == number.generation && event.payload.scalar_value == value);
    expect_empty(app);
}

static void notification_number_input(uint32_t role) {
    cui_bridge_app *app = create(8);
    app->width = 390;
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root", NULL);
    const cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "Notice", "Export");
    const cui_bridge_node slot = add_slot(app, note, role, "Options");
    const cui_bridge_node group = add(app, slot, CUI_BRIDGE_GROUP_BOX, "Group", NULL);
    const cui_bridge_node number = add(app, group, CUI_BRIDGE_NUMBER_INPUT, "Copies", "Copies");
    const cui_id field_id = id(app, number);
    const cui_id frame_id = cui_numeric_part_id(field_id, 0);
    const cui_id plus_id = cui_numeric_part_id(field_id, 2);
    assert(cui_bridge_set_range(app, number, 0, 20, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, 166, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = true;
    step(app);
    const cui_rect outline = cui_bounds(app->ui, id(app, group));
    const cui_rect wide = cui_bounds(app->ui, frame_id);
    assert(outline.w == 166 && wide.w == outline.w - 2 * app->theme.padding);
    assert(wide.x == outline.x + app->theme.padding);

    assert(cui_bridge_set_visual_size(app, number, 84, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, frame_id).w == 84);
    cui_bridge_rect step_bounds;
    assert(cui_bridge_numeric_part_bounds(app, number, 3, &step_bounds) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_numeric_part_bounds(app, number, 1, &step_bounds) == CUI_BRIDGE_OK);
    assert(step_bounds.x == wide.x + 1 && step_bounds.width > 0);
    assert(cui_bridge_numeric_part_bounds(app, number, 2, &step_bounds) == CUI_BRIDGE_OK);
    assert(step_bounds.x + step_bounds.width == wide.x + 83);
    tap(app, plus_id, CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, note) && cui_focused(app->ui) == field_id);
    expect_number_change(app, number, 13);

    /* Allocation changes must never act like Enter or an ordinary blur. */
    assert(cui_edit_select(app->nodes[number.slot].edit, 0, 2) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "35") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, 0, 0) == CUI_BRIDGE_OK);
    app->width = 157;
    step(app);
    const cui_rect narrow = cui_bounds(app->ui, frame_id);
    const cui_rect plus = cui_bounds(app->ui, plus_id);
    const cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    assert(narrow.w > 20 && narrow.w < 84 && plus.w > 0 && plus.w < 32);
    assert(narrow.x + narrow.w <= close.x && plus.x + plus.w <= narrow.x + narrow.w);
    assert(cui_focused(app->ui) == field_id);
    expect_number_change(app, number, 35);

    /* A click queued against the old hit map must not step the hidden input. */
    tap(app, plus_id, CUI_POINTER_MOUSE);
    app->width = 60;
    step(app);
    assert(!cui_bounds(app->ui, frame_id).w && cui_focused(app->ui) != field_id);
    assert(cui_bridge_numeric_part_bounds(app, number, 2, &step_bounds) ==
           CUI_BRIDGE_INVALID_STATE);
    expect_empty(app);

    assert(cui_bridge_set_visual_size(app, number, 0, 0) == CUI_BRIDGE_OK);
    app->width = 390;
    step(app);
    assert(cui_bounds(app->ui, frame_id).w > 84);
    assert(!strcmp(cui_edit_get_text(app->nodes[number.slot].edit).data, "35"));
    expect_empty(app);

    /* Accessibility activation of the ordinary increment part keeps the
     * card open and delivers exactly one typed value. */
    assert(cui_bridge_set_value(app, number, 8) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, plus_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(open(app, note));
    expect_number_change(app, number, 9);
    tap(app, plus_id, CUI_POINTER_MOUSE);
    assert(cui_bridge_set_disabled(app, slot, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);

    assert(cui_bridge_set_disabled(app, slot, 0) == CUI_BRIDGE_OK);
    step(app);
    tap(app, plus_id, CUI_POINTER_MOUSE);
    app->notifications->settings.reduced_motion = false;
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) != field_id);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    double value;
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value == 9);
    assert(!strcmp(cui_edit_get_text(app->nodes[number.slot].edit).data, "9"));
    expect_empty(app);

    /* Reduced motion can skip the ending presentation altogether. Reopening
     * an omitted field must not synthesize a blur or revive its IME session. */
    cui_focus(app->ui, field_id);
    assert(cui_edit_select(app->nodes[number.slot].edit, 0, 1) == CUI_EDIT_OK);
    assert(cui_bridge_queue_text(app, "35") == CUI_BRIDGE_OK);
    step(app);
    expect_number_change(app, number, 35);
    cui_text_input_state ime;
    assert(cui_get_text_input_config(app->ui, &ime) && ime.owner == field_id);
    assert(cui_queue_text_input_event_v1(
        app->ui, ime.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = field_id}));
    step(app);
    assert(app->nodes[number.slot].number_state.composition->active);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = field_id,
                              .text_data = "7",
                              .text_length = 1};
    assert(cui_queue_text_input_event_v1(app->ui, ime.generation, commit));
    app->notifications->settings.reduced_motion = true;
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_bounds(app->ui, frame_id).w && cui_focused(app->ui) != field_id);
    assert(!cui_queue_text_input_event_v1(app->ui, ime.generation, commit));
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value == 35);
    assert(!strcmp(cui_edit_get_text(app->nodes[number.slot].edit).data, "35"));
    assert(!app->nodes[number.slot].number_state.composition->active);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void notification_scalar_slider(void) {
    cui_bridge_app *app = create(8);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Playback");
    cui_bridge_node slot = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "controls");
    cui_bridge_node slider = add(app, slot, CUI_BRIDGE_SLIDER, "volume", "Volume");
    assert(cui_bridge_set_range(app, slider, 0, 100, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, slider, 40) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = true;
    step(app);
    const cui_id slider_id = id(app, slider);
    const cui_id track_id = cui_slider_track_id(slider_id);
    const float slot_width = cui_bounds(app->ui, id(app, slot)).w;
    assert(cui_bounds(app->ui, slider_id).w == slot_width);
    const cui_rect compact = cui_bounds(app->ui, track_id);
    assert(compact.h == 6 && compact.w > 0 && compact.w < slot_width);
    assert(cui_bridge_set_visual_size(app, slider, 100, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, slider, 120, 40) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_3XL) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, slider_id).w == 100);
    const cui_rect wide_track = cui_bounds(app->ui, track_id);
    assert(wide_track.h == 15);
    expect_empty(app);

    cui_event finger = {.type = CUI_EVENT_POINTER_DOWN,
                        .pointer_id = 1,
                        .pointer_type = CUI_POINTER_TOUCH,
                        .x = wide_track.x + wide_track.w,
                        .y = wide_track.y + wide_track.h / 2};
    assert(cui_queue_event(app->ui, finger));
    finger.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, finger));
    app->width = 168;
    step(app);
    assert(cui_bounds(app->ui, slider_id).w < 100);
    assert(cui_focused(app->ui) == slider_id && open(app, note));
    double value;
    assert(cui_bridge_get_value(app, slider, &value) == CUI_BRIDGE_OK && value == 100);
    cui_bridge_notification_v1 event;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && event.node.slot == slider.slot &&
           event.payload.scalar_value == 100);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void check_edit_shadow(cui_bridge_app *app, cui_bridge_node node, uint8_t red,
                              bool painted) {
    const cui_rect bounds = cui_bounds(app->ui, id(app, node));
    size_t matches = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type != CUI_DRAW_DROP_SHADOW || cmd->shadow.layer.color.r != red)
            continue;
        const cui_rect rect = cmd->shadow.caster;
        assert(rect.x == bounds.x && rect.y == bounds.y && rect.w == bounds.w &&
               rect.h == bounds.h);
        ++matches;
    }
    assert(matches == painted);
}

static void notification_input_group(uint32_t role) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_INPUT_GROUP));
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Report ready");
    cui_bridge_node slot = add_slot(app, note, role, "edit");
    cui_bridge_node column = add(app, slot, CUI_BRIDGE_COLUMN, "title block", NULL);
    cui_bridge_node group = add(app, column, CUI_BRIDGE_INPUT_GROUP, "Report title", NULL);
    cui_bridge_node save = add(app, group, CUI_BRIDGE_ITEM, "save", "Apply report title");
    assert(cui_bridge_set_step_status(app, save, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, group, 1) == CUI_BRIDGE_OK);
    cui_bridge_node invalid = {99, 100};
    assert(cui_bridge_node_create(app, save, CUI_BRIDGE_BUTTON, "child", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, column, CUI_BRIDGE_ITEM, "stray", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(invalid.slot == 99 && invalid.generation == 100);

    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
    cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 1, .sigma = 1, .rgba = 0x810020ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, group, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    shadow.layers[0].rgba = 0x820020ff;
    assert(cui_bridge_set_target_box_shadows_v1(app, save, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    step(app);
    check_edit_shadow(app, group, 0x81, false);
    check_edit_shadow(app, save, 0x82, false);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_id field = bridge_input_group_field_id(id(app, group));
    float wide = cui_bounds(app->ui, id(app, group)).w;
    assert(wide > 90);
    assert(cui_bridge_set_visual_size(app, group, 84, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, id(app, group)).w == 84);
    assert(cui_bridge_set_visual_size(app, group, 0, 0) == CUI_BRIDGE_OK);
    app->width = 150;
    step(app);
    step(app);
    cui_rect bounds = cui_bounds(app->ui, id(app, group));
    cui_rect input = cui_bounds(app->ui, field);
    cui_rect addon = cui_bounds(app->ui, id(app, save));
    cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    assert(bounds.w > 0 && bounds.w < wide);
    assert(input.w > 8 && addon.w > 8 && input.x < addon.x);
    assert(input.y < addon.y + addon.h && addon.y < input.y + input.h);
    assert(addon.x + addon.w <= bounds.x + bounds.w + .01f && bounds.x + bounds.w <= close.x);
    check_edit_shadow(app, group, 0x81, true);
    check_edit_shadow(app, save, 0x82, true);
    expect_empty(app);

    tap(app, field, CUI_POINTER_TOUCH);
    assert(cui_bridge_queue_text(app, "Revised") == CUI_BRIDGE_OK);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    assert(cui_focused(app->ui) == field);
    const uint32_t mask = CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_TEXT_V1;
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_SUBMIT &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT && event.node.slot == group.slot &&
           event.node.generation == group.generation);
    assert(event.payload.input_submit.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 &&
           (event.payload.input_submit.flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(!strcmp(text, "Revised"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT && event.node.slot == group.slot &&
           !strcmp(text, "Revised"));
    expect_empty(app);
    assert(open(app, note));

    tap(app, id(app, save), CUI_POINTER_MOUSE);
    step(app);
    expect_event(app, save, CUI_BRIDGE_EVENT_CLICK);
    assert(cui_queue_accessibility_action(app->ui, id(app, save), CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_event(app, save, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);
    assert(open(app, note));

    cui_focus(app->ui, field);
    assert(cui_bridge_queue_text(app, " omitted") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, 2, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_bounds(app->ui, field).w && cui_focused(app->ui) != field);
    check_edit_shadow(app, group, 0x81, false);
    check_edit_shadow(app, save, 0x82, false);
    expect_empty(app);
    assert(cui_bridge_set_visual_size(app, group, 0, 0) == CUI_BRIDGE_OK);
    step(app);

    cui_focus(app->ui, field);
    assert(cui_bridge_queue_text(app, " disabled") == CUI_BRIDGE_OK);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_set_disabled(app, slot, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, slot, 0) == CUI_BRIDGE_OK);
    step(app);

    cui_focus(app->ui, field);
    assert(cui_bridge_queue_text(app, " closing") == CUI_BRIDGE_OK);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_queue_accessibility_action(app->ui, id(app, save), CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) != field);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(cui_bridge_get_text(app, group, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(!strcmp(text, "Revised") && cui_bounds(app->ui, field).w > 8);
    tap(app, id(app, save), CUI_POINTER_TOUCH);
    step(app);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, group) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, save) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static cui_bridge_slider_request_v1 slider_request_at(cui_bridge_app *app, cui_bridge_node slider,
                                                      uint32_t phase, int line) {
    cui_bridge_slider_request_v1 request;
    cui_bridge_status status = cui_bridge_poll_slider_request_v1(app, sizeof request, &request);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "line %d: expected Slider phase %u, status %d\n", line, phase, status);
    assert(status == CUI_BRIDGE_OK);
    assert(request.phase == phase && request.receipt.node.slot == slider.slot &&
           request.receipt.node.generation == slider.generation);
    return request;
}

#define slider_request(app, slider, phase) slider_request_at(app, slider, phase, __LINE__)

static cui_bridge_status accept_slider(cui_bridge_app *app,
                                       const cui_bridge_slider_request_v1 *request) {
    return cui_bridge_accept_slider_request_v1(app, sizeof request->receipt, &request->receipt,
                                               sizeof request->requested, &request->requested);
}

static void notification_slider(uint32_t role, bool range) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_SLIDER_MODEL));
    cui_bridge_app *app = create(8);
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "clip", "Review clip");
    cui_bridge_node slot = add_slot(app, note, role, "settings");
    cui_bridge_node column = add(app, slot, CUI_BRIDGE_COLUMN, "selection", NULL);
    cui_bridge_slider_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = 1,
        .flags = CUI_BRIDGE_SLIDER_REQUESTS | CUI_BRIDGE_SLIDER_REDUCED_MOTION,
        .source_generation = 3,
        .domain = {0, 100, 1, CUI_BRIDGE_SLIDER_LINEAR, 0},
        .layout = range ? CUI_BRIDGE_SLIDER_FIXED : CUI_BRIDGE_SLIDER_PARENT,
        .rem = 16,
        .length = 300};
    cui_bridge_slider_value_v1 value = {range ? CUI_BRIDGE_SLIDER_RANGE : CUI_BRIDGE_SLIDER_SINGLE,
                                        0, range ? 20 : 0, 60};
    cui_bridge_node slider = {99, 100};
    assert(cui_bridge_slider_model_create_v1(app, note, "interval", sizeof config, &config,
                                             sizeof value, &value,
                                             &slider) == CUI_BRIDGE_INVALID_STATE &&
           slider.slot == 99 && slider.generation == 100);
    assert(cui_bridge_node_create(app, slot, CUI_BRIDGE_SLIDER_MODEL, "generic", &slider) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_slider_model_create_v1(app, column, "interval", sizeof config, &config,
                                             sizeof value, &value, &slider) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, slider, "Playback interval") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_id owner = id(app, slider);
    const cui_id thumb = cui_base_slider_model_part_id_v1(owner, CUI_SLIDER_MODEL_END_THUMB);
    const float wide = cui_bounds(app->ui, owner).w;
    assert(wide > 120);
    app->width = 150;
    step(app);
    const cui_rect control = cui_bounds(app->ui, owner);
    const cui_rect slot_box = cui_bounds(app->ui, id(app, slot));
    const cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    assert(control.w > 32 && control.w < wide && control.x >= slot_box.x &&
           control.x + control.w <= slot_box.x + slot_box.w + .01f &&
           control.x + control.w <= close.x);
    app->width = 56;
    step(app);
    assert(cui_bounds(app->ui, owner).w == 0);
    app->width = 150;
    step(app);
    step(app);
    const float restored = cui_bounds(app->ui, owner).w;
    assert(restored > 32 && restored <= cui_bounds(app->ui, id(app, slot)).w + .01f);
    assert(cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_9XL) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect unavailable = {1, 2, 3, 4};
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &unavailable) == CUI_BRIDGE_EMPTY);
    assert(unavailable.x == 1 && unavailable.height == 4);
    assert(cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect sized;
    assert(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB,
                                                  &sized) == CUI_BRIDGE_OK);
    assert(sized.width == 14 && sized.height == 14);

    cui_focus(app->ui, thumb);
    choice_key(app, CUI_BRIDGE_KEY_RIGHT);
    step(app);
    (void)slider_request(app, slider, CUI_BRIDGE_SLIDER_BEGIN);
    cui_bridge_slider_request_v1 update = slider_request(app, slider, CUI_BRIDGE_SLIDER_UPDATE);
    (void)slider_request(app, slider, CUI_BRIDGE_SLIDER_COMMIT);
    assert(update.event_source == CUI_BRIDGE_SLIDER_SOURCE_KEYBOARD && update.current.end == 60 &&
           update.requested.start == value.start && update.requested.end == 61);
    assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof value, &value) ==
               CUI_BRIDGE_OK &&
           value.end == 60);
    assert(accept_slider(app, &update) == CUI_BRIDGE_OK && open(app, note));
    expect_empty(app);

    assert(cui_queue_accessibility_action(app->ui, thumb, CUI_ACCESSIBILITY_INCREMENT));
    step(app);
    (void)slider_request(app, slider, CUI_BRIDGE_SLIDER_BEGIN);
    update = slider_request(app, slider, CUI_BRIDGE_SLIDER_UPDATE);
    (void)slider_request(app, slider, CUI_BRIDGE_SLIDER_COMMIT);
    assert(update.event_source == CUI_BRIDGE_SLIDER_SOURCE_ACCESSIBILITY &&
           update.requested.end == 62);
    assert(cui_bridge_set_disabled(app, slot, 1) == CUI_BRIDGE_OK);
    assert(accept_slider(app, &update) == CUI_BRIDGE_INVALID_STATE);
    step(app);
    assert(cui_focused(app->ui) != thumb);
    assert(cui_bridge_set_disabled(app, slot, 0) == CUI_BRIDGE_OK);
    step(app);

    cui_rect end = cui_bounds(app->ui, thumb);
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 1,
                       .x = end.x + end.w / 2,
                       .y = end.y + end.h / 2};
    assert(cui_queue_event(app->ui, touch));
    step(app);
    cui_bridge_slider_request_v1 request = slider_request(app, slider, CUI_BRIDGE_SLIDER_BEGIN);
    assert(request.input.pointer_type == CUI_BRIDGE_SLIDER_TOUCH &&
           request.event_source == CUI_BRIDGE_SLIDER_SOURCE_POINTER);
    cui_bridge_slider_request_v1 extra;
    while (cui_bridge_poll_slider_request_v1(app, sizeof extra, &extra) == CUI_BRIDGE_OK)
        assert(extra.phase == CUI_BRIDGE_SLIDER_UPDATE);
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(accept_slider(app, &request) == CUI_BRIDGE_INVALID_STATE);
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, touch));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof extra, &extra) == CUI_BRIDGE_EMPTY);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    assert(!cui_bounds(app->ui, owner).w && cui_focused(app->ui) != thumb);

    assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof value, &value) ==
               CUI_BRIDGE_OK &&
           value.end == 61);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    extra = slider_request(app, slider, CUI_BRIDGE_SLIDER_CANCEL);
    assert(extra.reason == CUI_BRIDGE_SLIDER_REASON_OMITTED &&
           accept_slider(app, &request) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof extra, &extra) == CUI_BRIDGE_EMPTY);

    config.orientation = CUI_BRIDGE_SLIDER_VERTICAL;
    config.layout = CUI_BRIDGE_SLIDER_PARENT;
    assert(cui_bridge_slider_model_configure_v1(app, slider, sizeof config, &config, sizeof value,
                                                &value) == CUI_BRIDGE_INVALID_STATE);
    config.layout = CUI_BRIDGE_SLIDER_FIXED;
    config.length = 84;
    assert(cui_bridge_slider_model_configure_v1(app, slider, sizeof config, &config, sizeof value,
                                                &value) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, owner).h == 84);
    assert(cui_queue_accessibility_action(app->ui, thumb, CUI_ACCESSIBILITY_INCREMENT));
    step(app);
    (void)slider_request(app, slider, CUI_BRIDGE_SLIDER_BEGIN);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof extra, &extra) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_slider_model_get_value_v1(app, slider, sizeof value, &value) ==
           CUI_BRIDGE_STALE_HANDLE);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void expect_choice_notice(cui_bridge_app *app, cui_bridge_node node, uint32_t payload,
                                 uint32_t reason, cui_bridge_node selected, const char *text) {
    cui_bridge_notification_v1 event;
    char value[64];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof event, CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1,
               &event, value, sizeof value, &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.payload_kind == payload &&
           event.node.slot == node.slot && event.node.generation == node.generation);
    cui_bridge_node item = event.payload.selected;
    if (payload == CUI_BRIDGE_PAYLOAD_COMBOBOX) {
        assert(event.payload.combobox.reason == reason);
        item = event.payload.combobox.selected;
    }
    assert(item.slot == selected.slot && item.generation == selected.generation);
    if (strcmp(value, text))
        fprintf(stderr, "Choice payload %u/%u: expected '%s', got '%s'\n", payload, reason, text,
                value);
    assert(!strcmp(value, text) && required == strlen(text) + 1);
}

static void notification_radios(uint32_t role) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_RADIO));
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_RADIO_GROUP));
    cui_bridge_app *app = create(16);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Report ready");
    cui_bridge_node slot = add_slot(app, note, role, "delivery");
    cui_bridge_node direct = add(app, slot, CUI_BRIDGE_RADIO, "receipt", "Send a receipt");
    cui_bridge_node group = add(app, slot, CUI_BRIDGE_RADIO_GROUP, "audience", "Visibility");
    cui_bridge_node private_report = add(app, group, CUI_BRIDGE_ITEM, "private", "Private");
    cui_bridge_node disabled = add(app, group, CUI_BRIDGE_ITEM, "disabled", "External");
    cui_bridge_node shared = add(app, group, CUI_BRIDGE_ITEM, "team", "Workspace");
    assert(cui_bridge_set_disabled(app, disabled, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, group, private_report) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, shared, "Allow teammates to read") == CUI_BRIDGE_OK);
    cui_bridge_node row = add(app, shared, CUI_BRIDGE_ROW, "people", NULL);
    cui_bridge_node badge = add(app, row, CUI_BRIDGE_BADGE, "staff", "Staff only");
    cui_bridge_node untouched = {99, 100};
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_BUTTON, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, slot, CUI_BRIDGE_ITEM, "orphan", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == 99 && untouched.generation == 100);
    assert(cui_bridge_radio_item_set_content_v1(app, shared, 1) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_rect close = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CLOSE));
    cui_rect option = cui_bounds(app->ui, id(app, shared));
    cui_rect content = cui_bounds(app->ui, id(app, badge));
    assert(close.w > 0 && option.w > 0 && option.x + option.w <= close.x);
    assert(content.w > 0 && content.x >= option.x && content.x + content.w <= option.x + option.w &&
           content.y >= option.y && content.y + content.h <= option.y + option.h);
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    bool named_group = false;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == id(app, group))
            named_group = semantics[i].role == CUI_ROLE_RADIOGROUP &&
                          semantics[i].name.length == 10 &&
                          !memcmp(semantics[i].name.data, "Visibility", 10);
    assert(named_group && cui_semantic_parent(app->ui, id(app, shared)) == id(app, group));
    expect_empty(app);

    tap(app, id(app, direct), CUI_POINTER_MOUSE);
    step(app);
    expect_event(app, direct, CUI_BRIDGE_EVENT_CHANGE);
    uint32_t checked;
    assert(cui_bridge_get_checked(app, direct, &checked) == CUI_BRIDGE_OK && checked == 1);
    expect_empty(app);
    tap(app, id(app, badge), CUI_POINTER_TOUCH);
    step(app);
    expect_choice_notice(app, group, CUI_BRIDGE_PAYLOAD_SELECTION, 0, shared, "");
    expect_empty(app);
    assert(cui_focused(app->ui) == id(app, shared) && open(app, note));

    choice_key(app, CUI_BRIDGE_KEY_UP_ARROW);
    step(app);
    expect_choice_notice(app, group, CUI_BRIDGE_PAYLOAD_SELECTION, 0, private_report, "");
    expect_empty(app);
    assert(cui_focused(app->ui) == id(app, private_report));
    assert(cui_queue_accessibility_action(app->ui, id(app, shared), CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_choice_notice(app, group, CUI_BRIDGE_PAYLOAD_SELECTION, 0, shared, "");
    expect_empty(app);

    cui_focus(app->ui, id(app, shared));
    choice_key(app, CUI_BRIDGE_KEY_UP_ARROW);
    assert(cui_bridge_set_disabled(app, slot, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, group, &selected) == CUI_BRIDGE_OK &&
           selected.slot == shared.slot && selected.generation == shared.generation);
    assert(cui_bridge_set_disabled(app, slot, 0) == CUI_BRIDGE_OK);
    step(app);

    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, id(app, private_report),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bounds(app->ui, id(app, shared)).w == 0);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(cui_bridge_get_checked(app, direct, &checked) == CUI_BRIDGE_OK && checked == 1);
    assert(cui_bridge_get_selected(app, group, &selected) == CUI_BRIDGE_OK &&
           selected.slot == shared.slot && selected.generation == shared.generation);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void notification_choices(void) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_SELECT));
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_COMBOBOX));
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_ITEM));
    cui_bridge_app *app = create(20);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "outside", "Reports");
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "ready", "Review ready");
    cui_bridge_node body = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    cui_bridge_node details = add(app, body, CUI_BRIDGE_COLLAPSIBLE, "details", "Details");
    cui_bridge_node select = add(app, details, CUI_BRIDGE_SELECT, "format", "Report format");
    assert(cui_bridge_set_detail_text(app, select, "Choose a format") == CUI_BRIDGE_OK);
    cui_bridge_node pdf = add(app, select, CUI_BRIDGE_ITEM, "pdf", "PDF");
    cui_bridge_node csv = add(app, select, CUI_BRIDGE_ITEM, "csv", "CSV");
    cui_bridge_node actions = add_slot(app, note, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    cui_bridge_node combo = add(app, actions, CUI_BRIDGE_COMBOBOX, "reviewer", NULL);
    assert(cui_bridge_set_detail_text(app, combo, "Find a reviewer") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, combo, 320, 0) == CUI_BRIDGE_OK);
    (void)add(app, combo, CUI_BRIDGE_ITEM, "alex", "Alex");
    cui_bridge_node robin = add(app, combo, CUI_BRIDGE_ITEM, "robin", "Robin");
    cui_bridge_node rejected = {78, 66};
    assert(cui_bridge_node_create(app, body, CUI_BRIDGE_ITEM, "orphan", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == 78 && rejected.generation == 66);
    assert(cui_bridge_set_selected(app, select, pdf) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_id close_id = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    const cui_rect close = cui_bounds(app->ui, close_id);
    const cui_rect trigger = cui_bounds(app->ui, id(app, select));
    const cui_rect query = cui_bounds(app->ui, id(app, combo));
    assert(trigger.w > 0 && trigger.x + trigger.w <= close.x);
    assert(query.w > 0 && query.x + query.w <= close.x);
    cui_overlay *select_popup = &app->nodes[select.slot].choice_popup.overlay;
    cui_overlay *combo_popup = &app->nodes[combo.slot].choice_popup.overlay;

    tap(app, id(app, select), CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, note) && select_popup->open && !select_popup->modal);
    assert(select_popup->bounds.w == trigger.w);
    tap(app, id(app, csv), CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, note) && !select_popup->open && cui_focused(app->ui) == id(app, select));
    expect_choice_notice(app, select, CUI_BRIDGE_PAYLOAD_SELECTION, 0, csv, "");
    expect_empty(app);

    choice_key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(app);
    assert(select_popup->open);
    choice_key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!select_popup->open && cui_focused(app->ui) == id(app, select));
    expect_empty(app);

    tap(app, id(app, select), CUI_POINTER_MOUSE);
    step(app);
    assert(select_popup->open);
    tap(app, id(app, outside), CUI_POINTER_MOUSE);
    tap(app, id(app, pdf), CUI_POINTER_MOUSE);
    step(app);
    assert(!select_popup->open && open(app, note));
    expect_event(app, outside, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    tap(app, id(app, combo), CUI_POINTER_MOUSE);
    step(app);
    assert(combo_popup->open && combo_popup->bounds.w == query.w);
    assert(cui_bridge_queue_text(app, "Rob") == CUI_BRIDGE_OK);
    step(app);
    expect_choice_notice(app, combo, CUI_BRIDGE_PAYLOAD_COMBOBOX, CUI_BRIDGE_COMBOBOX_QUERY_V1,
                         (cui_bridge_node){0}, "Rob");
    assert(combo_popup->open);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    expect_choice_notice(app, combo, CUI_BRIDGE_PAYLOAD_COMBOBOX, CUI_BRIDGE_COMBOBOX_SELECTION_V1,
                         robin, "Rob");
    assert(open(app, note) && !combo_popup->open);
    expect_empty(app);

    tap(app, id(app, combo), CUI_POINTER_MOUSE);
    step(app);
    assert(combo_popup->open);
    tap(app, id(app, outside), CUI_POINTER_MOUSE);
    step(app);
    assert(!combo_popup->open && cui_focused(app->ui) == id(app, outside));
    expect_event(app, outside, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    tap(app, id(app, combo), CUI_POINTER_MOUSE);
    step(app);
    cui_id combo_id = id(app, combo);
    cui_text_input_state input;
    assert(cui_get_text_input_config(app->ui, &input) && input.owner == combo_id);
    const uint64_t generation = input.generation;
    assert(cui_queue_text_input_event_v1(
        app->ui, generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = combo_id}));
    step(app);
    assert(app->nodes[combo.slot].choice_popup.query_behavior.composition &&
           app->nodes[combo.slot].choice_popup.query_behavior.composition->active);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = combo_id,
                              .text_data = "stale",
                              .text_length = 5};
    tap(app, close_id, CUI_POINTER_TOUCH);
    step(app);
    assert(!open(app, note) && !combo_popup->open);
    assert(!cui_queue_text_input_event_v1(app->ui, generation, commit));
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    char query_text[16];
    uint32_t query_size;
    assert(cui_bridge_get_text(app, combo, query_text, sizeof query_text, &query_size) ==
           CUI_BRIDGE_OK);
    assert(query_size == sizeof "Rob" && !strcmp(query_text, "Rob"));

    tap(app, id(app, select), CUI_POINTER_MOUSE);
    step(app);
    assert(select_popup->open);
    tap(app, id(app, pdf), CUI_POINTER_MOUSE);
    assert(cui_bridge_set_open(app, details, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!select_popup->open && cui_bounds(app->ui, id(app, select)).w == 0);
    expect_empty(app);
    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!select_popup->open);

    tap(app, id(app, select), CUI_POINTER_MOUSE);
    step(app);
    assert(select_popup->open);
    tap(app, id(app, pdf), CUI_POINTER_MOUSE);
    assert(cui_bridge_set_disabled(app, body, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!select_popup->open);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, body, 0) == CUI_BRIDGE_OK);
    step(app);
    tap(app, id(app, select), CUI_POINTER_MOUSE);
    step(app);
    assert(select_popup->open);
    tap(app, close_id, CUI_POINTER_TOUCH);
    step(app);
    assert(!open(app, note) && !select_popup->open);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!select_popup->open && !combo_popup->open);
    cui_bridge_node chosen;
    assert(cui_bridge_get_selected(app, select, &chosen) == CUI_BRIDGE_OK &&
           chosen.slot == csv.slot);
    assert(cui_bridge_get_selected(app, combo, &chosen) == CUI_BRIDGE_OK &&
           chosen.slot == robin.slot);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void expect_notification_command(cui_bridge_app *app, cui_bridge_node menu,
                                        cui_bridge_kind kind, cui_bridge_node item,
                                        uint32_t source) {
    cui_bridge_notification_v1 notice;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && notice.node_kind == (uint32_t)kind &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND && notice.frame_sequence &&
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

static void notification_menu(void) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_MENU));
    cui_bridge_app *app = create(16);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "outside", "Reports");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "ready", "Report ready");
    cui_bridge_node actions = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    cui_bridge_node menu =
        add(app, actions, CUI_BRIDGE_MENU, "more", "More actions for the published report");
    cui_bridge_node copy = add(app, menu, CUI_BRIDGE_ITEM, "copy", "Copy link");
    cui_bridge_node save = add(app, menu, CUI_BRIDGE_ITEM, "save", "Save copy");
    cui_bridge_node rejected = {78, 66};
    assert(cui_bridge_node_create(app, copy, CUI_BRIDGE_LABEL, "not-a-leaf", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == 78 && rejected.generation == 66);

    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_id trigger = id(app, menu);
    const cui_id close = part(app, card, CUI_NOTIFICATION_PART_CLOSE);
    const cui_rect button = cui_bounds(app->ui, trigger);
    const cui_rect lane = cui_bounds(app->ui, close);
    assert(button.w == cui_bounds(app->ui, id(app, actions)).w && button.w > 0 &&
           button.x + button.w <= lane.x);
    cui_overlay *overlay = &app->nodes[menu.slot].choice_popup.overlay;
    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, card) && overlay->open && !overlay->modal && overlay->bounds.w == button.w);
    tap(app, id(app, copy), CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, card) && !overlay->open && cui_focused(app->ui) == trigger);
    expect_notification_command(app, menu, CUI_BRIDGE_MENU, copy,
                                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);

    choice_key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(app);
    assert(overlay->open);
    choice_key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!overlay->open && cui_focused(app->ui) == trigger);
    expect_empty(app);

    choice_key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(app);
    assert(overlay->open);
    choice_key(app, CUI_BRIDGE_KEY_END);
    step(app);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    expect_notification_command(app, menu, CUI_BRIDGE_MENU, save,
                                CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(open(app, card) && !overlay->open && cui_focused(app->ui) == trigger);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(overlay->open);
    assert(cui_queue_accessibility_action(app->ui, id(app, copy), CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    expect_notification_command(app, menu, CUI_BRIDGE_MENU, copy,
                                CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    assert(open(app, card) && !overlay->open);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(overlay->open);
    tap(app, id(app, outside), CUI_POINTER_MOUSE);
    tap(app, id(app, save), CUI_POINTER_MOUSE);
    step(app);
    assert(open(app, card) && !overlay->open);
    expect_event(app, outside, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(overlay->open);
    tap(app, id(app, save), CUI_POINTER_MOUSE);
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(open(app, card) && !overlay->open);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, actions, 0) == CUI_BRIDGE_OK);
    step(app);
    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(overlay->open);
    tap(app, close, CUI_POINTER_TOUCH);
    step(app);
    assert(!open(app, card) && !overlay->open);
    step(app);
    expect_event(app, card, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!overlay->open);
    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(overlay->open);
    assert(cui_bridge_node_remove(app, actions) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, trigger).w == 0 && cui_bounds(app->ui, overlay->id).w == 0);
    assert(cui_bridge_node_remove(app, copy) == CUI_BRIDGE_STALE_HANDLE);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void notification_dropdown(void) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DROPDOWN_BUTTON));
    cui_bridge_app *app = create(14);
    app->width = 180;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "ready", "Report ready");
    cui_bridge_node actions = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    cui_bridge_node split =
        add(app, actions, CUI_BRIDGE_DROPDOWN_BUTTON, "export", "Export the complete report");
    assert(cui_bridge_set_detail_text(app, split, "Export format") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, split, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    cui_bridge_node pdf = add(app, split, CUI_BRIDGE_ITEM, "pdf", "PDF");
    (void)add(app, split, CUI_BRIDGE_ITEM, "csv", "CSV");
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_id action = id(app, split) | (UINT64_C(1) << 61);
    const cui_id trigger = id(app, split) | (UINT64_C(1) << 60);
    const cui_id close = part(app, card, CUI_NOTIFICATION_PART_CLOSE);
    const cui_rect row = cui_bounds(app->ui, id(app, split));
    const cui_rect a = cui_bounds(app->ui, action), b = cui_bounds(app->ui, trigger);
    assert(a.w > 0 && b.w > 0 && b.w < b.h && a.h == b.h && fabsf(a.x + a.w - b.x) < .01f);
    assert(fabsf(row.w - a.w - b.w) < .01f &&
           fabsf(row.w - cui_bounds(app->ui, id(app, actions)).w) < .01f);
    assert(b.x + b.w <= cui_bounds(app->ui, close).x);
    tap(app, action, CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, split, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    cui_menu_tree_state *menu = &app->nodes[split.slot].menu_state;
    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    assert(open(app, card) && menu->overlay.open && !menu->overlay.modal);
    assert(menu->overlay.bounds.w == row.w && menu->overlay.bounds.x == row.x);
    app->width = 220;
    step(app);
    step(app);
    step(app);
    const cui_rect wider = cui_bounds(app->ui, id(app, split));
    assert(wider.w > row.w && menu->overlay.open && menu->overlay.bounds.w == wider.w &&
           menu->overlay.bounds.x == wider.x);
    tap(app, id(app, pdf), CUI_POINTER_TOUCH);
    step(app);
    expect_notification_command(app, split, CUI_BRIDGE_DROPDOWN_BUTTON, pdf,
                                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(!menu->overlay.open && cui_focused(app->ui) == trigger);

    choice_key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(app);
    assert(menu->overlay.open);
    choice_key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!menu->overlay.open && cui_focused(app->ui) == trigger);
    expect_empty(app);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(menu->overlay.open);
    tap(app, id(app, pdf), CUI_POINTER_MOUSE);
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(open(app, card) && !menu->overlay.open && !menu->depth);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, actions, 0) == CUI_BRIDGE_OK);
    step(app);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(menu->overlay.open);
    tap(app, action, CUI_POINTER_MOUSE);
    tap(app, id(app, pdf), CUI_POINTER_MOUSE);
    step(app);
    assert(open(app, card) && !menu->overlay.open && !menu->depth);
    expect_event(app, split, CUI_BRIDGE_EVENT_CLICK);
    expect_empty(app);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(menu->overlay.open);
    tap(app, close, CUI_POINTER_TOUCH);
    step(app);
    assert(!open(app, card) && !menu->overlay.open && !menu->depth);
    step(app);
    expect_event(app, card, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!menu->overlay.open && cui_bounds(app->ui, menu->overlay.id).w == 0);
    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    assert(menu->overlay.open);
    assert(cui_bridge_node_remove(app, actions) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_bounds(app->ui, trigger).w && !cui_bounds(app->ui, menu->overlay.id).w);
    assert(cui_bridge_node_remove(app, pdf) == CUI_BRIDGE_STALE_HANDLE);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void check_shadow_target(cui_bridge_app *app, cui_bridge_node note) {
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, note, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_CARD &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    target.role = CUI_BRIDGE_SHADOW_ROOT;
    assert(cui_bridge_shadow_target_query_v1(app, note, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.flags == 0 && !cui_bridge_box_shadows_supported_v1(CUI_BRIDGE_NOTIFICATION));
}

static size_t default_shadows(bool source) {
    size_t count = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (source)
            count += cmd->type == CUI_DRAW_DROP_SHADOW && !cmd->shadow.layer.color.r;
        else
            count += cmd->type == CUI_DRAW_RECT && !cmd->color.r && !cmd->color.g &&
                     !cmd->color.b && cmd->color.a > 0 && cmd->color.a <= 4;
    }
    return count;
}

static bool same_rect(cui_rect a, cui_rect b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static void check_card_shadow(cui_bridge_app *app, cui_bridge_node note, bool fading) {
    cui_rect bounds = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CARD));
    size_t surface = SIZE_MAX, drop = SIZE_MAX, inset = SIZE_MAX;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_RECT && same_rect(cmd->bounds, bounds) &&
            cmd->color.r == app->theme.popover.r && cmd->color.g == app->theme.popover.g &&
            cmd->color.b == app->theme.popover.b)
            surface = i;
        if ((cmd->type == CUI_DRAW_DROP_SHADOW || cmd->type == CUI_DRAW_INSET_SHADOW) &&
            cmd->shadow.layer.color.r == 17) {
            assert(same_rect(cmd->shadow.caster, bounds));
            assert(cmd->shadow.radii.top_left == 9 && cmd->shadow.radii.bottom_right == 3);
            if (cmd->type == CUI_DRAW_DROP_SHADOW) {
                assert(drop == SIZE_MAX);
                drop = i;
                assert(cmd->shadow.layer.offset_y == 4 && cmd->shadow.layer.sigma == 2);
            } else {
                assert(inset == SIZE_MAX);
                inset = i;
            }
        }
    }
    assert(drop < surface && surface < inset && inset != SIZE_MAX);
    uint8_t alpha = submitted.commands[surface].color.a;
    assert(fading ? alpha > 0 && alpha < 255 : alpha == 255);
    assert(submitted.commands[drop].shadow.layer.color.a == alpha);
    assert(abs(submitted.commands[inset].shadow.layer.color.a - alpha * 128 / 255) <= 1);
}

static void card_shadows(bool source) {
    cui_bridge_app *app = create(10);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Draft ready");
    cui_bridge_node sibling = add(app, root, CUI_BRIDGE_NOTIFICATION, "peer", "Files ready");
    check_shadow_target(app, note);
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
    cui_bridge_box_shadows_v1 empty = {.struct_size = sizeof empty, .schema_version = 1};
    cui_bridge_box_shadows_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .count = 2,
        .top_left = 9,
        .bottom_right = 3,
        .layers = {{0, 4, 2, 0, 0, 0x112233ff}, {1, 1, 1, 0, 1, 0x11223380}}};
    assert(cui_bridge_set_box_shadows_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof style,
                                                &style) == CUI_BRIDGE_OK);
    style.layers[0].rgba = 0; /* Retained copy survives caller mutation. */
    step(app);
    assert(submitted.count && default_shadows(source) == 0);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.shadow_policy =
        source ? CUI_NOTIFICATION_SHADOW_SOURCE : CUI_NOTIFICATION_SHADOW_LEGACY;
    assert(cui_bridge_step(app, .1f) == CUI_BRIDGE_OK);
    check_card_shadow(app, note, true);
    assert(cui_bridge_set_open(app, sibling, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    check_card_shadow(app, note, false);
    assert(default_shadows(source) == (source ? 2u : 16u));
    /* A changed host width uses the newly submitted card, including its caster. */
    app->width = 192;
    step(app);
    check_card_shadow(app, note, false);
    target.role = CUI_BRIDGE_SHADOW_CARD;
    style.count = 9;
    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof style,
                                                &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    check_card_shadow(app, note, false);

    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    check_card_shadow(app, note, true);
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    check_card_shadow(app, note, false);

    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof empty,
                                                &empty) == CUI_BRIDGE_OK);
    step(app);
    size_t suppressed = submitted.count;
    assert(default_shadows(source) == (source ? 2u : 16u));
    target.role = CUI_BRIDGE_SHADOW_MAIN;
    assert(cui_bridge_reset_target_box_shadows_v1(app, note, sizeof target, &target) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(submitted.count == suppressed + (source ? 2u : 16u));
    assert(default_shadows(source) == (source ? 4u : 32u));
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_reset_target_box_shadows_v1(app, note, sizeof target, &target) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static cui_bridge_notification_v1 notification_date_event_at(cui_bridge_app *app,
                                                             cui_bridge_node date,
                                                             uint32_t payload_kind, int line) {
    cui_bridge_notification_v1 event;
    char text[64];
    uint32_t required;
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1 |
                          CUI_BRIDGE_VALUE_DATE_TIME_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    cui_bridge_status status = cui_bridge_poll_value_notification_v1(
        app, sizeof event, mask, &event, text, sizeof text, &required);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "line %d: expected picker payload %u for slot %u, status %d\n", line,
                payload_kind, date.slot, status);
    assert(status == CUI_BRIDGE_OK);
    assert(event.node.slot == date.slot && event.node.generation == date.generation &&
           event.node_kind == app->nodes[date.slot].kind && event.payload_kind == payload_kind);
    return event;
}

#define notification_date_event(app, date, kind)                                                   \
    notification_date_event_at(app, date, kind, __LINE__)

static void expect_notification_date_popup_at(cui_bridge_app *app, cui_bridge_node date, bool open,
                                              uint32_t reason, uint32_t source, uint32_t index,
                                              int line) {
    cui_bridge_notification_v1 event =
        notification_date_event_at(app, date, CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP, line);
    cui_bridge_date_picker_popup_notice_v1 popup = event.payload.date_picker_popup;
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && popup.open == open &&
           popup.reason == reason && popup.source == source && popup.event_index == index &&
           popup.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
}

#define expect_notification_date_popup(app, date, open, reason, source, index)                     \
    expect_notification_date_popup_at(app, date, open, reason, source, index, __LINE__)

static void expect_notification_calendar_dialog(cui_bridge_app *app, cui_id trigger, cui_id panel) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    bool found_trigger = false, found_dialog = false;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == trigger) {
            assert(cui_semantic_popup_v1(app->ui, i) == CUI_SEMANTIC_POPUP_DIALOG);
            assert(nodes[i].details.expanded && nodes[i].details.controls == panel);
            assert(cui_semantic_modal_state_v1(app->ui, i) == CUI_SEMANTIC_MODAL_VISIBLE);
            found_trigger = true;
        } else if (nodes[i].id == panel) {
            assert(nodes[i].role == CUI_ROLE_DIALOG && nodes[i].name.length);
            assert(cui_semantic_modal_state_v1(app->ui, i) == CUI_SEMANTIC_MODAL_VISIBLE);
            found_dialog = true;
        }
    }
    assert(found_trigger && found_dialog);
}

static void notification_date_picker(void) {
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const uint32_t keyboard = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DATE_PICKER));
    cui_bridge_app *app = create(12);
    app->width = 210;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "remind", "Remind me");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Review draft");
    cui_bridge_node body = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    cui_bridge_node details = add(app, body, CUI_BRIDGE_COLLAPSIBLE, "schedule", "Schedule");
    cui_bridge_node date = add(app, details, CUI_BRIDGE_DATE_PICKER, "date", "Review date");
    cui_bridge_node actions = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "actions");
    const cui_bridge_date_presentation_v1 display = {.struct_size = sizeof display,
                                                     .schema_version =
                                                         CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
                                                     .locale = CUI_BRIDGE_DATE_LOCALE_EN_GB_V1};
    const cui_bridge_date_picker_entry_config_v1 field = {
        .struct_size = sizeof field, .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
    assert(cui_bridge_set_date_presentation_v1(app, date, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, date, (cui_bridge_date){2024, 2, 27}) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, date, 370, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_entry_v1(app, date, &field) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);

    cui_id trigger = id(app, date), close = part(app, card, CUI_NOTIFICATION_PART_CLOSE);
    cui_rect trigger_box = cui_bounds(app->ui, trigger), close_box = cui_bounds(app->ui, close);
    cui_bridge_rect entry;
    assert(cui_bridge_date_picker_entry_bounds_v1(app, date, &entry) == CUI_BRIDGE_OK);
    assert(entry.width == trigger_box.w && trigger_box.w > 0 &&
           trigger_box.x + trigger_box.w <= close_box.x);

    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    cui_overlay *popup = &app->nodes[date.slot].date_picker_state.overlay;
    assert(open(app, card) && popup->open && !popup->modal && popup->bounds.w > trigger_box.w);
    expect_notification_calendar_dialog(app, trigger, popup->id);
    assert(popup->bounds.x >= 0 && popup->bounds.x + popup->bounds.w <= app->width);
    assert(popup->bounds.y + popup->bounds.h <= close_box.y ||
           popup->bounds.y >= close_box.y + close_box.h);
    assert(popup->bounds.y + popup->bounds.h <= trigger_box.y ||
           popup->bounds.y >= trigger_box.y + trigger_box.h);
    expect_notification_date_popup(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    choice_key(app, CUI_BRIDGE_KEY_RIGHT);
    step(app);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    cui_bridge_notification_v1 change = notification_date_event(app, date, CUI_BRIDGE_PAYLOAD_DATE);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date.day == 28);
    expect_notification_date_popup(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                                   keyboard, 0);
    assert(open(app, card) && !popup->open && cui_focused(app->ui) == trigger);

    tap(app, trigger, CUI_POINTER_MOUSE);
    step(app);
    expect_notification_date_popup(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    tap(app, id(app, outside), CUI_POINTER_TOUCH);
    step(app);
    assert(!popup->open && open(app, card) && cui_focused(app->ui) == id(app, outside));
    expect_event(app, outside, CUI_BRIDGE_EVENT_CLICK);
    expect_notification_date_popup(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
                                   pointer, 0);
    expect_empty(app);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(popup->open);
    cui_id selected =
        cui_calendar_day_id(cui_date_picker_calendar_id(trigger), (cui_date){2024, 2, 29});
    assert(cui_queue_accessibility_action(app->ui, selected, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_open(app, details, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!popup->open && cui_bounds(app->ui, popup->id).w == 0);
    assert(cui_bridge_get_date(app, date, &change.payload.date) == CUI_BRIDGE_OK &&
           change.payload.date.day == 28);
    expect_empty(app);
    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!popup->open);

    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    expect_notification_date_popup(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    tap(app, close, CUI_POINTER_TOUCH);
    assert(cui_queue_accessibility_action(app->ui, selected, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(!open(app, card) && !popup->open);
    expect_notification_date_popup(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
                                   pointer, 0);
    step(app);
    expect_event(app, card, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!popup->open);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!popup->open && cui_bounds(app->ui, selected).w == 0);
    assert(cui_bridge_get_date(app, date, &change.payload.date) == CUI_BRIDGE_OK &&
           change.payload.date.day == 28);
    expect_empty(app);

    cui_bridge_node range = add(app, actions, CUI_BRIDGE_DATE_PICKER, "range", "Reporting period");
    const cui_bridge_date_range_v1 empty_range = {0};
    const cui_bridge_date_picker_preset_v1 preset = {
        .dates = {.start = {2024, 2, 1}, .end = {2024, 2, 29}},
        .label = "February",
        .label_length = sizeof "February" - 1};
    const cui_bridge_date_picker_actions_config_v1 setup = {
        .struct_size = sizeof setup,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
        .cleanable = 1,
        .preset_count = 1};
    assert(cui_bridge_set_open(app, details, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_range_v1(app, range, &empty_range) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_actions_v1(app, range, &setup, &preset) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, range, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    tap(app, id(app, range), CUI_POINTER_TOUCH);
    step(app);
    expect_notification_date_popup(app, range, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    cui_id preset_id = app->nodes[range.slot].date_actions->presets[0].id;
    assert(cui_queue_accessibility_action(app->ui, preset_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    change = notification_date_event(app, range, CUI_BRIDGE_PAYLOAD_DATE_RANGE);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date_range.start.day == 1 &&
           change.payload.date_range.end.day == 29);
    expect_notification_date_popup(app, range, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1,
                                   CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(open(app, card) && !open(app, range) && cui_focused(app->ui) == id(app, range));
    expect_empty(app);

    tap(app, id(app, range), CUI_POINTER_TOUCH);
    step(app);
    expect_notification_date_popup(app, range, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    choice_key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    expect_notification_date_popup(app, range, false, CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1,
                                   keyboard, 0);
    assert(open(app, card) && !open(app, range) && cui_focused(app->ui) == id(app, range));

    assert(cui_bridge_date_picker_set_popup_events_v1(app, range, 0) == CUI_BRIDGE_OK);
    tap(app, id(app, range), CUI_POINTER_MOUSE);
    step(app);
    assert(open(app, range));
    tap(app, id(app, range), CUI_POINTER_MOUSE);
    step(app);
    assert(!open(app, range) && open(app, card));
    expect_empty(app);

    assert(cui_bridge_date_picker_set_popup_events_v1(app, range, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, range, 1) == CUI_BRIDGE_OK);
    step(app);
    tap(app, app->nodes[range.slot].date_actions->clear_id, CUI_POINTER_TOUCH);
    step(app);
    change = notification_date_event(app, range, CUI_BRIDGE_PAYLOAD_DATE_RANGE);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && !change.payload.date_range.start.year &&
           !change.payload.date_range.end.year);
    expect_notification_date_popup(app, range, false, CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1,
                                   pointer, 1);
    assert(!open(app, range) && open(app, card));
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void notification_date_time_picker(void) {
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DATE_TIME_PICKER));
    cui_bridge_app *app = create(12);
    app->width = 210;
    app->height = 460;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "remind", "Remind me");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "review", "Schedule a review");
    cui_bridge_node body = add_slot(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1, "body");
    cui_bridge_node details = add(app, body, CUI_BRIDGE_COLLAPSIBLE, "schedule", "Schedule");
    cui_bridge_node date = add(app, details, CUI_BRIDGE_DATE_TIME_PICKER, "date", "Review time");
    const cui_bridge_date_time_picker_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
        .precision = CUI_BRIDGE_DATE_TIME_MINUTE_V1,
        .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
        .default_time = {9, 0, 0}};
    const cui_bridge_date_time_v1 initial = {.date = {2024, 2, 27}, .time = {9, 30, 0}};
    assert(cui_bridge_date_time_picker_configure_v1(app, date, &config, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_set_value_v1(app, date, &initial) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, date, 370, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);

    bridge_date_time *owned = app->nodes[date.slot].date_time;
    cui_overlay *popup = &owned->state.actions.picker.overlay;
    cui_id trigger = id(app, date), clear = owned->clear_id;
    cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(trigger), 0);
    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    expect_notification_date_popup(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    assert(open(app, card) && popup->open && !popup->modal);
    expect_notification_calendar_dialog(app, trigger, popup->id);
    assert(popup->bounds.x >= 0 && popup->bounds.x + popup->bounds.w <= app->width);
    const cui_id controls[] = {part(app, card, CUI_NOTIFICATION_PART_CLOSE), trigger, clear};
    for (size_t i = 0; i < sizeof controls / sizeof *controls; i++) {
        cui_rect control = cui_bounds(app->ui, controls[i]);
        assert(control.w > 0 && control.h > 0);
        assert(popup->bounds.y + popup->bounds.h <= control.y ||
               popup->bounds.y >= control.y + control.h);
    }

    assert(cui_bounds(app->ui, hour).w > 0);
    cui_focus(app->ui, hour);
    assert(cui_bridge_queue_text(app, "1") == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_notification_v1 change =
        notification_date_event(app, date, CUI_BRIDGE_PAYLOAD_DATE_TIME);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date_time.date.day == 27 &&
           change.payload.date_time.time.hour == 1 && change.payload.date_time.time.minute == 30);
    assert(owned->state.time_field.digit_count == 1 && cui_focused(app->ui) == hour);
    expect_empty(app);

    tap(app, id(app, outside), CUI_POINTER_TOUCH);
    step(app);
    expect_event(app, outside, CUI_BRIDGE_EVENT_CLICK);
    expect_notification_date_popup(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
                                   pointer, 0);
    assert(!popup->open && open(app, card) && cui_focused(app->ui) == id(app, outside));
    assert(owned->state.time_field.digit_count == 0);

    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_focus(app->ui, hour);
    assert(cui_bridge_queue_text(app, "2") == CUI_BRIDGE_OK);
    step(app);
    change = notification_date_event(app, date, CUI_BRIDGE_PAYLOAD_DATE_TIME);
    assert(change.payload.date_time.time.hour == 2 && owned->state.time_field.digit_count == 1);
    assert(cui_bridge_queue_text(app, "3") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, details, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!popup->open && !owned->state.time_field.digit_count &&
           !owned->state.time_submitted_frame);
    assert(cui_bounds(app->ui, hour).w == 0);
    expect_empty(app);

    assert(cui_bridge_set_open(app, details, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_focus(app->ui, hour);
    assert(cui_bridge_queue_text(app, "4") == CUI_BRIDGE_OK);
    step(app);
    change = notification_date_event(app, date, CUI_BRIDGE_PAYLOAD_DATE_TIME);
    assert(change.payload.date_time.time.hour == 4 && owned->state.time_field.digit_count == 1);
    assert(cui_bridge_queue_text(app, "2") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!popup->open && !owned->state.time_field.digit_count &&
           !owned->state.time_submitted_frame);
    assert(cui_bounds(app->ui, trigger).w > 0 && cui_bounds(app->ui, hour).w == 0);
    expect_empty(app);
    step(app);
    expect_event(app, card, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_bridge_date_time_v1 current;
    assert(cui_bridge_date_time_picker_get_value_v1(app, date, &current) == CUI_BRIDGE_OK);
    assert(current.date.day == 27 && current.time.hour == 4 && !popup->open);

    tap(app, trigger, CUI_POINTER_TOUCH);
    step(app);
    expect_notification_date_popup(app, date, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                   pointer, 1);
    tap(app, clear, CUI_POINTER_TOUCH);
    step(app);
    change = notification_date_event(app, date, CUI_BRIDGE_PAYLOAD_DATE_TIME);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && !change.payload.date_time.date.year &&
           change.payload.date_time.time.hour == 9);
    expect_notification_date_popup(app, date, false, CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1, pointer,
                                   1);
    assert(open(app, card) && !popup->open);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static const cui_draw_command *find_paint(cui_rect bounds, cui_draw_type type, uint32_t rgba) {
    cui_color color = bridge_rgba_color(rgba);
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == type && same_rect(cmd->bounds, bounds) && cmd->color.r == color.r &&
            cmd->color.g == color.g && cmd->color.b == color.b)
            return cmd;
    }
    return NULL;
}

static void render_submitted_paint(cui_software *renderer) {
    cui_draw_command *commands = malloc(submitted.count * sizeof *commands);
    assert(commands);

    cui_draw_list paint = submitted;
    paint.commands = commands;
    paint.count = 0;
    /* This fixture provides no font rasterizer. Replay the original box and clip commands. */
    for (size_t i = 0; i < submitted.count; ++i)
        if (submitted.commands[i].type != CUI_DRAW_TEXT)
            commands[paint.count++] = submitted.commands[i];
    assert(cui_software_render(renderer, &paint, (cui_color){255, 255, 255, 255}));
    free(commands);
}

static void check_card_pixels(cui_rect rect, uint32_t fill, uint32_t border, bool authored_shadow) {
    enum { width = 220, height = 400 };
    cui_software *renderer = cui_software_create(width, height, NULL);
    assert(renderer);
    render_submitted_paint(renderer);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    unsigned x = (unsigned)(rect.x + rect.w / 2), y = (unsigned)(rect.y + rect.h / 2);
    unsigned left = (unsigned)rect.x, top = (unsigned)rect.y;
    assert(x < width && y < height && left >= 5 && top + 1 < height);
    const unsigned char *f = pixels + (y * width + x) * 4;
    const unsigned char *b = pixels + ((top + 1) * width + x) * 4;
    cui_color fill_color = bridge_rgba_color(fill), border_color = bridge_rgba_color(border);
    assert(f[0] == fill_color.r && f[1] == fill_color.g && f[2] == fill_color.b && f[3] == 255);
    assert(b[0] == border_color.r && b[1] == border_color.g && b[2] == border_color.b &&
           b[3] == 255);
    if (authored_shadow) {
        const unsigned char *shadow = pixels + (y * width + left - 5) * 4;
        assert(shadow[0] == 32 && shadow[1] == 16 && shadow[2] == 128 && shadow[3] == 255);
    }
    cui_software_destroy(renderer);
}

static void card_surface(bool source) {
    const uint32_t fill = UINT32_C(0x60284aff), border = UINT32_C(0x126f4bff);
    cui_bridge_app *app = create(10);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Draft ready");
    cui_bridge_notification_card_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields =
            CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1 | CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1 |
            CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1 | CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1,
        .fill_rgba = fill,
        .border_rgba = border,
        .border_width = 3,
        .top_left = 12,
        .bottom_left = 3,
        .bottom_right = 6};
    assert(cui_bridge_notification_card_style_v1_size() == sizeof style);
    assert(cui_bridge_notification_set_card_style_v1(app, root, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    style.border_width = 4097;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    style.border_width = 0;
    style.top_left = NAN;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.shadow_policy =
        source ? CUI_NOTIFICATION_SHADOW_SOURCE : CUI_NOTIFICATION_SHADOW_LEGACY;
    assert(cui_bridge_step(app, .1f) == CUI_BRIDGE_OK);
    cui_id card = part(app, note, CUI_NOTIFICATION_PART_CARD);
    cui_rect rect = cui_bounds(app->ui, card);
    const cui_draw_command *f = find_paint(rect, CUI_DRAW_RECT, fill);
    const cui_draw_command *b = find_paint(rect, CUI_DRAW_BORDER, border);
    assert(f && b && b->stroke == 3 && f->color.a == b->color.a);
    assert(f->color.a > 0 && f->color.a < 255);
    step(app);
    rect = cui_bounds(app->ui, card);
    f = find_paint(rect, CUI_DRAW_RECT, fill);
    b = find_paint(rect, CUI_DRAW_BORDER, border);
    assert(f && b && f->color.a == 255 && b->color.a == 255);
    assert(f->corner_radii.top_left == 12 && f->corner_radii.top_right == 0 &&
           f->corner_radii.bottom_left == 3 && f->corner_radii.bottom_right == 6);
    size_t shaped = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        cui_corner_radii shape = source ? cmd->shadow.radii : cmd->corner_radii;
        if (source)
            shaped += cmd->type == CUI_DRAW_DROP_SHADOW && same_rect(cmd->shadow.caster, rect) &&
                      shape.top_left == 12 && shape.top_right == 0;
        else
            shaped += cmd->type == CUI_DRAW_RECT && cmd->color.a > 0 && cmd->color.a <= 4 &&
                      !cmd->color.r && !cmd->color.g && !cmd->color.b &&
                      shape.top_left - shape.top_right > 8;
    }
    assert(source ? shaped == 2 : shaped > 0);
    check_card_pixels(rect, fill, border, false);

    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_CARD, 0};
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .top_left = 4,
                                        .layers = {{-10, 0, 0, 0, 0, 0x201080ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    step(app);
    assert(same_rect(cui_bounds(app->ui, card), rect));
    check_card_pixels(rect, fill, border, true);

    style.fields = CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    step(app);
    f = find_paint(rect, CUI_DRAW_RECT, fill);
    assert(f && f->corner_radii.top_left == app->theme.radius_lg);
    assert(!find_paint(rect, CUI_DRAW_BORDER, border));
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(find_paint(rect, CUI_DRAW_RECT, fill));

    style.fields |= CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1;
    style.fill_rgba = 0;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    step(app);
    uint32_t themed_fill = ((uint32_t)app->theme.popover.r << 24) |
                           ((uint32_t)app->theme.popover.g << 16) |
                           ((uint32_t)app->theme.popover.b << 8) | app->theme.popover.a;
    assert(!find_paint(rect, CUI_DRAW_RECT, themed_fill));
    for (size_t i = 0; i < submitted.count; ++i)
        assert(submitted.commands[i].type != CUI_DRAW_BORDER ||
               !same_rect(submitted.commands[i].bounds, rect));
    style.fields = 0;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(find_paint(rect, CUI_DRAW_RECT, themed_fill));
    size_t authored = 0;
    for (size_t i = 0; i < submitted.count; ++i)
        authored += submitted.commands[i].type == CUI_DRAW_DROP_SHADOW &&
                    submitted.commands[i].shadow.layer.color.r == 32 &&
                    submitted.commands[i].shadow.radii.top_left == 4;
    assert(authored == 1);
    style.fields = CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1;
    style.fill_rgba = fill;
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    cui_bridge_node peer = add(app, root, CUI_BRIDGE_NOTIFICATION, "peer", "Files ready");
    assert(cui_bridge_set_open(app, peer, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    rect = cui_bounds(app->ui, card);
    cui_rect peer_rect = cui_bounds(app->ui, part(app, peer, CUI_NOTIFICATION_PART_CARD));
    assert(find_paint(rect, CUI_DRAW_RECT, fill));
    assert(find_paint(peer_rect, CUI_DRAW_RECT, themed_fill));
    assert(cui_bridge_notification_set_card_style_v1(app, note, 0, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(find_paint(cui_bounds(app->ui, card), CUI_DRAW_RECT, themed_fill));
    expect_empty(app);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_card_style_v1(app, note, 0, NULL) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static const cui_draw_command *close_bitmap(cui_rect rect) {
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *d = &submitted.commands[i];
        /* Plain card contains one glyph at Close. Match only its box. */
        if (d->type == CUI_DRAW_IMAGE && d->bounds.x >= rect.x && d->bounds.y >= rect.y &&
            d->bounds.x + d->bounds.w <= rect.x + rect.w &&
            d->bounds.y + d->bounds.h <= rect.y + rect.h)
            return d;
    }
    return NULL;
}

static uint64_t icon_mask(const cui_draw_command *d) {
    assert(d && d->bitmap.bitmap.pixels);
    cui_bitmap image = d->bitmap.bitmap;
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t y = 0; y < image.height; ++y)
        for (size_t x = 0; x < image.width; ++x)
            hash = (hash ^ image.pixels[y * image.stride + x * 4 + 3]) * UINT64_C(0x100000001b3);
    return hash;
}

static void pointer_close(cui_bridge_app *app, cui_event_type type, cui_rect rect) {
    assert(cui_queue_event(app->ui, (cui_event){.type = type,
                                                .x = rect.x + rect.w / 2,
                                                .y = rect.y + rect.h / 2,
                                                .pointer_type = CUI_POINTER_MOUSE,
                                                .pointer_id = 1}));
}

static void close_key(cui_bridge_app *app, cui_key key) {
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key}));
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = key}));
}

static void close_surface(void) {
    const uint32_t idle = UINT32_C(0x284668ff), hover = UINT32_C(0x8b521bff),
                   pressed = UINT32_C(0x4a284aff), focus = UINT32_C(0x8848aaff);
    cui_bridge_app *app = create(10);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Draft ready");
    assert(cui_bridge_set_responsive_notifications_v1(app, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_id close = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    cui_id card = part(app, note, CUI_NOTIFICATION_PART_CARD);
    cui_rect rect = cui_bounds(app->ui, close);
    assert(rect.w > 0 && rect.h > 0);
    uint64_t default_mask = icon_mask(close_bitmap(rect));
    cui_bridge_notification_close_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields =
            CUI_BRIDGE_NOTIFICATION_CLOSE_FILL_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_PRESSED_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_COLOR_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CORNERS_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_V1,
        .fill_rgba = idle,
        .hover_rgba = hover,
        .pressed_rgba = pressed,
        .icon_rgba = 0x26aa70ff,
        .focus_rgba = focus,
        .cursor = CUI_BRIDGE_CURSOR_CROSSHAIR_V1,
        .focus_mode = CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1,
        .top_left = 5,
        .bottom_left = 4,
        .bottom_right = 3,
        .icon_key = "check"};
    assert(cui_bridge_notification_close_style_v1_size() == sizeof style);
    assert(cui_bridge_notification_set_close_style_v1(app, root, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    cui_bridge_notification_close_style_v1 invalid = style;
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof style - 1, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    invalid.cursor = 99;
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    invalid = style;
    memset(invalid.icon_key, 'A', sizeof invalid.icon_key);
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    strcpy(invalid.icon_key, "no-such-icon");
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    strcpy(style.icon_key, "minus"); /* The already copied glyph is still "check". */
    step(app);
    assert(same_rect(cui_bounds(app->ui, close), rect));
    const cui_draw_command *fill = find_paint(rect, CUI_DRAW_RECT, idle);
    assert(fill && fill->corner_radii.top_left == 5 && fill->corner_radii.top_right == 0 &&
           fill->corner_radii.bottom_left == 4 && fill->corner_radii.bottom_right == 3);
    const cui_draw_command *bitmap = close_bitmap(rect);
    uint64_t authored_mask = icon_mask(bitmap);
    assert(authored_mask != default_mask && bitmap->bitmap.tint.r == 0x26 &&
           bitmap->bitmap.tint.g == 0xaa && bitmap->bitmap.tint.b == 0x70 &&
           bitmap->bitmap.tint.a == 255);
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    size_t matching = 0;
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == close) {
            assert(nodes[i].role == CUI_ROLE_BUTTON && nodes[i].name.length == 5 &&
                   !memcmp(nodes[i].name.data, "Close", 5));
            ++matching;
        }
    assert(matching == 1);
    cui_software *renderer = cui_software_create(220, 400, NULL);
    assert(renderer);
    render_submitted_paint(renderer);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    size_t x = (size_t)rect.x + 3, y = (size_t)(rect.y + rect.h / 2);
    assert(x < 220 && y < 400);
    const unsigned char *pixel = pixels + (y * 220 + x) * 4;
    assert(pixel[0] == 0x28 && pixel[1] == 0x46 && pixel[2] == 0x68 && pixel[3] == 255);
    cui_software_destroy(renderer);

    pointer_close(app, CUI_EVENT_POINTER_MOVE, rect);
    step(app);
    assert(find_paint(rect, CUI_DRAW_RECT, hover) &&
           cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    pointer_close(app, CUI_EVENT_POINTER_DOWN, rect);
    step(app);
    assert(find_paint(rect, CUI_DRAW_RECT, pressed) && open(app, note));
    pointer_close(app, CUI_EVENT_POINTER_MOVE, (cui_rect){0});
    pointer_close(app, CUI_EVENT_POINTER_UP, (cui_rect){0});
    step(app);
    assert(open(app, note));
    expect_empty(app);

    cui_focus(app->ui, close);
    close_key(app, CUI_KEY_LEFT);
    step(app);
    const cui_draw_command *ring = find_paint(
        (cui_rect){rect.x - 3, rect.y - 3, rect.w + 6, rect.h + 6}, CUI_DRAW_BORDER, focus);
    assert(ring && ring->color.a == 127 && ring->stroke == 3);
    close_key(app, CUI_KEY_ENTER);
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    assert(!open(app, note));
    expect_empty(app);
    assert(cui_bridge_step(app, .05f) == CUI_BRIDGE_OK);
    rect = cui_bounds(app->ui, close);
    bitmap = close_bitmap(rect);
    assert(bitmap && bitmap->bitmap.tint.a > 0 && bitmap->bitmap.tint.a < 255);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);

    cui_bridge_notification_card_style_v1 card_style = {.struct_size = sizeof card_style,
                                                        .schema_version = 1,
                                                        .fields =
                                                            CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1,
                                                        .fill_rgba = 0x405070ff};
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof card_style, &card_style) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_close_style_v1(app, note, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    rect = cui_bounds(app->ui, close);
    assert(icon_mask(close_bitmap(rect)) == default_mask);
    assert(!find_paint(rect, CUI_DRAW_RECT, idle));
    assert(find_paint(cui_bounds(app->ui, card), CUI_DRAW_RECT, card_style.fill_rgba));

    /* Explicit transparent hover and a default cursor replace inherited feedback. */
    style.fields = CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1;
    style.hover_rgba = 0;
    style.cursor = CUI_BRIDGE_CURSOR_DEFAULT_V1;
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    pointer_close(app, CUI_EVENT_POINTER_MOVE, rect);
    step(app);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_DEFAULT);
    for (size_t i = 0; i < submitted.count; ++i)
        assert(submitted.commands[i].type != CUI_DRAW_RECT ||
               !same_rect(submitted.commands[i].bounds, rect));
    assert(cui_queue_accessibility_action(app->ui, close, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(!open(app, note));
    expect_empty(app);
    step(app);
    expect_event(app, note, CUI_BRIDGE_EVENT_CLOSE);
    expect_empty(app);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_close_style_v1(app, note, 0, NULL) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void legacy_close_surface(void) {
    cui_bridge_app *app = create(4);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "row", NULL);
    cui_bridge_node note = add(app, row, CUI_BRIDGE_NOTIFICATION, "note", "Draft");
    check_shadow_target(app, note);
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_CARD, 0};
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .layers = {{0, 4, 1, 0, 0, 0x913860ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    cui_bridge_notification_card_style_v1 card_style = {.struct_size = sizeof card_style,
                                                        .schema_version = 1,
                                                        .fields =
                                                            CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1,
                                                        .fill_rgba = 0x405070ff};
    assert(cui_bridge_notification_set_card_style_v1(app, note, sizeof card_style, &card_style) ==
           CUI_BRIDGE_OK);
    cui_bridge_notification_close_style_v1 style = {.struct_size = sizeof style,
                                                    .schema_version = 1,
                                                    .fields = CUI_BRIDGE_NOTIFICATION_CLOSE_FILL_V1,
                                                    .fill_rgba = 0x304a68ff};
    assert(cui_bridge_set_responsive_notifications_v1(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_id close = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    assert(cui_bounds(app->ui, close).w == 0);
    cui_rect card_rect = cui_bounds(app->ui, part(app, note, CUI_NOTIFICATION_PART_CARD));
    assert(find_paint(card_rect, CUI_DRAW_RECT, card_style.fill_rgba));
    size_t authored_shadow = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        authored_shadow += cmd->type == CUI_DRAW_DROP_SHADOW &&
                           same_rect(cmd->shadow.caster, card_rect) &&
                           cmd->shadow.layer.color.r == 0x91;
    }
    assert(authored_shadow == 1);
    pointer_close(app, CUI_EVENT_POINTER_MOVE, card_rect);
    step(app);
    cui_rect rect = cui_bounds(app->ui, close);
    assert(rect.w > 0 && find_paint(rect, CUI_DRAW_RECT, style.fill_rgba));
    style.fields = 0;
    assert(cui_bridge_notification_set_close_style_v1(app, note, sizeof style, &style) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(!find_paint(rect, CUI_DRAW_RECT, style.fill_rgba));
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void hidden_card_shadow(void) {
    cui_bridge_app *app = create(10);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "note", "Draft ready");
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_CARD, 0};
    cui_bridge_box_shadows_v1 style = {.struct_size = sizeof style,
                                       .schema_version = 1,
                                       .count = 1,
                                       .layers = {{0, 4, 2, 0, 0, 0x112233ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, note, sizeof target, &target, sizeof style,
                                                &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    app->notifications->settings.reduced_motion = true;
    const char *keys[] = {"peer1", "peer2", "peer3"};
    cui_bridge_node newest = {0};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        newest = add(app, root, CUI_BRIDGE_NOTIFICATION, keys[i], "Files ready");
        assert(cui_bridge_set_open(app, newest, 1) == CUI_BRIDGE_OK);
    }
    step(app);
    for (size_t i = 0; i < submitted.count; ++i)
        assert(submitted.commands[i].type != CUI_DRAW_DROP_SHADOW);
    cui_focus(app->ui, part(app, newest, CUI_NOTIFICATION_PART_CARD));
    step(app);
    size_t custom = 0;
    for (size_t i = 0; i < submitted.count; ++i)
        custom += submitted.commands[i].type == CUI_DRAW_DROP_SHADOW &&
                  submitted.commands[i].shadow.layer.color.r == 17;
    assert(custom == 1);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_typed(cui_bridge_app *app, cui_bridge_notification_v1 *event) {
    const uint64_t mask = CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2 |
                          CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2;
    assert((cui_bridge_collection_notification_payloads_v2() & mask) == mask);
    cui_bridge_collection_notification_v1 record;
    char text[1];
    uint32_t text_size, selection_count;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        app, sizeof record, mask, &record, text, sizeof text, &text_size, NULL, 0, &selection_count,
        NULL);
    if (status == CUI_BRIDGE_OK) {
        assert(text_size == 1 && !text[0] && !selection_count);
        *event = record.notification;
    }
    return status;
}

static uint64_t expect_activation(cui_bridge_app *app, cui_bridge_node note, uint32_t control,
                                  uint32_t count, uint32_t source, uint32_t index) {
    cui_bridge_notification_v1 event;
    assert(poll_typed(app, &event) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION &&
           event.node_kind == CUI_BRIDGE_NOTIFICATION);
    assert(event.node.slot == note.slot && event.node.generation == note.generation);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           event.legacy.type == CUI_BRIDGE_EVENT_CLICK);
    cui_bridge_notification_activation_notice_v1 click = event.payload.notification_activation;
    assert(click.control == control && click.activation_count == count && click.source == source);
    assert(click.event_index == index &&
           click.flags ==
               (source ? (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1)
                       : 0));
    return event.frame_sequence;
}

static uint64_t expect_completion(cui_bridge_app *app, cui_bridge_node note, uint32_t cause) {
    cui_bridge_notification_v1 event;
    assert(poll_typed(app, &event) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE);
    assert(event.node.slot == note.slot && event.node.generation == note.generation);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_CLOSE &&
           event.legacy.value == CUI_BRIDGE_SURFACE_CLOSED);
    assert(event.payload.notification_close.cause == cause);
    return event.frame_sequence;
}

static void reopen(cui_bridge_app *app, cui_bridge_node note) {
    assert(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
}

static void typed_notification_events(void) {
    cui_bridge_app *app = create(8);
    assert(cui_bridge_set_responsive_notifications_v1(app, 1) == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Report ready");
    cui_id body = part(app, note, CUI_NOTIFICATION_PART_CONTENT);
    cui_id close = part(app, note, CUI_NOTIFICATION_PART_CLOSE);
    cui_bridge_notification_v1 event;
    const uint32_t explicit_close = CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1;

    assert(cui_bridge_notification_set_close_activation_v1(app, root, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_notification_set_close_activation_v1(app, note, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    reopen(app, note);
    tap(app, close, CUI_POINTER_MOUSE);
    step(app);
    assert(!open(app, note) && poll_typed(app, &event) == CUI_BRIDGE_EMPTY);
    step(app);
    expect_completion(app, note, explicit_close);

    assert(cui_bridge_notification_set_close_activation_v1(app, note, 1) == CUI_BRIDGE_OK);
    reopen(app, note);
    tap(app, body, CUI_POINTER_TOUCH);
    step(app);
    uint64_t frame = expect_activation(app, note, CUI_BRIDGE_NOTIFICATION_ACTIVATE_CARD_V1, 1,
                                       CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    assert(!open(app, note) && poll_typed(app, &event) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(expect_completion(app, note, explicit_close) > frame);

    reopen(app, note);
    cui_focus(app->ui, close);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    frame = expect_activation(app, note, CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1, 1,
                              CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    step(app);
    assert(expect_completion(app, note, explicit_close) > frame);

    /* Both observers see their own accepted inputs and keep the card-before-close order. */
    reopen(app, note);
    cui_id card = part(app, note, CUI_NOTIFICATION_PART_CARD);
    assert(cui_queue_accessibility_action(app->ui, close, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, card, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(app->ui, card, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    frame = expect_activation(app, note, CUI_BRIDGE_NOTIFICATION_ACTIVATE_CARD_V1, 2, 0, 0);
    assert(expect_activation(app, note, CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1, 1,
                             CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0) == frame);
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(expect_completion(app, note, explicit_close) > frame);

    /* A legacy poll still returns one card Click and one completed Close. */
    reopen(app, note);
    tap(app, close, CUI_POINTER_MOUSE);
    tap(app, body, CUI_POINTER_MOUSE);
    step(app);
    step(app);
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof event, &event, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_bridge_poll_notification_v1(app, sizeof event, &event, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE);
    assert(event.payload.surface_result == CUI_BRIDGE_SURFACE_CLOSED);
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_notification_set_auto_hide_v1(app, note, 1) == CUI_BRIDGE_OK);
    cui_focus(app->ui, 0);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 0, .y = 0}));
    reopen(app, note);
    for (int i = 0; i < 6; ++i)
        assert(cui_bridge_step(app, 1) == CUI_BRIDGE_OK);
    expect_completion(app, note, CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1);
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);

    reopen(app, note);
    assert(cui_bridge_set_open(app, note, 0) == CUI_BRIDGE_OK);
    step(app);
    expect_completion(app, note, explicit_close);
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);

    reopen(app, note);
    tap(app, close, CUI_POINTER_MOUSE);
    step(app);
    assert(cui_bridge_node_remove(app, note) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_notification_set_close_activation_v1(app, note, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void notification_activation_capacity(void) {
    cui_bridge_app *app = create_with_queue(6, 1);
    assert(cui_bridge_set_responsive_notifications_v1(app, 1) == CUI_BRIDGE_OK);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node note = add(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Report ready");
    cui_bridge_node action;
    assert(cui_bridge_notification_action_create_v1(app, note, "review", &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Review") == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_set_close_activation_v1(app, note, 1) == CUI_BRIDGE_OK);
    reopen(app, note);
    tap(app, id(app, action), CUI_POINTER_MOUSE);
    step(app);
    tap(app, part(app, note, CUI_NOTIFICATION_PART_CLOSE), CUI_POINTER_MOUSE);
    assert(cui_bridge_step(app, .4f) == CUI_BRIDGE_CAPACITY);
    assert(!open(app, note));
    expect_event(app, action, CUI_BRIDGE_EVENT_CLICK);
    step(app);
    expect_completion(app, note, CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1);
    cui_bridge_notification_v1 event;
    assert(poll_typed(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

int main(void) {
    notification_scoped_type(false);
    notification_scoped_type(true);
    ownership();
    auto_hide();
    typed_notification_events();
    notification_activation_capacity();
    render_and_dispatch(false);
    render_and_dispatch(true);
    slot_ownership();
    render_slots();
    expanded_slot_content();
    status_severities();
    notification_text_view(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    notification_text_view(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    notification_slider(CUI_BRIDGE_NOTIFICATION_BODY_V1, true);
    notification_slider(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, false);
    notification_input_group(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    notification_input_group(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    notification_number_input(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    notification_number_input(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    notification_edit_fields(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    notification_edit_fields(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    notification_scalar_slider();
    notification_radios(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    notification_radios(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    notification_choices();
    notification_menu();
    notification_dropdown();
    notification_date_picker();
    notification_date_time_picker();
    card_shadows(false);
    card_shadows(true);
    hidden_card_shadow();
    card_surface(false);
    card_surface(true);
    close_surface();
    legacy_close_surface();
    return 0;
}
