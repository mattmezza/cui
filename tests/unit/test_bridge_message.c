/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include "cui/cui_software.h"
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cui_draw_list draw;
static bool fail_allocation;
static unsigned allocations_until_failure;

static cui_draw_list capture_frame(cui_context *ui) {
    draw = cui_end_frame(ui);
    return draw;
}

static void *checked_malloc(size_t size) {
    if (fail_allocation || (allocations_until_failure && !--allocations_until_failure)) {
        fail_allocation = false;
        return NULL;
    }
    return malloc(size);
}

#define CUI_BRIDGE_BUILD 1
#define cui_end_frame capture_frame
#define malloc checked_malloc
#include "../../src/bridge/cui_bridge.c"
#undef malloc
#undef cui_end_frame

static cui_bridge_app *create_with_limits(uint32_t max_nodes, uint32_t max_events) {
    cui_bridge_status status;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .width = 640,
        .height = 640,
        .max_nodes = max_nodes,
        .max_events = max_events,
    };
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(status == CUI_BRIDGE_OK && app);
    return app;
}

static cui_bridge_app *create_with_event_limit(uint32_t max_events) {
    return create_with_limits(96, max_events);
}

static cui_bridge_app *create(void) {
    return create_with_event_limit(0);
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (text)
        assert(cui_bridge_set_text(app, node, text) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_node slot(cui_bridge_app *app, cui_bridge_node message, uint32_t role,
                            const char *key) {
    cui_bridge_node container;
    assert(cui_bridge_message_slot_create_v1(app, message, role, key, &container) == CUI_BRIDGE_OK);
    return container;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect box;
    assert(cui_bridge_node_bounds(app, node, &box) == CUI_BRIDGE_OK);
    assert(box.width > 0 && box.height > 0);
    return box;
}

static const cui_draw_command *text(const char *value) {
    const size_t size = strlen(value);
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *command = &draw.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == size &&
            memcmp(command->text.data, value, size) == 0)
            return command;
    }
    return NULL;
}

static bool same_color(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static unsigned clicks(cui_bridge_app *app, cui_bridge_node button, cui_bridge_node scroller) {
    unsigned count = 0;
    cui_bridge_event_ex event;
    cui_bridge_status status;
    uint32_t required;
    char payload[128];
    while ((status = cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type == CUI_BRIDGE_EVENT_CLICK) {
            assert(event.node.slot == button.slot && event.node.generation == button.generation);
            ++count;
        } else {
            assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == scroller.slot);
        }
    }
    assert(status == CUI_BRIDGE_EMPTY);
    return count;
}

