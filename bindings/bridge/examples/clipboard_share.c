/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node status;
} share_view;

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *label) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        check(cui_bridge_set_text(app, node, label));
    return node;
}

static cui_bridge_status update_view(void *user) {
    share_view *view = user;
    for (;;) {
        char text[1];
        uint32_t required_text, required_selection;
        cui_bridge_collection_notification_v1 event;
        cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
            view->app, sizeof event, CUI_BRIDGE_COLLECTION_CLIPBOARD_V2, &event, text, sizeof text,
            &required_text, NULL, 0, &required_selection, NULL);
        if (status != CUI_BRIDGE_OK)
            return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
        if (event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CLIPBOARD) {
            const char *message = event.notification.kind == CUI_BRIDGE_NOTIFY_COMMIT
                                      ? "Link copied."
                                      : "Clipboard is unavailable or did not accept the copy.";
            check(cui_bridge_set_text(view->app, view->status, message));
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s FONT_PATH\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *link = "https://example.com/workspace/design";
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .title_utf8 = "Share workspace",
                                        .font_path_utf8 = argv[1],
                                        .width = 480,
                                        .height = 220};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace", NULL);
    check(cui_bridge_set_gap(app, root, 8));
    add(app, root, CUI_BRIDGE_LABEL, "title", "Workspace link");
    cui_bridge_node preview = add(app, root, CUI_BRIDGE_TEXT_VIEW, "preview", link);
    check(cui_bridge_set_visual_size(app, preview, -1, -1));
    cui_bridge_node copy = add(app, root, CUI_BRIDGE_CLIPBOARD, "copy-link", "Copy workspace link");
    check(cui_bridge_clipboard_set_value_v1(app, copy, link));
    check(cui_bridge_clipboard_set_capture_v1(app, copy, 1));
    share_view view = {app, add(app, root, CUI_BRIDGE_LABEL, "result", "Ready to share.")};

    status = cui_bridge_run(app, update_view, &view);
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        check(status);
    return EXIT_SUCCESS;
}
