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
    cui_bridge_node history, first, load, follow, policy, review, reply;
    bool loaded, reviewed, following;
} conversation;

static bool same_node(cui_bridge_node left, cui_bridge_node right) {
    return left.slot == right.slot && left.generation == right.generation;
}

static cui_bridge_status update(void *user) {
    conversation *view = user;
    cui_bridge_collection_notification_v1 event;
    cui_bridge_status status;
    char text[128];
    uint32_t required, selection_count;
    while ((status = cui_bridge_poll_collection_notification_v2(
                view->app, sizeof event, CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2, &event, text,
                sizeof text, &required, NULL, 0, &selection_count, NULL)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *notice = &event.notification;
        if (notice->payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL &&
            same_node(notice->node, view->history) &&
            (notice->payload.message_scroll.flags &
             CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1)) {
            view->following = notice->payload.message_scroll.following != 0;
            check(cui_bridge_set_text(view->app, view->policy,
                                      view->following ? "Following latest" : "Reading history"));
            check(cui_bridge_set_disabled(view->app, view->follow, view->following));
        }
        if (notice->kind != CUI_BRIDGE_NOTIFY_ACTIVATE)
            continue;
        if (same_node(notice->node, view->follow))
            check(cui_bridge_message_scroller_scroll_to_v1(view->app, view->history,
                                                           (cui_bridge_node){0}));
        if (same_node(notice->node, view->review)) {
            view->reviewed = true;
            check(cui_bridge_set_text(view->app, view->reply, "The release notes are approved."));
            check(cui_bridge_message_scroller_move_row_v1(view->app, view->history, view->reply,
                                                          (cui_bridge_node){0}));
        }
        if (same_node(notice->node, view->load) && !view->loaded) {
            const cui_bridge_message_scroller_row_v1 page[] = {
                {.kind = CUI_BRIDGE_ITEM,
                 .key_utf8 = "older",
                 .text_utf8 = "The release checklist is ready."},
                {.kind = CUI_BRIDGE_MESSAGE,
                 .key_utf8 = "initial-notes",
                 .text_utf8 = "The initial notes are in the shared folder.",
                 .detail_utf8 = "Alex Morgan · 09:15"},
            };
            cui_bridge_node older[2];
            check(cui_bridge_message_scroller_splice_rows_v1(view->app, view->history, view->first,
                                                             view->first, sizeof page[0], page, 2,
                                                             older));
            view->first = older[0];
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
    const cui_bridge_node toolbar = child(app, root, CUI_BRIDGE_ROW, "toolbar", NULL);
    check(cui_bridge_set_gap(app, root, 8));
    check(cui_bridge_set_gap(app, toolbar, 8));
    check(cui_bridge_set_visual_size(app, toolbar, -1, 38));
    const cui_bridge_node load = child(app, toolbar, CUI_BRIDGE_BUTTON, "load", "Load earlier");
    const cui_bridge_node follow =
        child(app, toolbar, CUI_BRIDGE_BUTTON, "follow", "Follow latest");
    const cui_bridge_node policy =
        child(app, toolbar, CUI_BRIDGE_LABEL, "policy", "Following latest");
    check(cui_bridge_set_disabled(app, follow, 1));
    const cui_bridge_node history = child(app, root, CUI_BRIDGE_MESSAGE_SCROLLER, "history", NULL);
    check(cui_bridge_set_visual_size(app, history, -1, -1));
    check(cui_bridge_message_scroller_enable_anchor_edits_v1(app, history));
    check(cui_bridge_message_scroller_set_scroll_notifications_v1(app, history, 1));
    const cui_bridge_message_jump_v1 jump = {
        .width = 136,
        .height = 34,
        .focus_mode = CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1,
        .text = "Latest",
        .label = "Jump to latest message",
        .icon_key = "arrow-down",
    };
    check(cui_bridge_message_scroller_configure_jump_v1(app, history, sizeof jump, &jump));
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
        .follow = follow,
        .policy = policy,
        .following = true,
        .review = child(app, footer, CUI_BRIDGE_BUTTON, "approve", "Approve"),
        .reply = child(app, history, CUI_BRIDGE_MESSAGE, "reply", "Draft: I’ll review it now."),
    };
    const cui_bridge_message_style_v1 outgoing = {
        .flags = CUI_BRIDGE_MESSAGE_LIST_ITEM_V1,
        .alignment = CUI_BRIDGE_MESSAGE_END_V1,
        .body = CUI_BRIDGE_MESSAGE_SECONDARY_V1,
        .max_body_width = 252,
    };
    check(cui_bridge_message_set_style_v1(app, view.reply, sizeof outgoing, &outgoing));

    const cui_bridge_node build =
        child(app, history, CUI_BRIDGE_ITEM, "build", "Packaging has started.");

    if (font) {
        status = cui_bridge_run(app, update, &view);
    } else {
        check(cui_bridge_step(app, .016f));
        check(cui_bridge_step(app, .016f));
        check(cui_bridge_message_scroller_scroll_to_v1(app, history, first));
        check(cui_bridge_step(app, .016f));
        check(update(&view));
        if (view.following)
            check(CUI_BRIDGE_INVALID_STATE);
        press(&view, load);
        press(&view, follow);
        check(cui_bridge_step(app, .016f));
        check(update(&view));
        cui_bridge_rect reply, packaging;
        check(cui_bridge_node_bounds(app, view.reply, &reply));
        check(cui_bridge_node_bounds(app, build, &packaging));
        if (reply.height <= 0 || packaging.height <= 0 || reply.y >= packaging.y)
            check(CUI_BRIDGE_INVALID_STATE);
        press(&view, view.review);
        check(cui_bridge_step(app, .016f));
        check(update(&view));
        check(cui_bridge_node_bounds(app, view.reply, &reply));
        check(cui_bridge_node_bounds(app, build, &packaging));
        status = view.loaded && view.reviewed && view.following && reply.height > 0 &&
                         packaging.height > 0 && reply.y > packaging.y
                     ? CUI_BRIDGE_OK
                     : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        check(status);
    return EXIT_SUCCESS;
}