static void click(cui_bridge_app *app, cui_bridge_node node) {
    const cui_bridge_rect box = bounds(app, node);
    float x = box.x + box.width / 2, y = box.y + box.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static void test_slots_and_events(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node standalone =
        add(app, root, CUI_BRIDGE_MESSAGE, "standalone", "Standalone update");
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "messages", NULL);
    assert(cui_bridge_set_visual_size(app, scroller, 460, 340) == CUI_BRIDGE_OK);
    add(app, scroller, CUI_BRIDGE_ITEM, "old", "Legacy conversation item");
    const cui_bridge_node message = add(app, scroller, CUI_BRIDGE_MESSAGE, "draft", "Draft ready");
    assert(cui_bridge_set_detail_text(app, message, "Fallback sender") == CUI_BRIDGE_OK);

    cui_bridge_node invalid = {99, 7};
    assert(cui_bridge_node_create(app, message, CUI_BRIDGE_BUTTON, "rejected", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_slot_create_v1(app, scroller, CUI_BRIDGE_MESSAGE_BODY_V1, "wrong",
                                             &invalid) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_slot_create_v1(app, message, 0, "wrong", &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(invalid.slot == 99 && invalid.generation == 7);

    const cui_bridge_node footer = slot(app, message, CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    const cui_bridge_node button = add(app, footer, CUI_BRIDGE_BUTTON, "review", "Review draft");
    const cui_bridge_node avatar_slot = slot(app, message, CUI_BRIDGE_MESSAGE_AVATAR_V1, "photo");
    const cui_bridge_node avatar =
        add(app, avatar_slot, CUI_BRIDGE_AVATAR, "author", "Alex Morgan");
    const cui_bridge_node header = slot(app, message, CUI_BRIDGE_MESSAGE_HEADER_V1, "metadata");
    add(app, header, CUI_BRIDGE_LABEL, "timestamp", "Alex Morgan at 09:30");
    const cui_bridge_node body = slot(app, message, CUI_BRIDGE_MESSAGE_BODY_V1, "content");
    const cui_bridge_node caption = add(app, body, CUI_BRIDGE_LABEL, "subject", "Notes attached");
    assert(cui_bridge_message_slot_create_v1(app, message, CUI_BRIDGE_MESSAGE_BODY_V1, "duplicate",
                                             &invalid) == CUI_BRIDGE_INVALID_STATE);

    cui_bridge_message_style_v1 style = {
        .flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1,
        .alignment = CUI_BRIDGE_MESSAGE_END_V1,
        .body = CUI_BRIDGE_MESSAGE_FILLED_V1,
        .header_inset = CUI_BRIDGE_MESSAGE_INSET_OFF_V1,
        .max_body_width = 204,
        .avatar_width = 48,
    };
    fail_allocation = true;
    assert(cui_bridge_message_set_style_v1(app, message, sizeof style, &style) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(cui_bridge_message_set_style_v1(app, message, sizeof style, &style) == CUI_BRIDGE_OK);
    style.alignment = CUI_BRIDGE_MESSAGE_START_V1;
    style.avatar_width = NAN;
    assert(cui_bridge_message_set_style_v1(app, message, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    step(app);
    step(app);
    assert(text("Standalone update") && text("Legacy conversation item"));
    assert(bounds(app, standalone).width == 300);
    assert(!text("Fallback sender") && !text("Draft ready"));
    const cui_draw_command *body_paint = text("Notes attached");
    const cui_draw_command *header_paint = text("Alex Morgan at 09:30");
    assert(body_paint && same_color(body_paint->color, app->theme.on_primary));
    assert(header_paint && same_color(header_paint->color, app->theme.muted));
    cui_bridge_rect message_box = bounds(app, message);
    cui_bridge_rect avatar_box = bounds(app, avatar);
    cui_bridge_rect body_box = bounds(app, caption);
    assert(avatar_box.x >= body_box.x + body_box.width);
    assert(body_box.x >= message_box.x + message_box.width - 204 - 56);
    assert(bounds(app, footer).y >= body_box.y + body_box.height);

    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    bool passive_item = false;
    for (size_t i = 0; i < count; ++i) {
        if (semantics[i].id == app->nodes[message.slot].id) {
            assert(semantics[i].role == CUI_ROLE_LISTITEM);
            assert(semantics[i].name.length == strlen("Draft ready"));
            passive_item = true;
        }
    }
    assert(passive_item && !clicks(app, button, scroller));

    click(app, button);
    assert(clicks(app, button, scroller) == 1);
    cui_focus(app->ui, app->nodes[button.slot].id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(clicks(app, button, scroller) == 1);

    assert(cui_bridge_set_visual_size(app, scroller, 320, 340) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect narrow_message = bounds(app, message);
    cui_bridge_rect narrow_caption = bounds(app, caption);
    assert(narrow_message.width < message_box.width);
    assert(narrow_caption.x >= narrow_message.x);
    assert(narrow_caption.x + narrow_caption.width <= narrow_message.x + narrow_message.width);

    assert(cui_bridge_set_disabled(app, message, 1) == CUI_BRIDGE_OK);
    click(app, button);
    assert(!clicks(app, button, scroller));
    assert(cui_bridge_set_disabled(app, message, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_set_style_v1(app, message, 0, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, avatar).x < bounds(app, caption).x);
    assert(cui_bridge_node_remove(app, body) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, header) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    step(app);
    assert(text("Fallback sender") && text("Draft ready") && !text("Review draft"));
    assert(cui_bridge_set_text(app, button, "stale") == CUI_BRIDGE_STALE_HANDLE);
    assert(!clicks(app, button, scroller));
    cui_bridge_destroy(app);
}

static void test_scoped_message_typography(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node message = add(app, root, CUI_BRIDGE_MESSAGE, "message", "Message");
    assert(cui_bridge_set_detail_text(app, message, "Avery") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .family = 7,
        .font_size = 21,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .color_rgba = 0x345678ff};
    for (unsigned pass = 0; pass < 2; ++pass) {
        assert(cui_bridge_set_text_defaults_v2(app, root, pass ? NULL : &type) == CUI_BRIDGE_OK);
        step(app);
        const cui_draw_command *body = text("Message"), *author = text("Avery");
        assert(body && author);
        assert(body->text_style.family == (pass ? 0 : 7));
        assert(body->text_style.weight == (pass ? CUI_TEXT_WEIGHT_NORMAL : CUI_TEXT_WEIGHT_BOLD));
        assert(author->text_style.family == body->text_style.family);
        assert(pass ? body->font_size < 21 : body->font_size == 21 && author->font_size == 18);
        assert(!memcmp(&body->color, &app->theme.on_primary, sizeof body->color));
        assert(!memcmp(&author->color, &app->theme.muted, sizeof author->color));
    }
    cui_bridge_destroy(app);
}

static void test_responsive_conversation(bool scrollable) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node row = add(app, root, CUI_BRIDGE_ROW, "review", NULL);
    assert(cui_bridge_set_visual_size(app, row, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    const cui_bridge_node doc = add(app, row, CUI_BRIDGE_TEXT_VIEW, "notes",
                                    "Review the release checklist and confirm each step before "
                                    "sharing the changes with the rest of the workspace.");
    assert(cui_bridge_set_visual_size(app, doc, -1, 92) == CUI_BRIDGE_OK);
    const char message_text[] = "Review the draft before Friday.";
    const cui_bridge_node pane =
        add(app, row, scrollable ? CUI_BRIDGE_MESSAGE_SCROLLER : CUI_BRIDGE_MESSAGE, "conversation",
            scrollable ? NULL : message_text);
    const cui_bridge_node message =
        scrollable ? add(app, pane, CUI_BRIDGE_MESSAGE, "reply", message_text) : pane;
    const cui_bridge_node footer = slot(app, message, CUI_BRIDGE_MESSAGE_FOOTER_V1, "footer");
    const cui_bridge_node review = add(app, footer, CUI_BRIDGE_BUTTON, "approve", "Approve");
    const cui_text_view_state *reading = &app->nodes[doc.slot].text_view->state;

    step(app);
    const float default_width = scrollable ? 320 : 300;
    assert(bounds(app, pane).width == default_width);
    assert(reading->viewport.w == 640 - 32 - 12 - default_width);
    assert(bounds(app, doc).width == reading->viewport.w);
    assert(bounds(app, message).height > bounds(app, review).height);
    clicks(app, review, pane);

    const float height = scrollable ? 200 : 0;
    assert(cui_bridge_set_visual_size(app, pane, 276, height) == CUI_BRIDGE_OK);
    app->width = 580;
    step(app);
    assert(bounds(app, pane).width == 276 && reading->viewport.w == 260);
    clicks(app, review, pane);

    assert(cui_bridge_set_visual_size(app, pane, -1, height) == CUI_BRIDGE_OK);
    app->width = 640;
    step(app);
    assert(bounds(app, pane).width == 298 && reading->viewport.w == 298);
    const cui_bridge_rect wide_message = bounds(app, message), button = bounds(app, review);
    const float x = button.x + button.width / 2, y = button.y + button.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    app->width = 358;
    step(app);
    const cui_bridge_rect narrow = bounds(app, pane);
    assert(narrow.width == 157 && reading->viewport.w == 157);
    assert(narrow.x == bounds(app, doc).x + 157 + 12);
    assert(bounds(app, message).height > wide_message.height);
    assert(bounds(app, review).y - bounds(app, message).y > button.y - wide_message.y);
    assert(clicks(app, review, pane) == 1);

    const cui_bridge_rect small_button = bounds(app, review);
    const float small_x = small_button.x + small_button.width / 2;
    const float small_y = small_button.y + small_button.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, small_x, small_y) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(clicks(app, review, pane) == 0);
    app->width = 44;
    step(app);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, pane, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, review, &omitted) == CUI_BRIDGE_INVALID_STATE);
    assert(clicks(app, review, pane) == 0);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, small_x, small_y) == CUI_BRIDGE_OK);
    app->width = 358;
    step(app);
    assert(bounds(app, pane).width == 157 && clicks(app, review, pane) == 0);
    click(app, review);
    assert(clicks(app, review, pane) == 1);

    if (scrollable) {
        /* At this width the default row insets previously left no body width. */
        app->width = 80;
        step(app);
        assert(bounds(app, pane).width == 18 && bounds(app, message).width > 0);
    }
    cui_bridge_destroy(app);
}

static void test_mixed_capacity(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "messages", NULL);
    char key[24];
    cui_bridge_node first = add(app, scroller, CUI_BRIDGE_MESSAGE, "row-0", "row-0");
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    for (unsigned i = 1; i < BRIDGE_MESSAGE_ROWS; ++i) {
        snprintf(key, sizeof key, "row-%u", i);
        add(app, scroller, i % 2 ? CUI_BRIDGE_MESSAGE : CUI_BRIDGE_ITEM, key, key);
    }
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, scroller, CUI_BRIDGE_MESSAGE, "extra", &node) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_create(app, scroller, CUI_BRIDGE_ITEM, "extra", &node) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_create(app, scroller, CUI_BRIDGE_BUTTON, "invalid", &node) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, first, CUI_BRIDGE_ITEM, "extra",
                                                     &node) == CUI_BRIDGE_CAPACITY);
    step(app);
    cui_bridge_destroy(app);
}

static void settle(cui_bridge_app *app) {
    step(app);
    step(app);
    step(app);
}

static void test_touch_scroll_handoff(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node parent = add(app, root, CUI_BRIDGE_SCROLLABLE, "outer", NULL);
    assert(cui_bridge_set_visual_size(app, parent, 420, 260) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, parent, 380, 620) == CUI_BRIDGE_OK);
    const cui_bridge_node log = add(app, parent, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    assert(cui_bridge_set_visual_size(app, log, 340, 190) == CUI_BRIDGE_OK);
    const cui_bridge_message_jump_v1 jump = {.flags = CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1};
    assert(cui_bridge_message_scroller_configure_jump_v1(app, log, sizeof jump, &jump) ==
           CUI_BRIDGE_OK);
    for (size_t i = 0; i < 5; ++i) {
        char key[16];
        snprintf(key, sizeof key, "history-%zu", i);
        add(app, log, CUI_BRIDGE_ITEM, key, "Previous update");
    }
    const cui_bridge_node latest = add(app, log, CUI_BRIDGE_MESSAGE, "latest", "Latest update");
    const cui_bridge_message_style_v1 message = {.flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1};
    assert(cui_bridge_message_set_style_v1(app, latest, sizeof message, &message) == CUI_BRIDGE_OK);
    const cui_bridge_node footer = slot(app, latest, CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    const cui_bridge_node review = add(app, footer, CUI_BRIDGE_BUTTON, "review", "Review update");
    settle(app);
    double maximum;
    assert(cui_bridge_get_value(app, log, &maximum) == CUI_BRIDGE_OK && maximum > 12);
    assert(cui_bridge_set_value(app, log, maximum - 12) == CUI_BRIDGE_OK);
    settle(app);
    double offset;
    assert(cui_bridge_get_value(app, log, &offset) == CUI_BRIDGE_OK && offset == maximum - 12);
    const cui_bridge_rect log_box = bounds(app, log);
    const cui_bridge_rect review_box = bounds(app, review);
    const cui_id review_id = app->nodes[review.slot].id;
    cui_event touch = {
        .type = CUI_EVENT_POINTER_DOWN,
        .pointer_type = CUI_POINTER_TOUCH,
        .pointer_id = 7,
        .x = review_box.x + review_box.width / 2,
        .y = fminf(review_box.y + review_box.height / 2, log_box.y + log_box.height - 2)};
    assert(touch.y > review_box.y);
    assert(cui_queue_event(app->ui, touch));
    step(app);
    assert(cui_pressed(app->ui, review_id));
    assert(!clicks(app, review, log));

    touch.type = CUI_EVENT_POINTER_MOVE;
    touch.y -= 16;
    assert(cui_queue_event(app->ui, touch));
    touch.y -= 12;
    assert(cui_queue_event(app->ui, touch));
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, touch));
    step(app);
    assert(cui_bridge_get_value(app, log, &offset) == CUI_BRIDGE_OK && offset == maximum);
    assert(cui_bridge_get_value(app, parent, &offset) == CUI_BRIDGE_OK && offset == 12);
    assert(!cui_pressed(app->ui, review_id));
    cui_bridge_event_ex event;
    cui_bridge_status status;
    uint32_t needed;
    char payload[32];
    size_t changes = 0;
    while ((status = cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &needed)) ==
           CUI_BRIDGE_OK) {
        assert(event.type == CUI_BRIDGE_EVENT_CHANGE &&
               (event.node.slot == log.slot || event.node.slot == parent.slot));
        ++changes;
    }
    assert(status == CUI_BRIDGE_EMPTY && changes == 2);

    const cui_bridge_rect updated = bounds(app, review);
    touch.type = CUI_EVENT_POINTER_DOWN;
    ++touch.pointer_id;
    touch.x = updated.x + updated.width / 2;
    touch.y = updated.y + updated.height / 2;
    assert(cui_queue_event(app->ui, touch));
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, touch));
    step(app);
    assert(clicks(app, review, log) == 1);
    assert(cui_bridge_node_remove(app, parent) == CUI_BRIDGE_OK);
    assert(!app->nodes[latest.slot].message_style && !app->nodes[log.slot].message_jump);
    cui_bridge_destroy(app);
}

