/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const page_names[] = {"Overview", "Projects", "Activity", "Reports", "Team",
                                         "Billing",  "Files",    "Usage",    "Help",    "Settings"};
static const char *const page_icons[] = {
    "layout-dashboard", "folder", "bell",  "chart-pie", "user",
    "file-text",        "file",   "gauge", "info",      "settings",
};
static const char *const page_summaries[] = {
    "Track your team's activity and open projects.",
    "Three projects are active in this workspace.",
    "The design team published the June update.",
    "Your weekly report is ready.",
    "Manage workspace members and invitations.",
    "Review invoices and payment details.",
    "Browse files shared with your team.",
    "Review the resources used by this workspace.",
    "Review the workspace guide before contacting support.\n\n"
    "**Navigation**\n\nUse the toolbar to collapse the sidebar. Select a route to change the page. "
    "The account menu stays at the bottom of the sidebar.\n\n"
    "**Workspaces**\n\nUse the workspace picker above the routes to switch between Harbor and "
    "Ferry. The Overview page opens in the selected workspace.\n\n"
    "**Account**\n\nOpen the account menu to check your current session or sign out. The compact "
    "sidebar exposes the same actions.\n\n"
    "**Contact**\n\nSelect and copy the passage you need before opening a support request.",
    "Manage the settings shared by your workspace.",
};
enum {
    OVERVIEW_PAGE = 0,
    PROJECTS_PAGE,
    ACTIVITY_PAGE,
    REPORTS_PAGE,
    PAGE_COUNT = sizeof page_names / sizeof page_names[0],
    ACCOUNT_PAGE = PAGE_COUNT
};

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node sidebar, toggle, page, title, summary, pages[PAGE_COUNT];
    cui_bridge_node workspace_name, workspace_picker, workspaces[2];
    cui_bridge_node account[2], account_settings[2], session_action[2];
    size_t current;
    bool signed_in;
} workspace;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "Workspace: %s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *label) {
    cui_bridge_node result;
    require(cui_bridge_node_create(app, parent, kind, key, &result));
    if (label)
        require(cui_bridge_set_text(app, result, label));
    return result;
}

static void build_account_control(workspace *view, cui_bridge_node parent, bool compact) {
    cui_bridge_app *app = view->app;
    cui_bridge_kind kind = compact ? CUI_BRIDGE_MENU : CUI_BRIDGE_DROPDOWN_BUTTON;
    cui_bridge_node menu = child(app, parent, kind, compact ? "account-compact" : "account-menu",
                                 compact ? "AM" : "Alex Morgan");
    view->account[compact] = menu;
    view->account_settings[compact] =
        child(app, menu, CUI_BRIDGE_ITEM, compact ? "compact-settings" : "account-settings",
              "Account settings");
    view->session_action[compact] = child(
        app, menu, CUI_BRIDGE_ITEM, compact ? "compact-session" : "account-session", "Sign out");
    require(cui_bridge_set_control_cursor_v1(app, menu, CUI_BRIDGE_CURSOR_POINTER_V1));
    require(cui_bridge_set_control_cursor_v1(app, view->account_settings[compact],
                                             CUI_BRIDGE_CURSOR_POINTER_V1));
    require(cui_bridge_set_control_cursor_v1(app, view->session_action[compact],
                                             CUI_BRIDGE_CURSOR_POINTER_V1));
    require(
        cui_bridge_set_design_size(app, menu, compact ? CUI_BRIDGE_SIZE_XS : CUI_BRIDGE_SIZE_SM));
    if (!compact) {
        require(cui_bridge_set_detail_text(app, menu, "Account actions"));
        require(cui_bridge_set_visual_size(app, menu, 152, 0));
    }
}

