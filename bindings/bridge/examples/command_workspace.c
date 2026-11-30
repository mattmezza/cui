/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node command, status, clear;
    unsigned activations;
} workspace;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *title) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, title, &node));
    if (kind == CUI_BRIDGE_LABEL || kind == CUI_BRIDGE_ITEM || kind == CUI_BRIDGE_BUTTON)
        require(cui_bridge_set_text(app, node, title));
    return node;
}

static cui_bridge_status after_step(void *user) {
    workspace *view = user;
    cui_bridge_notification_v1 event;
    uint32_t required;
    char query[4097];
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            view->app, sizeof event, CUI_BRIDGE_VALUE_COMMAND_V1, &event, query, sizeof query,
            &required);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event.node.slot == view->clear.slot &&
            event.node.generation == view->clear.generation) {
            status = cui_bridge_set_text(view->app, view->command, "");
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.payload_kind != CUI_BRIDGE_PAYLOAD_COMMAND ||
            event.payload.command.reason != CUI_BRIDGE_COMMAND_ACTIVATE_V1)
            continue;
        char action[48], label[64];
        status = cui_bridge_get_text(view->app, event.node, action, sizeof action, &required);
        if (status != CUI_BRIDGE_OK)
            return status;
        snprintf(label, sizeof label, "Last action: %s", action);
        status = cui_bridge_set_text(view->app, view->status, label);
        if (status != CUI_BRIDGE_OK)
            return status;
        puts(label);
        view->activations++;
    }
}

static void click(workspace *view, cui_bridge_rect bounds) {
    float x = bounds.x + .8f * bounds.width, y = bounds.y + .5f * bounds.height;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc != 1)
        return EXIT_FAILURE;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
        .title_utf8 = "Reports workspace",
        .font_path_utf8 = font,
        .width = 640,
        .height = 480,
    };
    cui_bridge_status status;
    workspace view = {.app = cui_bridge_create(&options, &status)};
    require(status);
    cui_bridge_node root = add(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    view.command = add(view.app, root, CUI_BRIDGE_COMMAND, "Workspace actions");
    require(cui_bridge_set_visual_size(view.app, view.command, -1, 300));
    cui_bridge_node header, footer, empty;
    require(cui_bridge_command_slot_create_v1(view.app, view.command, CUI_BRIDGE_COMMAND_HEADER_V1,
                                              "Workspace header", &header));
    (void)add(view.app, header, CUI_BRIDGE_LABEL, "Find a workspace action");
    require(cui_bridge_command_slot_create_v1(view.app, view.command, CUI_BRIDGE_COMMAND_FOOTER_V1,
                                              "Search tools", &footer));
    view.clear = add(view.app, footer, CUI_BRIDGE_BUTTON, "Clear search");
    require(cui_bridge_command_slot_create_v1(view.app, view.command, CUI_BRIDGE_COMMAND_EMPTY_V1,
                                              "Empty results", &empty));
    (void)add(view.app, empty, CUI_BRIDGE_LABEL, "Try searching for reports or preferences.");
    (void)add(view.app, view.command, CUI_BRIDGE_ITEM, "Open dashboard");

    cui_bridge_node reports, account;
    require(cui_bridge_command_group_create_v1(view.app, view.command, "Reports", &reports));
    (void)add(view.app, reports, CUI_BRIDGE_ITEM, "Open scheduled reports");
    cui_bridge_node export = add(view.app, reports, CUI_BRIDGE_ITEM, "Export monthly report");
    require(cui_bridge_set_detail_text(view.app, export, "CSV spreadsheet"));
    require(cui_bridge_command_group_create_v1(view.app, view.command, "Account", &account));
    (void)add(view.app, account, CUI_BRIDGE_ITEM, "Open preferences");
    cui_bridge_node billing = add(view.app, account, CUI_BRIDGE_ITEM, "Manage billing");
    require(cui_bridge_set_disabled(view.app, billing, 1));
    view.status = add(view.app, root, CUI_BRIDGE_LABEL, "Choose a command to see its result");

    if (font)
        status = cui_bridge_run(view.app, after_step, &view);
    else {
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_set_text(view.app, view.command, "csv"));
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect row;
        require(cui_bridge_command_item_bounds(view.app, view.command, export, &row));
        click(&view, row);
        require(cui_bridge_set_text(view.app, view.command, "no such action"));
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect button;
        require(cui_bridge_node_bounds(view.app, view.clear, &button));
        click(&view, button);
        char query[32];
        uint32_t needed;
        require(cui_bridge_get_text(view.app, view.command, query, sizeof query, &needed));
        if (row.width <= 380 || view.activations != 1 || query[0])
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