static void test_responsive_scroller_retires_drag(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node history = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    assert(cui_bridge_set_visual_size(app, history, -1, 112) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 skin = {.struct_size = sizeof skin,
                                                .schema_version = 1,
                                                .visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, history, &skin) == CUI_BRIDGE_OK);
    const cui_bridge_node first = add(app, history, CUI_BRIDGE_ITEM, "first", "First message");
    for (unsigned i = 0; i < 12; ++i) {
        char key[16];
        snprintf(key, sizeof key, "message-%u", i);
        add(app, history, CUI_BRIDGE_ITEM, key, key);
    }
    assert(cui_bridge_message_scroller_scroll_to_v1(app, history, first) == CUI_BRIDGE_OK);
    settle(app);
    const cui_id scroller = app->nodes[history.slot].id;
    const cui_id bar = cui_scrollbar_id(scroller, true);
    assert(bounds(app, history).width == 608);
    const cui_rect track = cui_bounds(app->ui, bar);
    assert(track.w > 0 && track.h == 112);
    double before;
    assert(cui_bridge_get_value(app, history, &before) == CUI_BRIDGE_OK && before < 12);
    const float x = track.x + track.w / 2, y = track.y + 5;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pressed(app->ui, bar));
    clicks(app, first, history);

    app->width = 32;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y + 45) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_pressed(app->ui, bar) && cui_bounds(app->ui, bar).w == 0);
    double after;
    assert(cui_bridge_get_value(app, history, &after) == CUI_BRIDGE_OK && after == before);
    assert(clicks(app, first, history) == 0);

    app->width = 640;
    step(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y + 80) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_pressed(app->ui, bar) && cui_bounds(app->ui, bar).w == track.w);
    assert(cui_bridge_get_value(app, history, &after) == CUI_BRIDGE_OK && after == before);
    uint32_t following;
    assert(cui_bridge_message_scroller_get_following_v1(app, history, &following) ==
               CUI_BRIDGE_OK &&
           following == 0);
    assert(clicks(app, first, history) == 0);

    const cui_bridge_rect pane = bounds(app, history);
    assert(cui_bridge_queue_scroll(app, pane.x + 24, pane.y + 24, 0, -1) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_get_value(app, history, &after) == CUI_BRIDGE_OK && after > before);
    assert(clicks(app, first, history) == 0);
    cui_bridge_destroy(app);
}

