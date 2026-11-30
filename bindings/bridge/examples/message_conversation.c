/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "CUI: %s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *label) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        check(cui_bridge_set_text(app, node, label));
    return node;
}

static cui_bridge_node slot(cui_bridge_app *app, cui_bridge_node message, uint32_t role,
                            const char *key) {
    cui_bridge_node container;
    check(cui_bridge_message_slot_create_v1(app, message, role, key, &container));
    return container;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node history, first, load, review, reply;
    bool loaded, reviewed;
} conversation;

static bool same_node(cui_bridge_node left, cui_bridge_node right) {
    return left.slot == right.slot && left.generation == right.generation;
}

static cui_bridge_status update(void *user) {
    conversation *view = user;
    cui_bridge_event_ex event;
    cui_bridge_status status;
    char text[128];
    uint32_t required;
    while ((status = cui_bridge_poll_event_ex(view->app, &event, text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        if (same_node(event.node, view->review)) {
            view->reviewed = true;
            check(cui_bridge_set_text(view->app, view->reply, "The release notes are approved."));
        }
        if (same_node(event.node, view->load) && !view->loaded) {
            cui_bridge_node older;
            check(cui_bridge_message_scroller_insert_row_v1(view->app, view->history, view->first,
                                                            CUI_BRIDGE_ITEM, "older", &older));
            check(cui_bridge_set_text(view->app, older, "The release checklist is ready."));
            check(cui_bridge_set_text(view->app, view->load, "Earlier history loaded"));
            check(cui_bridge_set_disabled(view->app, view->load, 1));
            view->loaded = true;
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void press(conversation *view, cui_bridge_node button) {
    cui_bridge_rect bounds;
    check(cui_bridge_node_bounds(view->app, button, &bounds));
    const float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    check(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(view->app, .016f));
    check(update(view));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
        .title_utf8 = "Release conversation",
        .font_path_utf8 = font,
        .width = 536,
        .height = 490,
    };
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    const cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node load =
        child(app, root, CUI_BRIDGE_BUTTON, "load", "Load earlier history");
    const cui_bridge_node history = child(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    check(cui_bridge_set_visual_size(app, history, 504, 420));
    check(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history));
    const cui_bridge_node first =
        child(app, history, CUI_BRIDGE_ITEM, "first", "The release candidate is ready.");
    child(app, history, CUI_BRIDGE_ITEM, "second", "The Linux smoke tests passed.");
    child(app, history, CUI_BRIDGE_ITEM, "third", "The changelog is up to date.");
    child(app, history, CUI_BRIDGE_ITEM, "previous", "Release review started.");
    const cui_bridge_node draft =
        child(app, history, CUI_BRIDGE_MESSAGE, "draft", "Draft release notes");
    const cui_bridge_message_style_v1 incoming = {
        .flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1,
        .body = CUI_BRIDGE_MESSAGE_OUTLINE_V1,
        .max_body_width = 300,
    };
    check(cui_bridge_message_set_style_v1(app, draft, sizeof incoming, &incoming));

    const cui_bridge_node profile = slot(app, draft, CUI_BRIDGE_MESSAGE_AVATAR_V1, "profile");
    child(app, profile, CUI_BRIDGE_AVATAR, "alex", "Alex Morgan");
    const cui_bridge_node header = slot(app, draft, CUI_BRIDGE_MESSAGE_HEADER_V1, "sender");
    child(app, header, CUI_BRIDGE_LABEL, "timestamp", "Alex Morgan · 09:30");
    const cui_bridge_node body = slot(app, draft, CUI_BRIDGE_MESSAGE_BODY_V1, "content");
    child(app, body, CUI_BRIDGE_LABEL, "question", "Can you review this draft?");
    const cui_bridge_node file =
        child(app, body, CUI_BRIDGE_ATTACHMENT, "draft-file", "release-notes.md");
    check(cui_bridge_set_detail_text(app, file, "Markdown document"));
    check(cui_bridge_set_visual_size(app, file, 236, 0));

    const cui_bridge_node footer = slot(app, draft, CUI_BRIDGE_MESSAGE_FOOTER_V1, "actions");
    conversation view = {
        .app = app,
        .history = history,
        .first = first,
        .load = load,
        .review = child(app, footer, CUI_BRIDGE_BUTTON, "approve", "Approve"),
        .reply = child(app, history, CUI_BRIDGE_MESSAGE, "reply", "I’ll review it now."),
    };
    const cui_bridge_message_style_v1 outgoing = {
        .flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1,
        .alignment = CUI_BRIDGE_MESSAGE_END_V1,
        .body = CUI_BRIDGE_MESSAGE_SECONDARY_V1,
        .max_body_width = 252,
    };
    check(cui_bridge_message_set_style_v1(app, view.reply, sizeof outgoing, &outgoing));

    if (font) {
        status = cui_bridge_run(app, update, &view);
    } else {
        check(cui_bridge_step(app, .016f));
        check(cui_bridge_step(app, .016f));
        press(&view, load);
        check(cui_bridge_step(app, .016f));
        press(&view, view.review);
        status = view.loaded && view.reviewed ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        check(status);
    return EXIT_SUCCESS;
}