static void build_workspace(workspace *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    require(cui_bridge_set_gap(app, root, 14));
    cui_bridge_node bar = child(app, root, CUI_BRIDGE_ROW, "toolbar", NULL);
    require(cui_bridge_set_visual_size(app, bar, -1, 44));
    const cui_bridge_container_layout_v1 bar_layout = {
        .struct_size = sizeof bar_layout,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .align_y = CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1,
    };
    require(cui_bridge_set_container_layout_v1(app, bar, &bar_layout));
    view->toggle = child(app, bar, CUI_BRIDGE_BUTTON, "nav-toggle", "Collapse navigation");
    require(cui_bridge_set_button_variant(app, view->toggle, CUI_BRIDGE_BUTTON_OUTLINE));
    cui_bridge_node body = child(app, root, CUI_BRIDGE_ROW, "workspace-body", NULL);
    require(cui_bridge_set_visual_size(app, body, -1, -1));
    require(cui_bridge_set_gap(app, body, 24));
    view->sidebar = child(app, body, CUI_BRIDGE_SIDEBAR, "Workspace navigation", NULL);
    require(cui_bridge_set_visual_size(app, view->sidebar, 232, -1));
    const cui_bridge_scrollbar_style_v1 scrollbar = {
        .struct_size = sizeof scrollbar,
        .schema_version = 1,
        .visibility = CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1,
        .flags = CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1,
        .thickness = 6,
        .min_thumb = 24,
        .thumb_radius = 3,
    };
    require(cui_bridge_set_scrollbar_style_v1(app, view->sidebar, &scrollbar));

    cui_bridge_node header, footer, compact_header, compact_footer;
    require(cui_bridge_sidebar_slot_create_v1(app, view->sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1,
                                              "workspace-header", &header));
    require(cui_bridge_set_text_defaults_v1(app, header, 18, 0, 0));
    require(cui_bridge_set_gap(app, header, 8));
    view->workspace_name =
        child(app, header, CUI_BRIDGE_LABEL, "workspace-name", "Harbor Workspace");
    view->workspace_picker = child(app, header, CUI_BRIDGE_COMBOBOX, "Switch workspace", NULL);
    require(cui_bridge_set_detail_text(app, view->workspace_picker, "Switch workspace"));
    require(cui_bridge_set_design_size(app, view->workspace_picker, CUI_BRIDGE_SIZE_SM));
    view->workspaces[0] = child(app, view->workspace_picker, CUI_BRIDGE_ITEM, "harbor", "Harbor");
    view->workspaces[1] = child(app, view->workspace_picker, CUI_BRIDGE_ITEM, "ferry", "Ferry");
    require(cui_bridge_set_selected(app, view->workspace_picker, view->workspaces[0]));
    require(cui_bridge_sidebar_slot_create_v1(app, view->sidebar,
                                              CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1,
                                              "compact-header", &compact_header));
    cui_bridge_node logo =
        child(app, compact_header, CUI_BRIDGE_ICON, "workspace-logo", "building-2");
    require(cui_bridge_set_visual_size(app, logo, 20, 20));
    for (size_t i = 0; i < PAGE_COUNT; i++) {
        cui_bridge_node parent =
            i == ACTIVITY_PAGE || i == REPORTS_PAGE ? view->pages[PROJECTS_PAGE] : view->sidebar;
        view->pages[i] = child(app, parent, CUI_BRIDGE_ITEM, page_names[i], page_names[i]);
        cui_bridge_node icon =
            child(app, view->pages[i], CUI_BRIDGE_ICON, page_icons[i], page_icons[i]);
        require(cui_bridge_set_visual_size(app, icon, 16, 16));
    }
    require(cui_bridge_set_open(app, view->pages[PROJECTS_PAGE], 1));
    require(cui_bridge_set_selected(app, view->sidebar, view->pages[OVERVIEW_PAGE]));
    require(cui_bridge_sidebar_slot_create_v1(app, view->sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1,
                                              "workspace-footer", &footer));
    cui_bridge_node profile = child(app, footer, CUI_BRIDGE_ROW, "profile", NULL);
    require(cui_bridge_set_gap(app, profile, 8));
    cui_bridge_node avatar =
        child(app, profile, CUI_BRIDGE_AVATAR, "profile-avatar", "Alex Morgan");
    require(cui_bridge_set_visual_size(app, avatar, 32, 32));
    build_account_control(view, profile, false);
    require(cui_bridge_sidebar_slot_create_v1(app, view->sidebar,
                                              CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1,
                                              "compact-footer", &compact_footer));
    build_account_control(view, compact_footer, true);

    view->page = child(app, body, CUI_BRIDGE_COLUMN, "page", NULL);
    require(cui_bridge_set_visual_size(app, view->page, -1, -1));
    require(cui_bridge_set_gap(app, view->page, 10));
    cui_bridge_node title = child(app, view->page, CUI_BRIDGE_ROW, "title-style", NULL);
    require(cui_bridge_set_visual_size(app, title, -1, 40));
    require(cui_bridge_set_text_defaults_v1(app, title, 28, 0, 0));
    view->title = child(app, title, CUI_BRIDGE_LABEL, "page-title", page_names[0]);
    view->summary = child(app, view->page, CUI_BRIDGE_TEXT_VIEW, "page-summary", page_summaries[0]);
    require(cui_bridge_set_visual_size(app, view->summary, -1, -1));
    require(cui_bridge_set_scrollbar_style_v1(app, view->summary, &scrollbar));
}