static void test_row_anchor(bool enable_anchor_edits) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "messages", NULL);
    assert(cui_bridge_set_visual_size(app, scroller, 440, 240) == CUI_BRIDGE_OK);
    cui_bridge_node rows[16];
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Conversation row %u", i);
        rows[i] = add(app, scroller, i % 2 ? CUI_BRIDGE_ITEM : CUI_BRIDGE_MESSAGE, label, label);
    }
    const cui_bridge_node actions = slot(app, rows[6], CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    const cui_bridge_node review = add(app, actions, CUI_BRIDGE_BUTTON, "review", "Review");
    cui_bridge_node_record *model = &app->nodes[scroller.slot];

    if (!enable_anchor_edits) {
        assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[1], rows[0]) ==
               CUI_BRIDGE_INVALID_STATE);
        settle(app);
        assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) ==
               CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_set_value(app, scroller, 350) == CUI_BRIDGE_OK);
        settle(app);
        assert(!cui_message_scroller_following(model->message_scroller));
        assert(cui_bridge_node_remove(app, rows[0]) == CUI_BRIDGE_OK);
        step(app);
        assert(cui_message_scroller_following(model->message_scroller));
        cui_bridge_destroy(app);
        return;
    }

    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, rows[6]) == CUI_BRIDGE_OK);
    settle(app);
    assert(fabsf(bounds(app, rows[6]).y - bounds(app, scroller).y) < 0.1f);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, review) ==
           CUI_BRIDGE_INVALID_STATE);
    double scroll;
    assert(cui_bridge_get_value(app, scroller, &scroll) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, scroller, scroll + 7.5) == CUI_BRIDGE_OK);
    settle(app);
    const float anchor_y = bounds(app, rows[6]).y;
    const cui_id anchor = cui_message_scroller_row_id(model->id, model->message_scroller, 6);
    const cui_id successor = cui_message_scroller_row_id(model->id, model->message_scroller, 7);
    const cui_id button_id = app->nodes[review.slot].id;
    cui_focus(app->ui, button_id);
    assert(!clicks(app, review, scroller));

    cui_bridge_node earlier = {0};
    fail_allocation = true;
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, rows[0], CUI_BRIDGE_MESSAGE,
                                                     "history",
                                                     &earlier) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(earlier.slot == 0 && cui_message_scroller_count(model->message_scroller) == 16);
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, review, CUI_BRIDGE_MESSAGE,
                                                     "history",
                                                     &earlier) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, rows[0], CUI_BRIDGE_MESSAGE,
                                                     "history", &earlier) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, earlier, "Earlier messages") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, earlier, "Earlier today") == CUI_BRIDGE_OK);
    cui_bridge_event_ex event;
    char payload[128];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
    step(app);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == scroller.slot);
    assert(cui_bridge_get_value(app, scroller, &scroll) == CUI_BRIDGE_OK && scroll == event.value);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
    settle(app);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, 7) == anchor);
    assert(fabsf(bounds(app, rows[6]).y - anchor_y) < 0.1f);

    assert(cui_bridge_node_remove(app, rows[2]) == CUI_BRIDGE_OK);
    cui_bridge_node inserted;
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, rows[9], CUI_BRIDGE_ITEM,
                                                     "middle", &inserted) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, inserted, "An additional message") == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_insert_row_v1(app, scroller, rows[2], CUI_BRIDGE_ITEM,
                                                     "stale", &earlier) == CUI_BRIDGE_STALE_HANDLE);
    settle(app);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, 6) == anchor);
    assert(fabsf(bounds(app, rows[6]).y - anchor_y) < 0.1f);
    assert(cui_focused(app->ui) == button_id);
    assert(!clicks(app, review, scroller));

    assert(cui_bridge_node_remove(app, rows[6]) == CUI_BRIDGE_OK);
    settle(app);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, 6) == successor);
    assert(fabsf(bounds(app, rows[7]).y - anchor_y) < 0.1f);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, rows[6]) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, (cui_bridge_node){0}) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node tail = add(app, scroller, CUI_BRIDGE_MESSAGE, "new", "New tail message");
    settle(app);
    assert(cui_message_scroller_following(model->message_scroller));
    const cui_bridge_rect viewport = bounds(app, scroller);
    const cui_bridge_rect latest = bounds(app, tail);
    assert(latest.y > viewport.y &&
           fabsf(viewport.y + viewport.height - latest.y - latest.height - 8) < 0.1f);
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_scroll(cui_bridge_app *app, uint64_t mask,
                                     cui_bridge_collection_notification_v1 *event, char *text,
                                     uint32_t capacity, uint32_t *required) {
    uint32_t selection_count;
    return cui_bridge_poll_collection_notification_v2(
        app, sizeof *event, mask, event, text, capacity, required, NULL, 0, &selection_count, NULL);
}

