/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cui_draw_list draw;
static bool fail_allocation;

static cui_draw_list capture_frame(cui_context *ui) {
    draw = cui_end_frame(ui);
    return draw;
}

static void *checked_malloc(size_t size) {
    if (fail_allocation) {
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

static cui_bridge_app *create(void) {
    cui_bridge_status status;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .width = 640,
        .height = 640,
        .max_nodes = 96,
    };
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(status == CUI_BRIDGE_OK && app);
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

static void test_mixed_capacity(void) {
    cui_bridge_app *app = create();
    const cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node scroller = add(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "messages", NULL);
    char key[24];
    for (unsigned i = 0; i < 64; ++i) {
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
    step(app);
    cui_bridge_destroy(app);
}

int main(void) {
    test_slots_and_events();
    test_mixed_capacity();
}