static bool same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status open_page(workspace *view, size_t page) {
    bool account = page == ACCOUNT_PAGE;
    cui_bridge_status status =
        cui_bridge_set_text(view->app, view->title, account ? "Account" : page_names[page]);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(view->app, view->summary,
                                     !account          ? page_summaries[page]
                                     : view->signed_in ? "Alex Morgan · alex@example.com"
                                                       : "Signed out of the demo workspace.");
    if (status == CUI_BRIDGE_OK)
        view->current = page;
    return status;
}

static cui_bridge_status change_session(workspace *view) {
    view->signed_in = !view->signed_in;
    for (size_t i = 0; i < 2; ++i) {
        cui_bridge_status status =
            cui_bridge_set_disabled(view->app, view->account_settings[i], !view->signed_in);
        if (status == CUI_BRIDGE_OK)
            status = cui_bridge_set_text(view->app, view->session_action[i],
                                         view->signed_in ? "Sign out" : "Sign in");
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return open_page(view, ACCOUNT_PAGE);
}

static cui_bridge_status after_frame(void *user) {
    workspace *view = user;
    cui_bridge_notification_v1 notice;
    char text[4097];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(
                view->app, sizeof notice,
                CUI_BRIDGE_VALUE_COMBOBOX_V1 | CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                sizeof text, &required)) == CUI_BRIDGE_OK) {
        cui_bridge_event_ex event = notice.legacy;
        if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
            same_node(notice.node, view->workspace_picker)) {
            if (notice.payload.combobox.reason != CUI_BRIDGE_COMBOBOX_SELECTION_V1)
                continue;
            bool ferry = same_node(notice.payload.combobox.selected, view->workspaces[1]);
            status = cui_bridge_set_text(view->app, view->workspace_name,
                                         ferry ? "Ferry Workspace" : "Harbor Workspace");
            if (status == CUI_BRIDGE_OK)
                status =
                    cui_bridge_set_selected(view->app, view->sidebar, view->pages[OVERVIEW_PAGE]);
            if (status == CUI_BRIDGE_OK)
                status = open_page(view, OVERVIEW_PAGE);
        } else if (same_node(event.node, view->toggle)) {
            uint32_t open;
            status = cui_bridge_get_open(view->app, view->sidebar, &open);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_set_open(view->app, view->sidebar, !open);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_set_text(view->app, view->toggle,
                                             open ? "Expand navigation" : "Collapse navigation");
        } else if (same_node(event.node, view->account[0]) ||
                   same_node(event.node, view->account[1])) {
            size_t mode = same_node(event.node, view->account[1]);
            if (notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
                cui_bridge_node command = notice.payload.menu_command.command;
                if (same_node(command, view->account_settings[mode]))
                    status = open_page(view, ACCOUNT_PAGE);
                else if (same_node(command, view->session_action[mode]))
                    status = change_session(view);
            } else if (!mode && event.type == CUI_BRIDGE_EVENT_CLICK) {
                status = open_page(view, ACCOUNT_PAGE);
            }
        } else {
            for (size_t i = 0; i < PAGE_COUNT; i++)
                if (same_node(event.node, view->pages[i])) {
                    status = open_page(view, i);
                    break;
                }
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void headless_click_bounds(workspace *view, cui_bridge_rect rect) {
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_frame(view));
}