static void test_move_rows(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    cui_bridge_node rows[16];
    const size_t count = sizeof rows / sizeof *rows;
    assert(cui_bridge_set_visual_size(app, scroller, 440, 240) == CUI_BRIDGE_OK);
    for (size_t i = 0; i < count; ++i) {
        char key[24];
        snprintf(key, sizeof key, "message-%zu", i);
        rows[i] = add(app, scroller, i % 2 ? CUI_BRIDGE_ITEM : CUI_BRIDGE_MESSAGE, key, key);
    }
    const cui_bridge_node actions = slot(app, rows[6], CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    const cui_bridge_node button = add(app, actions, CUI_BRIDGE_BUTTON, "approve", "Approve");
    const cui_bridge_node end = {0};
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[15], rows[14]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, rows[6]) == CUI_BRIDGE_OK);
    settle(app);

    double old_scroll;
    assert(cui_bridge_get_value(app, scroller, &old_scroll) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, scroller, old_scroll + 7.5) == CUI_BRIDGE_OK);
    settle(app);
    assert(cui_bridge_get_value(app, scroller, &old_scroll) == CUI_BRIDGE_OK);
    const float anchor_y = bounds(app, rows[6]).y;
    const cui_id button_id = app->nodes[button.slot].id;
    cui_bridge_node_record *model = &app->nodes[scroller.slot];
    const cui_id anchor_id = cui_message_scroller_row_id(model->id, model->message_scroller, 6);
    assert(model->last_child == rows[14].slot);
    assert(!clicks(app, button, scroller));
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);

    cui_focus(app->ui, button_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], rows[4]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], rows[6]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], rows[4]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[14], end) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], button) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6],
                                                   (cui_bridge_node){.generation = 1}) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, 4) == anchor_id);
    cui_bridge_event_ex activation;
    uint32_t required;
    char payload[128];
    assert(cui_bridge_poll_event_ex(app, &activation, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(activation.type == CUI_BRIDGE_EVENT_CLICK && activation.node.slot == button.slot &&
           activation.node.generation == button.generation);
    assert(cui_bridge_poll_event_ex(app, &activation, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
    step(app);
    assert(cui_focused(app->ui) == button_id);
    assert(fabsf(bounds(app, rows[6]).y - anchor_y) < 0.1f);
    assert(bounds(app, rows[4]).y >= bounds(app, rows[6]).y + bounds(app, rows[6]).height);

    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    cui_bridge_collection_notification_v1 event;
    assert(poll_scroll(app, mask, &event, payload, sizeof payload, &required) == CUI_BRIDGE_OK);
    assert(event.notification.node.slot == scroller.slot &&
           event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL);
    cui_bridge_message_scroll_notice_v1 notice = event.notification.payload.message_scroll;
    assert(notice.flags == CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1 &&
           notice.previous_offset == old_scroll && notice.offset < old_scroll &&
           !notice.previous_following && !notice.following);
    assert(poll_scroll(app, mask, &event, payload, sizeof payload, &required) == CUI_BRIDGE_EMPTY);
    click(app, button);
    assert(clicks(app, button, scroller) == 1);

    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, end) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], end) == CUI_BRIDGE_OK);
    assert(model->last_child == rows[6].slot);
    settle(app);
    const cui_bridge_rect viewport = bounds(app, scroller), latest = bounds(app, rows[6]);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, count - 1) == anchor_id);
    assert(cui_message_scroller_following(model->message_scroller));
    assert(fabsf(viewport.y + viewport.height - latest.y - latest.height - 8) < 0.1f);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], rows[0]) ==
           CUI_BRIDGE_OK);
    assert(model->first_child == rows[6].slot && model->last_child == rows[14].slot);
    assert(cui_message_scroller_row_id(model->id, model->message_scroller, 0) == anchor_id);
    const cui_bridge_node foreign =
        add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "other-history", NULL);
    const cui_bridge_node other = add(app, foreign, CUI_BRIDGE_ITEM, "other", "Another thread");
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, other, rows[0]) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], other) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(app, rows[6]) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[6], end) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_message_scroller_move_row_v1(app, scroller, rows[0], rows[6]) ==
           CUI_BRIDGE_STALE_HANDLE);
    const cui_bridge_node new_tail = add(app, scroller, CUI_BRIDGE_ITEM, "new", "New message");
    assert(model->last_child == new_tail.slot &&
           app->nodes[rows[14].slot].next_sibling == new_tail.slot);
    assert(cui_message_scroller_count(model->message_scroller) == count);
    cui_bridge_destroy(app);
}

static void test_splice_history(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node end = {0};
    const uint32_t size = sizeof(cui_bridge_message_scroller_row_v1);
    assert(cui_bridge_set_visual_size(app, scroller, 440, 240) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, end, end, size, NULL, 0,
                                                      NULL) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    cui_bridge_node rows[20];
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        char label[32];
        snprintf(label, sizeof label, "Conversation row %zu", i);
        rows[i] = add(app, scroller, i % 2 ? CUI_BRIDGE_ITEM : CUI_BRIDGE_MESSAGE, label, label);
    }
    const cui_bridge_node actions = slot(app, rows[6], CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    const cui_bridge_node review = add(app, actions, CUI_BRIDGE_BUTTON, "review", "Review");
    const cui_id review_id = app->nodes[review.slot].id;
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, rows[6]) == CUI_BRIDGE_OK);
    settle(app);
    double old_scroll;
    assert(cui_bridge_get_value(app, scroller, &old_scroll) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, scroller, old_scroll + 7.5) == CUI_BRIDGE_OK);
    settle(app);
    assert(cui_bridge_get_value(app, scroller, &old_scroll) == CUI_BRIDGE_OK);
    const float anchor_y = bounds(app, rows[6]).y;
    const cui_bridge_node_record *model = &app->nodes[scroller.slot];
    const cui_id anchor_id = cui_message_scroller_row_id(model->id, model->message_scroller, 6);
    assert(!clicks(app, review, scroller));

    char heading[] = "Archive message";
    const cui_bridge_message_scroller_row_v1 page[] = {
        {.kind = CUI_BRIDGE_ITEM, .key_utf8 = "older", .text_utf8 = "An older item"},
        {.kind = CUI_BRIDGE_MESSAGE,
         .key_utf8 = "archive",
         .text_utf8 = heading,
         .detail_utf8 = "Earlier today"},
    };
    cui_bridge_node additions[2] = {{UINT32_MAX, 42}, {UINT32_MAX, 43}};
    cui_focus(app->ui, review_id);
    const uint64_t next_id = app->next_id;
    allocations_until_failure = 5;
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[4], size, page,
                                                      2, additions) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!allocations_until_failure && app->next_id == next_id);
    assert(additions[0].slot == UINT32_MAX && additions[0].generation == 42 &&
           additions[1].slot == UINT32_MAX && additions[1].generation == 43);
    assert(cui_message_scroller_count(model->message_scroller) == 20 &&
           cui_message_scroller_row_id(model->id, model->message_scroller, 6) == anchor_id);
    assert(bridge_node(app, rows[1]) && bridge_node(app, rows[3]) &&
           cui_focused(app->ui) == review_id);
    step(app);
    assert(fabsf(bounds(app, rows[6]).y - anchor_y) < .1f);
    assert(!clicks(app, review, scroller));

    const cui_bridge_message_scroller_row_v1 duplicate[] = {page[0], page[0]};
    cui_bridge_message_scroller_row_v1 invalid = page[1];
    invalid.key_utf8 = "Conversation row 4";
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[4], size,
                                                      &invalid, 1,
                                                      additions) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[4], size,
                                                      duplicate, 2,
                                                      additions) == CUI_BRIDGE_INVALID_ARGUMENT);
    invalid = page[1];
    invalid.detail_utf8 = "\xff";
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[4], size,
                                                      &invalid, 1,
                                                      additions) == CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[4], rows[1], size, page,
                                                      2, additions) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, review, end, size, page, 2,
                                                      additions) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[1], size, NULL,
                                                      0, NULL) == CUI_BRIDGE_OK);
    assert(additions[0].slot == UINT32_MAX && additions[1].slot == UINT32_MAX &&
           app->next_id == next_id && app->nodes[rows[0].slot].next_sibling == rows[1].slot);

    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], rows[4], size, page,
                                                      2, additions) == CUI_BRIDGE_OK);
    heading[0] = 'X';
    assert(!bridge_node(app, rows[1]) && !bridge_node(app, rows[2]) && !bridge_node(app, rows[3]));
    assert(bridge_node(app, additions[0])->kind == CUI_BRIDGE_ITEM);
    assert(bridge_node(app, additions[1])->kind == CUI_BRIDGE_MESSAGE);
    assert(strcmp(bridge_node(app, additions[1])->text, "Archive message") == 0 &&
           strcmp(bridge_node(app, additions[1])->detail, "Earlier today") == 0);
    assert(cui_message_scroller_count(model->message_scroller) == 19 &&
           cui_message_scroller_row_id(model->id, model->message_scroller, 5) == anchor_id);
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    cui_bridge_collection_notification_v1 event;
    uint32_t required;
    char payload[128];
    assert(poll_scroll(app, mask, &event, payload, sizeof payload, &required) == CUI_BRIDGE_EMPTY);
    settle(app);
    assert(cui_focused(app->ui) == review_id && fabsf(bounds(app, rows[6]).y - anchor_y) < .1f);
    assert(poll_scroll(app, mask, &event, payload, sizeof payload, &required) == CUI_BRIDGE_OK);
    assert(event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL &&
           event.notification.node.slot == scroller.slot);
    assert(!clicks(app, review, scroller));
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[1], end, size, NULL, 0,
                                                      NULL) == CUI_BRIDGE_STALE_HANDLE);

    click(app, review);
    assert(app->event_count == 1 && app->events[app->event_head].node.slot == review.slot &&
           app->events[app->event_head].node.generation == review.generation);
    const cui_bridge_message_scroller_row_v1 replacement = {
        .kind = CUI_BRIDGE_MESSAGE, .key_utf8 = "replacement", .text_utf8 = "A newer record"};
    cui_bridge_node fresh;
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[6], rows[8], size,
                                                      &replacement, 1, &fresh) == CUI_BRIDGE_OK);
    assert(!bridge_node(app, review) && !bridge_node(app, rows[6]));
    assert(app->event_count == 1);
    cui_bridge_event_ex queued;
    assert(cui_bridge_poll_event_ex(app, &queued, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
    assert(app->event_count == 0);
    settle(app);
    assert(fabsf(bounds(app, fresh).y - anchor_y) < .1f);
    assert(cui_focused(app->ui) != review_id);

    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, end) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, rows[17], end, size, NULL, 0,
                                                      NULL) == CUI_BRIDGE_OK);
    settle(app);
    assert(model->last_child == rows[16].slot &&
           cui_message_scroller_following(model->message_scroller));
    const cui_bridge_rect viewport = bounds(app, scroller), latest = bounds(app, rows[16]);
    assert(fabsf(viewport.y + viewport.height - latest.y - latest.height - 8) < .1f);
    cui_bridge_destroy(app);
}

