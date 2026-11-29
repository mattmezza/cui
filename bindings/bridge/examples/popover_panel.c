/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node node(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                            const char *key, const char *label) {
    cui_bridge_node child;
    require(cui_bridge_node_create(app, parent, kind, key, &child));
    if (label)
        require(cui_bridge_set_text(app, child, label));
    return child;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node account, panel, save, message;
    bool saved, refused, closed;
} controls;

static cui_bridge_status handle_events(void *user) {
    controls *c = user;
    cui_bridge_notification_v1 event;
    cui_bridge_status status;
    uint32_t required;
    char text[1];
    while ((status = cui_bridge_poll_value_notification_v1(
                c->app, sizeof event, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event, text,
                sizeof text, &required)) == CUI_BRIDGE_OK) {
        if (event.kind == CUI_BRIDGE_NOTIFY_REQUEST && event.node.slot == c->panel.slot &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS) {
            if (c->saved)
                require(cui_bridge_set_open(c->app, c->panel, 0));
            else {
                c->refused = true;
                require(cui_bridge_set_text(c->app, c->message, "Save your draft before closing."));
            }
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event.node.slot == c->account.slot) {
            uint32_t open;
            require(cui_bridge_get_open(c->app, c->panel, &open));
            if (!open) {
                c->saved = false;
                require(cui_bridge_set_text(c->app, c->message, "A draft is ready to save."));
                require(cui_bridge_set_open(c->app, c->panel, 1));
            }
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event.node.slot == c->save.slot) {
            c->saved = true;
            require(cui_bridge_set_text(c->app, c->message, "Saved. You can close this panel."));
        } else if (event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && event.node.slot == c->panel.slot) {
            c->closed = true;
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(controls *c, cui_bridge_node target) {
    cui_bridge_rect bounds;
    require(cui_bridge_node_bounds(c->app, target, &bounds));
    const float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    require(cui_bridge_queue_pointer(c->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(c->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(c->app, .016f));
    require(handle_events(c));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .title_utf8 = "Workspace account",
                                        .font_path_utf8 = font,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .width = 520,
                                        .height = 340};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    cui_bridge_node root = node(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    require(cui_bridge_set_root_padding(app, root, 24));
    cui_bridge_node account = node(app, root, CUI_BRIDGE_BUTTON, "account", "Account");
    cui_bridge_node panel = node(app, root, CUI_BRIDGE_POPOVER, "panel", "Workspace account");
    cui_bridge_node message =
        node(app, panel, CUI_BRIDGE_LABEL, "message", "A draft is ready to save.");
    cui_bridge_node save = node(app, panel, CUI_BRIDGE_BUTTON, "save", "Save changes");
    const cui_bridge_popover_config_v1 placement = {.anchor = CUI_BRIDGE_POPOVER_TOP_LEFT_V1,
                                                    .flags = CUI_BRIDGE_POPOVER_ARROW_V1 |
                                                             CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 |
                                                             CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1,
                                                    .width = 280,
                                                    .height = 132,
                                                    .margin = 12};
    require(cui_bridge_set_anchor(app, panel, account));
    require(cui_bridge_popover_configure_v1(app, panel, sizeof placement, &placement));

    const cui_bridge_popover_style_v1 style = {
        .appearance = CUI_BRIDGE_POPOVER_STYLE_BARE_V1,
        .flags = CUI_BRIDGE_POPOVER_FILL_V1 | CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 |
                 CUI_BRIDGE_POPOVER_RADIUS_V1 | CUI_BRIDGE_POPOVER_PADDING_V1 |
                 CUI_BRIDGE_POPOVER_BORDER_V1,
        .fill_rgba = 0xf0f5ffff,
        .title_rgba = 0x172e54ff,
        .border_rgba = 0x8499b5ff,
        .radius = 16,
        .padding = 20,
        .border_width = 1};
    require(cui_bridge_popover_set_style_v1(app, panel, sizeof style, &style));
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .top_left = 16,
                                        .top_right = 16,
                                        .bottom_left = 16,
                                        .bottom_right = 16};
    require(cui_bridge_box_shadow_from_css_v1(0, 14, 28, -4, 0x15233966, 0, sizeof shadow.layers[0],
                                              &shadow.layers[0]));
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    require(cui_bridge_set_target_box_shadows_v1(app, panel, sizeof target, &target, sizeof shadow,
                                                 &shadow));

    controls c = {.app = app, .account = account, .panel = panel, .save = save, .message = message};
    if (font)
        status = cui_bridge_run(app, handle_events, &c);
    else {
        require(cui_bridge_step(app, .016f));
        click(&c, account);
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(handle_events(&c));
        click(&c, save);
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(handle_events(&c));
        require(cui_bridge_step(app, .016f));
        require(handle_events(&c));
        uint32_t open;
        require(cui_bridge_get_open(app, panel, &open));
        status =
            c.refused && c.saved && c.closed && !open ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
