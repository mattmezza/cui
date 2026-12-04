/* SPDX-License-Identifier: MIT */
#include "../../src/bridge/cui_bridge_internal.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t writes, bytes;
    char prefix[32];
    bool denied;
} mock_clipboard;

static bool write_text(void *user, cui_str text) {
    mock_clipboard *mock = user;
    mock->writes++;
    mock->bytes = text.length;
    size_t n = text.length < sizeof(mock->prefix) ? text.length : sizeof(mock->prefix) - 1;
    memcpy(mock->prefix, text.data, n);
    mock->prefix[n] = 0;
    return !mock->denied;
}

static cui_bridge_app *create(uint32_t max_events, mock_clipboard *mock) {
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof(options),
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 300,
                                        .max_events = max_events};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    if (mock)
        app->edit_clipboard = (cui_platform){
            .capabilities = CUI_PLATFORM_CLIPBOARD, .user = mock, .clipboard_set = write_text};
    return app;
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app, float delta) {
    assert(cui_bridge_step(app, delta) == CUI_BRIDGE_OK);
}

static void expire_feedback(cui_bridge_app *app) {
    step(app, 1);
    step(app, 1);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    assert(rect.width > 0 && rect.height > 0);
    return rect;
}

static void press(cui_bridge_app *app, cui_bridge_node node) {
    const cui_bridge_rect rect = bounds(app, node);
    const float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void activate(cui_bridge_app *app, cui_bridge_node node) {
    assert(cui_queue_accessibility_action(app->ui, app->nodes[node.slot].id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
}

static void assert_inactive(cui_bridge_app *app, cui_bridge_node node) {
    assert(!cui_accessibility_action_supported(app->ui, app->nodes[node.slot].id,
                                               CUI_ACCESSIBILITY_ACTIVATE));
}

static cui_bridge_status poll(cui_bridge_app *app, uint64_t mask,
                              cui_bridge_collection_notification_v1 *value) {
    char text[1] = {1};
    uint32_t required_text, required_selection;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        app, sizeof(*value), mask, value, text, sizeof text, &required_text, NULL, 0,
        &required_selection, NULL);
    if (status == CUI_BRIDGE_OK)
        assert(!text[0] && required_text == 1 && required_selection == 0);
    return status;
}

static void empty(cui_bridge_app *app) {
    cui_bridge_collection_notification_v1 value;
    assert(poll(app, CUI_BRIDGE_COLLECTION_CLIPBOARD_V2, &value) == CUI_BRIDGE_EMPTY);
}

static void result(cui_bridge_app *app, cui_bridge_node node, uint32_t status, uint32_t bytes,
                   uint32_t source, uint32_t index) {
    cui_bridge_collection_notification_v1 value;
    assert(poll(app, CUI_BRIDGE_COLLECTION_CLIPBOARD_V2, &value) == CUI_BRIDGE_OK);
    const cui_bridge_notification_v1 *n = &value.notification;
    assert(n->node.slot == node.slot && n->node.generation == node.generation);
    assert(n->node_kind == CUI_BRIDGE_CLIPBOARD && n->payload_kind == CUI_BRIDGE_PAYLOAD_CLIPBOARD);
    assert(n->frame_sequence == app->last_core_frame && n->flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    assert(n->kind == (status == CUI_BRIDGE_CLIPBOARD_COPIED_V1 ? CUI_BRIDGE_NOTIFY_COMMIT
                                                                : CUI_BRIDGE_NOTIFY_LIFECYCLE));
    assert(n->text_length == 0 && n->legacy.text_length == 0 && n->legacy.value == 0);
    const cui_bridge_clipboard_notice_v1 notice = n->payload.clipboard;
    assert(notice.status == status && notice.bytes == bytes);
    assert(notice.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(notice.source == source && notice.event_index == index);
}

static void test_copy(void) {
    mock_clipboard host = {0};
    cui_bridge_app *app = create(8, &host);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace");
    cui_bridge_node preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "preview");
    cui_bridge_node copy = add(app, root, CUI_BRIDGE_CLIPBOARD, "copy");
    assert(cui_bridge_set_text(app, preview, "Workspace preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, preview, -1, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, copy, "Copy workspace link") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_value_v1(app, root, "wrong node") == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_clipboard_set_capture_v1(app, copy, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app, 0);
    float height = bounds(app, copy).height;
    const float original_preview_height = bounds(app, preview).height;
    assert(bounds(app, copy).y + height == app->height - 16);
    assert_inactive(app, copy);
    press(app, copy);
    step(app, 0);
    assert(host.writes == 0);
    assert(cui_bridge_set_design_size(app, copy, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, copy, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    step(app, 0);
    assert(bounds(app, copy).height > height);
    assert(bounds(app, preview).height < original_preview_height);
    assert(bounds(app, copy).y + bounds(app, copy).height == app->height - 16);

    assert(cui_bridge_clipboard_set_value_v1(app, copy, "initial") == CUI_BRIDGE_OK);
    step(app, 0);
    press(app, copy);
    app->width = 260;
    app->height = 360;
    step(app, 0);
    assert(host.writes == 1 && !strcmp(host.prefix, "initial"));
    assert(bounds(app, preview).width == 228);
    assert(bounds(app, copy).y + bounds(app, copy).height == app->height - 16);
    empty(app); /* Capturing results is opt-in. */
    assert(cui_bridge_clipboard_set_capture_v1(app, copy, 1) == CUI_BRIDGE_OK);
    press(app, copy);
    step(app, 0);
    assert(host.writes == 1 && cui_get_redraw_schedule(app->ui).delay_seconds > 0);
    empty(app);

    expire_feedback(app);
    char value[] = "workspace/\xc3\xa9t\xc3\xa9";
    assert(cui_bridge_clipboard_set_value_v1(app, copy, value) == CUI_BRIDGE_OK);
    value[0] = 'X';
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "\xff") == CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app, 0);
    result(app, copy, CUI_BRIDGE_CLIPBOARD_COPIED_V1, sizeof(value) - 1,
           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(host.writes == 2 && !strcmp(host.prefix, "workspace/\xc3\xa9t\xc3\xa9"));
    empty(app);

    expire_feedback(app);
    assert(cui_bridge_set_disabled(app, copy, 1) == CUI_BRIDGE_OK);
    step(app, 0);
    assert_inactive(app, copy);
    press(app, copy);
    step(app, 0);
    assert(host.writes == 2);
    empty(app);
    assert(cui_bridge_set_disabled(app, copy, 0) == CUI_BRIDGE_OK);
    step(app, 0);

    char *large = malloc(CUI_CLIPBOARD_MAX_BYTES + 2);
    assert(large);
    memset(large, 'a', CUI_CLIPBOARD_MAX_BYTES + 1);
    large[CUI_CLIPBOARD_MAX_BYTES + 1] = 0;
    assert(cui_bridge_clipboard_set_value_v1(app, copy, large) == CUI_BRIDGE_CAPACITY);
    large[CUI_CLIPBOARD_MAX_BYTES] = 0;
    assert(cui_bridge_clipboard_set_value_v1(app, copy, large) == CUI_BRIDGE_OK);
    free(large);
    press(app, copy);
    step(app, 0);
    result(app, copy, CUI_BRIDGE_CLIPBOARD_COPIED_V1, CUI_CLIPBOARD_MAX_BYTES,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    assert(host.writes == 3 && host.bytes == CUI_CLIPBOARD_MAX_BYTES);

    expire_feedback(app);
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "") == CUI_BRIDGE_OK);
    activate(app, copy);
    step(app, 0);
    assert(host.writes == 4 && host.bytes == 0);
    assert(cui_bridge_node_remove(app, copy) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = add(app, root, CUI_BRIDGE_CLIPBOARD, "replacement");
    assert(replacement.slot == copy.slot && replacement.generation != copy.generation);
    empty(app);
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "stale") == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_failures(void) {
    mock_clipboard host = {.denied = true};
    cui_bridge_app *app = create(1, &host);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node button = add(app, root, CUI_BRIDGE_BUTTON, "button");
    cui_bridge_node copy = add(app, root, CUI_BRIDGE_CLIPBOARD, "copy");
    assert(cui_bridge_set_text(app, button, "Continue") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "link") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_capture_v1(app, copy, 1) == CUI_BRIDGE_OK);
    step(app, 0);
    activate(app, copy);
    step(app, 0);
    result(app, copy, CUI_BRIDGE_CLIPBOARD_DENIED_V1, 4,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);

    app->edit_clipboard = (cui_platform){0};
    activate(app, copy);
    step(app, 0);
    result(app, copy, CUI_BRIDGE_CLIPBOARD_UNAVAILABLE_V1, 0,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(host.writes == 1);

    activate(app, copy);
    step(app, 0);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_EMPTY);
    activate(app, copy);
    step(app, 0);
    cui_bridge_collection_notification_v1 ignored;
    assert(poll(app, 0, &ignored) == CUI_BRIDGE_EMPTY);

    host.denied = false;
    app->edit_clipboard = (cui_platform){
        .capabilities = CUI_PLATFORM_CLIPBOARD, .user = &host, .clipboard_set = write_text};
    activate(app, button);
    activate(app, copy);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_CAPACITY);
    assert(host.writes == 2 && !strcmp(host.prefix, "link"));
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_OK && legacy.node.slot == button.slot);
    assert(cui_get_redraw_schedule(app->ui).delay_seconds > 0);
    empty(app);
    cui_bridge_destroy(app);
}

static void test_notification(void) {
    mock_clipboard host = {0};
    cui_bridge_app *app = create(8, &host);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "card");
    cui_bridge_node actions;
    assert(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1,
                                                  "actions", &actions) == CUI_BRIDGE_OK);
    cui_bridge_node copy = add(app, actions, CUI_BRIDGE_CLIPBOARD, "copy-reference");
    assert(cui_bridge_set_text(app, copy, "Copy reference") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_value_v1(app, copy, "ABC-42") == CUI_BRIDGE_OK);
    assert(cui_bridge_clipboard_set_capture_v1(app, copy, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    step(app, .4f);
    step(app, .4f);
    press(app, copy);
    step(app, 0);
    result(app, copy, CUI_BRIDGE_CLIPBOARD_COPIED_V1, 6, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
           1);
    assert(host.writes == 1 && !strcmp(host.prefix, "ABC-42"));
    uint32_t open = 0;
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && open);
    empty(app);
    expire_feedback(app);
    assert(cui_bridge_set_disabled(app, actions, 1) == CUI_BRIDGE_OK);
    step(app, 0);
    assert_inactive(app, copy);
    assert(host.writes == 1);
    empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    assert(cui_bridge_collection_notification_payloads_v2() & CUI_BRIDGE_COLLECTION_CLIPBOARD_V2);
    test_copy();
    test_failures();
    test_notification();
    return 0;
}
