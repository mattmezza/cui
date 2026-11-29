/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const projects[] = {"Atlas", "Beacon", "Cove",   "Drift", "Elm",
                                       "Fjord", "Grove",  "Harbor", "Islet"};
enum { PROJECT_COUNT = sizeof projects / sizeof projects[0] };
typedef struct {
    cui_bridge_app *app;
    cui_bridge_node tabs, overview, activity, list, detail, project[PROJECT_COUNT];
    size_t current;
    size_t reorders;
} workspace;

static void require(cui_bridge_status status) {
    if (status == CUI_BRIDGE_OK)
        return;
    fprintf(stderr, "%s\n", cui_bridge_status_message(status));
    exit(EXIT_FAILURE);
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static void build_workspace(workspace *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_COLUMN, "heading", NULL);
    require(cui_bridge_set_text_defaults_v1(app, heading, 24, 0, 0));
    (void)child(app, heading, CUI_BRIDGE_LABEL, "title", "Project workspace");
    (void)child(app, root, CUI_BRIDGE_LABEL, "tab-instructions",
                "Drag tabs or press Alt+Shift+Left or Right on a focused tab.");
    cui_bridge_node tabs = child(app, root, CUI_BRIDGE_TABS, "views", NULL);
    view->tabs = tabs;
    const cui_bridge_tabs_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = 1,
        .flags = CUI_BRIDGE_TABS_OVERFLOW_MENU_V1 | CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1,
        .extent = 270,
    };
    require(cui_bridge_tabs_set_layout_v1(app, tabs, &layout));
    require(cui_bridge_tabs_set_drag_reorder_v1(app, tabs, 1));
    require(cui_bridge_tabs_set_keyboard_reorder_v1(app, tabs, 1));
    require(cui_bridge_set_design_size(app, tabs, CUI_BRIDGE_SIZE_SM));
    cui_bridge_node overview = child(app, tabs, CUI_BRIDGE_ITEM, "projects", "Projects");
    view->overview = overview;
    const char *const pages[][2] = {
        {"Activity", "The team published two project updates this week."},
        {"Members", "Invite a teammate to collaborate on a project."},
        {"Permissions", "Project owners can manage workspace access."},
        {"Billing", "The next invoice is due on the first of the month."},
        {"Settings", "Manage your workspace name and preferences."},
    };
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        cui_bridge_node tab = child(app, tabs, CUI_BRIDGE_ITEM, pages[i][0], pages[i][0]);
        if (i == 0)
            view->activity = tab;
        (void)child(app, tab, CUI_BRIDGE_LABEL, pages[i][1], pages[i][1]);
    }
    require(cui_bridge_set_selected(app, tabs, overview));
    view->list = child(app, overview, CUI_BRIDGE_LIST, "project-list", NULL);
    require(cui_bridge_list_set_visible_rows_v1(app, view->list, 4));
    require(cui_bridge_set_design_size(app, view->list, CUI_BRIDGE_SIZE_BASE));
    for (size_t i = 0; i < PROJECT_COUNT; ++i)
        view->project[i] = child(app, view->list, CUI_BRIDGE_ITEM, projects[i], projects[i]);
    require(cui_bridge_set_selected(app, view->list, view->project[0]));
    view->detail = child(app, overview, CUI_BRIDGE_LABEL, "selected-project", "Selected: Atlas");
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1,
        .flags = CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1,
        .thickness = 6,
        .thumb_radius = 3,
    };
    require(cui_bridge_set_scrollbar_style_v1(app, tabs, &scrollbar));
    require(cui_bridge_set_scrollbar_style_v1(app, view->list, &scrollbar));
}

static cui_bridge_status after_frame(void *user) {
    workspace *view = user;
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    cui_bridge_status status;
    const uint32_t mask = CUI_BRIDGE_VALUE_TABS_REORDER_V1 | CUI_BRIDGE_VALUE_SELECTION_V1;
    while ((status = cui_bridge_poll_value_notification_v1(view->app, sizeof event, mask, &event,
                                                           text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_TABS_REORDER &&
            event.node.slot == view->tabs.slot) {
            cui_bridge_tabs_reorder_notice_v1 move = event.payload.tabs_reorder;
            status = cui_bridge_tabs_move_before_v1(view->app, event.node, move.moved, move.before);
            if (status != CUI_BRIDGE_OK)
                return status;
            view->reorders++;
        }
        if (event.kind != CUI_BRIDGE_NOTIFY_CHANGE ||
            event.payload_kind != CUI_BRIDGE_PAYLOAD_SELECTION ||
            event.node.slot != view->list.slot)
            continue;
        for (size_t i = 0; i < PROJECT_COUNT; ++i) {
            if (event.payload.selected.slot != view->project[i].slot)
                continue;
            char detail[64];
            snprintf(detail, sizeof detail, "Selected: %s", projects[i]);
            status = cui_bridge_set_text(view->app, view->detail, detail);
            if (status != CUI_BRIDGE_OK)
                return status;
            view->current = i;
            break;
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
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
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Project workspace",
                                        .font_path_utf8 = font,
                                        .width = 560,
                                        .height = 380};
    cui_bridge_status status;
    workspace view = {.app = cui_bridge_create(&options, &status)};
    require(status);
    build_workspace(&view);
    if (font)
        status = cui_bridge_run(view.app, after_frame, &view);
    else {
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect hit;
        require(cui_bridge_node_bounds(view.app, view.project[1], &hit));
        const float x = hit.x + hit.width / 2, y = hit.y + hit.height / 2;
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_DOWN, x, y));
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_UP, x, y));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        cui_bridge_rect first, second;
        require(cui_bridge_node_bounds(view.app, view.overview, &first));
        require(cui_bridge_node_bounds(view.app, view.activity, &second));
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_DOWN,
                                         first.x + first.width / 2, first.y + first.height / 2));
        const float end_x = second.x + .8f * second.width, end_y = second.y + second.height / 2;
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_MOVE, end_x, end_y));
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_UP, end_x, end_y));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_node_bounds(view.app, view.overview, &first));
        require(cui_bridge_node_bounds(view.app, view.activity, &second));
        if (view.current != 1 || view.reorders != 1 || first.x <= second.x)
            status = CUI_BRIDGE_INVALID_STATE;
        require(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_LEFT,
                                     CUI_BRIDGE_MOD_ALT | CUI_BRIDGE_MOD_SHIFT, 0));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_node_bounds(view.app, view.overview, &first));
        require(cui_bridge_node_bounds(view.app, view.activity, &second));
        if (view.reorders != 2 || first.x >= second.x)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