static void headless_click(workspace *view, cui_bridge_node node) {
    cui_bridge_rect rect;
    require(cui_bridge_node_bounds(view->app, node, &rect));
    headless_click_bounds(view, rect);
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
                                        .title_utf8 = "Harbor Workspace",
                                        .font_path_utf8 = font,
                                        .width = 720,
                                        .height = 440};
    cui_bridge_status status;
    workspace view = {.app = cui_bridge_create(&options, &status), .signed_in = true};
    require(status);
    build_workspace(&view);
    if (font) {
        status = cui_bridge_run(view.app, after_frame, &view);
    } else {
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect page, rail, document;
        require(cui_bridge_node_bounds(view.app, view.page, &page));
        require(cui_bridge_node_bounds(view.app, view.sidebar, &rail));
        require(cui_bridge_node_bounds(view.app, view.summary, &document));
        if (page.y != rail.y || page.height != rail.height || page.height <= 120 ||
            document.width != page.width || document.y != page.y + 50 ||
            document.y + document.height != page.y + page.height)
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click(&view, view.pages[ACTIVITY_PAGE]);
        if (view.current != ACTIVITY_PAGE)
            status = CUI_BRIDGE_INVALID_STATE;
        cui_bridge_rect profile, actions;
        require(cui_bridge_dropdown_part_bounds(view.app, view.account[0], 0, &profile));
        require(cui_bridge_dropdown_part_bounds(view.app, view.account[0], 1, &actions));
        headless_click_bounds(&view, profile);
        cui_bridge_node selected;
        require(cui_bridge_get_selected(view.app, view.sidebar, &selected));
        if (view.current != ACCOUNT_PAGE || !same_node(selected, view.pages[ACTIVITY_PAGE]))
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click_bounds(&view, actions);
        headless_click(&view, view.session_action[0]);
        if (view.signed_in)
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click(&view, view.toggle);
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_step(view.app, .016f));
        headless_click(&view, view.pages[OVERVIEW_PAGE]);
        if (view.current != OVERVIEW_PAGE)
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click(&view, view.account[1]);
        headless_click(&view, view.session_action[1]);
        require(cui_bridge_get_selected(view.app, view.sidebar, &selected));
        if (!view.signed_in || view.current != ACCOUNT_PAGE ||
            !same_node(selected, view.pages[OVERVIEW_PAGE]))
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click(&view, view.toggle);
        require(cui_bridge_step(view.app, .016f));
        require(cui_bridge_step(view.app, .016f));
        headless_click(&view, view.workspace_picker);
        require(cui_bridge_queue_text(view.app, "Ferr"));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        if (view.current != ACCOUNT_PAGE)
            status = CUI_BRIDGE_INVALID_STATE;
        headless_click(&view, view.workspaces[1]);
        char name[32];
        uint32_t bytes;
        require(cui_bridge_get_text(view.app, view.workspace_name, name, sizeof name, &bytes));
        if (strcmp(name, "Ferry Workspace") || view.current != OVERVIEW_PAGE)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