static void test_splice_at_capacity(void) {
    cui_bridge_app *app = create_with_limits(BRIDGE_MESSAGE_ROWS + 4, 0);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node end = {0};
    const uint32_t size = sizeof(cui_bridge_message_scroller_row_v1);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    const cui_bridge_node first = add(app, scroller, CUI_BRIDGE_MESSAGE, "old-first", "First");
    const cui_bridge_node footer = slot(app, first, CUI_BRIDGE_MESSAGE_FOOTER_V1, "old-footer");
    const cui_bridge_node action = add(app, footer, CUI_BRIDGE_BUTTON, "old-button", "Old");
    cui_bridge_node rows[BRIDGE_MESSAGE_ROWS] = {first};
    for (size_t i = 1; i < BRIDGE_MESSAGE_ROWS; ++i) {
        char key[24];
        snprintf(key, sizeof key, "batch-%zu", i);
        rows[i] = add(app, scroller, CUI_BRIDGE_ITEM, key, "Message");
    }
    const cui_bridge_message_scroller_row_v1 page[] = {
        {.kind = CUI_BRIDGE_ITEM, .key_utf8 = "old-first"},
        {.kind = CUI_BRIDGE_MESSAGE, .key_utf8 = "old-button", .text_utf8 = "Migrated message"}};
    cui_bridge_node additions[2];
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, end, end, size, page, 2,
                                                      additions) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, first, rows[2], size, page, 2,
                                                      additions) == CUI_BRIDGE_OK);
    const cui_bridge_node_record *model = bridge_node(app, scroller);
    assert(cui_message_scroller_count(model->message_scroller) == BRIDGE_MESSAGE_ROWS);
    assert(additions[0].slot == first.slot && additions[0].generation != first.generation);
    assert(additions[1].slot == footer.slot && additions[1].generation != footer.generation);
    assert(!bridge_node(app, action) && !bridge_node(app, rows[1]));
    assert(model->first_child == additions[0].slot &&
           bridge_node(app, additions[0])->next_sibling == additions[1].slot &&
           bridge_node(app, additions[1])->next_sibling == rows[2].slot &&
           model->last_child == rows[BRIDGE_MESSAGE_ROWS - 1].slot);
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, additions[0], end, size, NULL,
                                                      0, NULL) == CUI_BRIDGE_OK);
    assert(!model->first_child && !model->last_child &&
           !cui_message_scroller_count(model->message_scroller));
    assert(cui_bridge_message_scroller_splice_rows_v1(app, scroller, end, end, size, page, 2,
                                                      additions) == CUI_BRIDGE_OK);
    settle(app);
    assert(model->last_child == additions[1].slot &&
           cui_message_scroller_count(model->message_scroller) == 2);
    cui_bridge_destroy(app);
}

