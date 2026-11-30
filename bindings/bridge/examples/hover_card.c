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

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node action, summary;
    bool viewed;
} profile;

static cui_bridge_status update(void *user) {
    profile *p = user;
    cui_bridge_event_ex event;
    cui_bridge_status status;
    uint32_t required_size;
    char text[128];
    while ((status = cui_bridge_poll_event_ex(p->app, &event, text, sizeof text, &required_size)) ==
           CUI_BRIDGE_OK) {
        if (event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == p->action.slot &&
            event.node.generation == p->action.generation) {
            p->viewed = true;
            require(cui_bridge_set_text(p->app, p->summary, "Viewing Alex Morgan's profile"));
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void press(cui_bridge_app *app, cui_bridge_key key, float elapsed) {
    require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0));
    require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0));
    require(cui_bridge_step(app, elapsed));
}

int main(int argc, char **argv) {
    int option = 1;
    const bool tap = argc > option && !strcmp(argv[option], "--tap");
    if (tap)
        option++;
    const char *font = NULL;
    if (argc - option == 2 && !strcmp(argv[option], "--native"))
        font = argv[option + 1];
    else if (argc != option) {
        fprintf(stderr, "Usage: %s [--tap] [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Team directory",
                                        .font_path_utf8 = font,
                                        .width = 540,
                                        .height = 380};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);

    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    require(cui_bridge_set_root_padding(app, root, 24));
    cui_bridge_node trigger = add(app, root, CUI_BRIDGE_BUTTON, "team", "Team profile");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_HOVER_CARD, "card", "Profile actions");
    add(app, card, CUI_BRIDGE_LABEL, "name", "Alex Morgan");
    add(app, card, CUI_BRIDGE_LABEL, "role", "Workspace administrator");
    profile p = {
        .app = app,
        .action = add(app, card, CUI_BRIDGE_BUTTON, "profile", "View profile"),
        .summary = add(app, root, CUI_BRIDGE_LABEL, "summary", "Team directory"),
    };
    add(app, root, CUI_BRIDGE_BUTTON, "directory", "Browse directory");

    cui_bridge_hover_card_config_v1 config = {
        .flags = CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 | CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
                 CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1,
        .anchor = CUI_BRIDGE_POPOVER_TOP_LEFT_V1,
        .width = 260,
        .max_height = 180,
        .gap = 6,
        .open_delay = .25f,
        .close_delay = .2f,
        .panel = {.appearance = CUI_BRIDGE_POPOVER_STYLE_THEMED_V1,
                  .flags = CUI_BRIDGE_POPOVER_PADDING_V1 | CUI_BRIDGE_POPOVER_RADIUS_V1,
                  .padding = 14,
                  .radius = 12},
    };
    if (tap)
        config.flags |= CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1 | CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1;
    require(cui_bridge_set_anchor(app, card, trigger));
    require(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config));

    if (font) {
        status = cui_bridge_run(app, update, &p);
    } else {
        require(cui_bridge_step(app, .016f));
        press(app, CUI_BRIDGE_KEY_TAB, .125f);
        if (tap)
            press(app, CUI_BRIDGE_KEY_ENTER, .125f);
        else
            require(cui_bridge_step(app, .125f));
        require(cui_bridge_step(app, .016f));
        press(app, CUI_BRIDGE_KEY_TAB, .016f);
        press(app, CUI_BRIDGE_KEY_ENTER, .016f);
        require(update(&p));
        press(app, CUI_BRIDGE_KEY_ESCAPE, .016f);
        uint32_t open;
        require(cui_bridge_get_open(app, card, &open));
        status = p.viewed && !open ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
