/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "CUI: %s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node create(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                              const char *key, const char *text) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        check(cui_bridge_set_text(app, node, text));
    return node;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node projects, account, heading;
} workspace;

static cui_bridge_status update(void *user) {
    const workspace *work = user;
    cui_bridge_event event;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event(work->app, &event)) == CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        if (event.node.slot == work->projects.slot)
            check(cui_bridge_set_text(work->app, work->heading, "Projects"));
        else if (event.node.slot == work->account.slot)
            check(cui_bridge_set_text(work->app, work->heading, "Account"));
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

int main(int argc, char **argv) {
    const char *font = NULL;
    int width = 760;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc == 2 && !strcmp(argv[1], "--narrow"))
        width = 380;
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--narrow | --native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = font ? CUI_BRIDGE_BACKEND_SDL
                                                        : CUI_BRIDGE_BACKEND_NONE,
                                        .width = width,
                                        .height = 500,
                                        .title_utf8 = "Projects workspace",
                                        .font_path_utf8 = font};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace", NULL);
    cui_bridge_node nav = create(app, root, CUI_BRIDGE_COLUMN, "navigation", NULL);
    cui_bridge_node main = create(app, root, CUI_BRIDGE_COLUMN, "content", NULL);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = nav, .minimum = 174},
        {.pane = main, .minimum = 340, .grow = 1},
    };
    check(cui_bridge_set_gap(app, root, 16));
    check(cui_bridge_set_gap(app, nav, 8));
    check(cui_bridge_set_gap(app, main, 10));
    check(cui_bridge_set_responsive_panes_v1(app, root, panes, 2));
    workspace work = {.app = app};
    work.projects = create(app, nav, CUI_BRIDGE_BUTTON, "projects", "Projects");
    work.account = create(app, nav, CUI_BRIDGE_BUTTON, "account", "Account");
    work.heading = create(app, main, CUI_BRIDGE_LABEL, "heading", "Projects");
    cui_bridge_node notes = create(app, main, CUI_BRIDGE_TEXTAREA, "notes",
                                  "Keep your notes here. Resize the window and continue editing "
                                  "in the same field as the navigation moves above the page.");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                 .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                 .width = -1,
                                                 .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                 .min_rows = 2,
                                                 .max_rows = 8};
    check(cui_bridge_textarea_configure_layout_v1(app, notes, &layout));

    if (font) {
        status = cui_bridge_run(app, update, &work);
        cui_bridge_destroy(app);
        if (status != CUI_BRIDGE_CLOSED)
            check(status);
        return EXIT_SUCCESS;
    }

    check(cui_bridge_step(app, .016f));
    cui_bridge_rect nav_bounds, main_bounds, action;
    check(cui_bridge_node_bounds(app, nav, &nav_bounds));
    check(cui_bridge_node_bounds(app, main, &main_bounds));
    check(cui_bridge_node_bounds(app, work.account, &action));
    if (width == 380 ? main_bounds.y <= nav_bounds.y : main_bounds.x <= nav_bounds.x)
        return EXIT_FAILURE;
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    char heading[32];
    uint32_t needed;
    check(cui_bridge_get_text(app, work.heading, heading, sizeof heading, &needed));
    printf("%s navigation: %s\n", width == 380 ? "Stacked" : "Side-by-side", heading);
    cui_bridge_destroy(app);
    return strcmp(heading, "Account") ? EXIT_FAILURE : EXIT_SUCCESS;
}