static void test_scroll_notifications(void) {
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    assert(cui_bridge_collection_notification_payloads_v2() & mask);
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node panel = add(app, root, CUI_BRIDGE_COLLAPSIBLE, "panel", "Conversation");
    const cui_bridge_node scroller = add(app, panel, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node first = add(app, scroller, CUI_BRIDGE_ITEM, "first", "First message");
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    uint32_t following;
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 1);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    settle(app); /* Closed panel omits the scroller. */
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 1);
    cui_bridge_collection_notification_v1 event = {.struct_size = UINT32_MAX};
    char text_buffer;
    uint32_t required = 8;
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    assert(required == 8 && event.struct_size == UINT32_MAX);
    assert(cui_bridge_set_checked(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_scroll(app, mask, &event, NULL, 0, &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && event.struct_size == UINT32_MAX);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    assert(!text_buffer && event.notification.node.slot == scroller.slot);
    assert(event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL &&
           event.notification.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    cui_bridge_message_scroll_notice_v1 tail_only = event.notification.payload.message_scroll;
    assert(tail_only.flags == CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1 &&
           tail_only.previous_following == 1 && tail_only.following == 0 &&
           tail_only.previous_offset == 0 && tail_only.offset == 0 && tail_only.reserved == 0);
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 0);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);

    const cui_bridge_node latest = {0};
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, latest) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_scroll(app, 0, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    for (unsigned i = 0; i < 16; ++i) {
        char key[24];
        snprintf(key, sizeof key, "later-%u", i);
        add(app, scroller, CUI_BRIDGE_ITEM, key, "Another message");
    }
    settle(app);
    double scroll;
    assert(cui_bridge_get_value(app, scroller, &scroll) == CUI_BRIDGE_OK && scroll > 100);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    assert(event.notification.payload.message_scroll.flags ==
           CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1);
    while (poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK) {
    }
    const cui_bridge_rect box = bounds(app, scroller);
    assert(cui_bridge_queue_scroll(app, box.x + 10, box.y + 12, 0, 2) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    const cui_bridge_message_scroll_notice_v1 combined = event.notification.payload.message_scroll;
    assert(combined.flags == (CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1 |
                              CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1));
    assert(combined.previous_offset == scroll && combined.offset < scroll && !combined.following);
    assert(event.notification.legacy.value == combined.offset);
    assert(cui_bridge_get_value(app, scroller, &scroll) == CUI_BRIDGE_OK &&
           scroll == combined.offset);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    settle(app); /* Newly visible rows can refine their estimated heights. */
    cui_bridge_status status;
    while ((status = poll_scroll(app, mask, &event, &text_buffer, 1, &required)) == CUI_BRIDGE_OK)
        assert(event.notification.payload.message_scroll.flags ==
               CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1);
    assert(status == CUI_BRIDGE_EMPTY);
    step(app); /* Jump-button opacity tick with stable position and policy. */
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_value(app, scroller, &scroll) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, scroller, scroll - 0.25) == CUI_BRIDGE_OK);
    step(app);
    assert(poll_scroll(app, 0, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    assert(event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           event.notification.legacy.value == scroll - 0.25);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, latest) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    assert(legacy.node.slot == scroller.slot && legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           legacy.value > scroll);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
    assert(tail_only.following == 0 && tail_only.previous_following == 1);
    assert(combined.previous_offset > combined.offset);
}

static void test_accessibility_reveal(void) {
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "outside", "Compose");
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    assert(cui_bridge_set_visual_size(app, scroller, 320, 140) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    const cui_bridge_scrollbar_style_v1 skin = {.struct_size = sizeof skin,
                                                .schema_version = 1,
                                                .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, scroller, &skin) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    const cui_bridge_message_style_v1 row_style = {.flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1};
    cui_id rows[28];
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char key[24];
        snprintf(key, sizeof key, "reveal-%zu", i);
        cui_bridge_node row = add(app, scroller, CUI_BRIDGE_MESSAGE, key, "An earlier message");
        assert(cui_bridge_message_set_style_v1(app, row, sizeof row_style, &row_style) ==
               CUI_BRIDGE_OK);
        rows[i] = app->nodes[row.slot].id;
    }
    settle(app);
    const cui_id focus = app->nodes[outside.slot].id;
    assert(cui_queue_accessibility_action(app->ui, focus, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == focus);
    assert(
        !cui_accessibility_action_supported(app->ui, rows[0], CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

    cui_bridge_collection_notification_v1 event;
    char payload;
    uint32_t required;
    cui_bridge_status status;
    while ((status = poll_scroll(app, mask, &event, &payload, 1, &required)) == CUI_BRIDGE_OK) {
    }
    assert(status == CUI_BRIDGE_EMPTY);
    const cui_bridge_rect viewport = bounds(app, scroller);
    cui_id target = 0;
    for (size_t i = 1; i < sizeof rows / sizeof rows[0]; ++i) {
        const cui_rect row = cui_bounds(app->ui, rows[i]);
        if (row.h > 0 && row.y + row.h < viewport.y) {
            target = rows[i];
            break;
        }
    }
    double initial;
    uint32_t following;
    assert(target && cui_bridge_get_value(app, scroller, &initial) == CUI_BRIDGE_OK && initial > 0);
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 1);

    assert(cui_queue_accessibility_action(app->ui, target, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    step(app);
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(cui_focused(app->ui) == focus);
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_OK);
    const cui_bridge_message_scroll_notice_v1 notice = event.notification.payload.message_scroll;
    assert(event.notification.node.slot == scroller.slot &&
           event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.flags == (CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1 |
                            CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1) &&
           notice.previous_offset == initial && notice.offset < initial &&
           notice.previous_following == 1 && notice.following == 0);
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_EMPTY);

    /* Earlier overscan rows can refine estimates while keeping the reveal anchor. */
    settle(app);
    const cui_rect revealed = cui_bounds(app->ui, target);
    assert(revealed.h > 0 && fabsf(revealed.y - viewport.y) < .1f);
    while ((status = poll_scroll(app, mask, &event, &payload, 1, &required)) == CUI_BRIDGE_OK)
        assert(event.notification.payload.message_scroll.flags ==
               CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1);
    assert(status == CUI_BRIDGE_EMPTY);

    assert(cui_queue_accessibility_scroll_into_view_v1(app->ui, target,
                                                       CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE));
    step(app);
    settle(app);
    const cui_rect aligned = cui_bounds(app->ui, target);
    assert(fabsf(aligned.y + aligned.h - viewport.y - viewport.height) < .1f);
    assert(cui_focused(app->ui) == focus);

    /* An application move between action delivery and reveal remains authoritative. */
    assert(cui_queue_accessibility_scroll_into_view_v1(app->ui, target,
                                                       CUI_ACCESSIBILITY_SCROLL_TOP_EDGE));
    step(app);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, (cui_bridge_node){0}) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 1);
    assert(cui_focused(app->ui) == focus);
    cui_bridge_destroy(app);
}

static void test_scroll_notification_capacity_and_inert(void) {
    cui_bridge_app *app = create_with_event_limit(1);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node first = add(app, scroller, CUI_BRIDGE_MESSAGE, "only", "Only message");
    const cui_bridge_node latest = {0};
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    settle(app);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, latest) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    uint32_t following, required;
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 1);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 0) ==
           CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 event;
    char text_buffer;
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_OK);
    assert(event.notification.payload.message_scroll.following == 0);
    step(app);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 0);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, latest) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    assert(cui_begin_frame(app->ui, 640, 640, .016f));
    cui_begin_box(app->ui, UINT64_C(0x1000000), (cui_box){.inert = true});
    assert(!cui_frame_sequence(app->ui));
    bridge_render_message_scroller(app, &app->nodes[scroller.slot], -1, 0);
    cui_end_box(app->ui);
    (void)cui_end_frame(app->ui);
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 0);
    step(app);
    assert(poll_scroll(app, mask, &event, &text_buffer, 1, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_scroll_notification_precedes_later_change_at_capacity(void) {
    cui_bridge_app *app = create_with_event_limit(1);
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node row = add(app, scroller, CUI_BRIDGE_MESSAGE, "first", "First message");
    const cui_bridge_node reply = add(app, root, CUI_BRIDGE_TEXTAREA, "reply", NULL);
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    settle(app);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);
    cui_focus(app->ui, app->nodes[reply.slot].id);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, row) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "Reply") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(cui_edit_get_text(app->nodes[reply.slot].edit).length == 5);

    uint32_t required, following;
    assert(cui_bridge_message_scroller_get_following_v1(app, scroller, &following) ==
               CUI_BRIDGE_OK &&
           following == 0);
    cui_bridge_collection_notification_v1 event;
    char payload;
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_OK);
    assert(event.notification.payload.message_scroll.following == 0);
    step(app);
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_visual_size(app, scroller, -1, .5f) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, scroller).height == .5f);
    cui_bridge_destroy(app);
}

static void test_jump_style(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    const cui_bridge_node first = add(app, scroller, CUI_BRIDGE_ITEM, "first", "First message");
    const cui_id jump = cui_message_scroller_jump_id(app->nodes[scroller.slot].id);
    for (unsigned i = 0; i < 15; ++i) {
        char key[24];
        snprintf(key, sizeof key, "later-%u", i);
        add(app, scroller, CUI_BRIDGE_ITEM, key, "A later message");
    }
    assert(cui_bridge_message_scroller_enable_anchor_edits_v1(app, scroller) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_scroll_notifications_v1(app, scroller, 1) ==
           CUI_BRIDGE_OK);

    const cui_bridge_message_jump_v1 style = {
        .width = 148,
        .height = 34,
        .font_size = 13,
        .text = "Newest",
        .label = "Return to live conversation",
        .icon_key = "arrow-down",
        .focus_mode = CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1,
    };
    fail_allocation = true;
    assert(cui_bridge_message_scroller_configure_jump_v1(app, scroller, sizeof style, &style) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!app->nodes[scroller.slot].message_jump);
    cui_bridge_message_jump_v1 copy = style;
    assert(cui_bridge_message_scroller_configure_jump_v1(app, scroller, sizeof copy, &copy) ==
           CUI_BRIDGE_OK);
    memset(copy.text, 'x', sizeof copy.text);
    assert(cui_bridge_message_scroller_configure_jump_v1(app, scroller, sizeof copy, &copy) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    const uint32_t instance = CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1;
    const cui_bridge_button_paint_v1 paint = {
        .struct_size = sizeof paint,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1,
        .background_rgba = UINT32_C(0x3d5167ff),
        .radius = 7,
    };
    assert(cui_bridge_message_scroller_set_jump_paint_v1(app, scroller,
                                                         CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                                         &paint) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_message_scroller_set_jump_paint_v1(app, scroller, instance, &paint) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, scroller, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);

    settle(app);
    assert(!cui_bounds(app->ui, jump).w);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    step(app);
    assert(app->presentation_wake_seconds > 0);
    for (unsigned i = 0; i < 15; ++i)
        step(app);
    const cui_rect box = cui_bounds(app->ui, jump);
    assert(box.w == style.width && box.h == style.height && text(style.text));
    unsigned painted = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == box.w && cmd->bounds.h == box.h &&
            same_color(cmd->color, (cui_color){61, 81, 103, 255}))
            ++painted;
    }
    assert(painted == 1);

    cui_software *renderer = cui_software_create(640, 640, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_background brush;
    const cui_color accent = {77, 85, 110, 255};
    assert(cui_background_make_solid(cui_background_color_from_srgba8(accent), &brush));
    assert(cui_bridge_message_scroller_set_jump_background_v1(app, scroller, instance, &brush) ==
           CUI_BRIDGE_OK);
    brush.kind = UINT32_MAX; /* Authored V2 value is held by the node. */
    assert(cui_bridge_message_scroller_set_jump_background_v1(app, scroller, instance, &brush) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, box.x + box.w / 2,
                                    box.y + box.h / 2) == CUI_BRIDGE_OK);
    cui_draw_list_v2 v2;
    assert(cui_bridge_step_draw_v2(app, .016f, &frame, &v2) == CUI_BRIDGE_OK);
    assert(cui_pointer_cursor(app->ui) == CUI_CURSOR_CROSSHAIR);
    unsigned fills = 0;
    for (size_t i = 0; i < v2.count; ++i) {
        if (v2.commands[i].kind != CUI_DRAW_V2_BACKGROUND)
            continue;
        const cui_background_draw_v2 *fill = &v2.commands[i].payload.background;
        cui_color sampled;
        assert(fill->bounds.w == box.w && fill->bounds.h == box.h &&
               cui_background_sample_srgba8(&fill->brush, fill->bounds, fill->bounds.x,
                                            fill->bounds.y, &sampled) &&
               same_color(sampled, accent));
        ++fills;
    }
    assert(fills == 1);

    size_t count, matched = 0;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == jump) {
            ++matched;
            assert(semantics[i].role == CUI_ROLE_BUTTON && !semantics[i].disabled &&
                   semantics[i].name.length == strlen(style.label) &&
                   !memcmp(semantics[i].name.data, style.label, strlen(style.label)));
        }
    assert(matched == 1 && !clicks(app, (cui_bridge_node){0}, scroller));
    assert(cui_queue_accessibility_action(app->ui, jump, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    const uint64_t mask = CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
    cui_bridge_collection_notification_v1 event;
    char payload;
    uint32_t required;
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_OK);
    assert(event.notification.payload.message_scroll.following == 1 &&
           event.notification.payload.message_scroll.previous_following == 0);
    assert(poll_scroll(app, mask, &event, &payload, 1, &required) == CUI_BRIDGE_EMPTY);

    copy = style;
    copy.flags = CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1;
    assert(cui_bridge_message_scroller_configure_jump_v1(app, scroller, sizeof copy, &copy) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_scroll_to_v1(app, scroller, first) == CUI_BRIDGE_OK);
    settle(app);
    assert(!cui_bounds(app->ui, jump).w && !text(style.text));
    assert(cui_bridge_message_scroller_configure_jump_v1(app, scroller, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_jump_paint_v1(app, scroller, instance, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_message_scroller_set_jump_background_v1(app, scroller, instance, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, scroller, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 16; ++i)
        step(app);
    assert(cui_bounds(app->ui, jump).w == 32 && !text(style.text));
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

int main(void) {
    test_slots_and_events();
    test_scoped_message_typography();
    test_responsive_conversation(false);
    test_responsive_conversation(true);
    test_responsive_scroller_retires_drag();
    test_touch_scroll_handoff();
    test_jump_style();
    test_mixed_capacity();
    test_row_anchor(true);
    test_row_anchor(false);
    test_move_rows();
    test_splice_history();
    test_splice_at_capacity();
    test_scroll_notifications();
    test_accessibility_reveal();
    test_scroll_notification_capacity_and_inert();
    test_scroll_notification_precedes_later_change_at_capacity();
}
