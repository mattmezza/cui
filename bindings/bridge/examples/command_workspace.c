/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { WORKSPACE_SEARCH, WORKSPACE_QUICK_ACTIONS, WORKSPACE_APP_FILTERED } workspace_mode;
typedef struct {
    cui_bridge_app *app;
    cui_bridge_node trigger, dialog, command, status, clear, suggestion;
    workspace_mode mode;
    unsigned activations, exports, cancel_requests;
} workspace;
enum { OPEN_DASHBOARD = 1, EXPORT_MONTHLY_REPORT };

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

static int same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void update_suggestion(workspace *view, bool show) {
    if (show && !view->suggestion.slot) {
        /* An application alias, unrelated to the displayed result's label. */
        view->suggestion =
            add(view->app, view->command, CUI_BRIDGE_ITEM, "Download the latest report");
        require(cui_bridge_command_item_set_action_v1(view->app, view->suggestion,
                                                      EXPORT_MONTHLY_REPORT, 0, 0, NULL, 0));
        require(cui_bridge_command_set_highlight_v1(view->app, view->command, view->suggestion));
    } else if (!show && view->suggestion.slot) {
        require(cui_bridge_node_remove(view->app, view->suggestion));
        view->suggestion = (cui_bridge_node){0};
    }
}

static cui_bridge_status after_step(void *user) {
    workspace *view = user;
    cui_bridge_collection_notification_v1 record;
    const uint64_t mask = CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2 |
                          CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2 | CUI_BRIDGE_VALUE_COMMAND_V1;
    uint32_t required, selected_count;
    char query[4097];
    bool query_changed = false, suggest_export = false;
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
            view->app, sizeof record, mask, &record, query, sizeof query, &required, NULL, 0,
            &selected_count, NULL);
        if (status == CUI_BRIDGE_EMPTY) {
            if (query_changed)
                update_suggestion(view, suggest_export);
            return CUI_BRIDGE_OK;
        }
        if (status != CUI_BRIDGE_OK)
            return status;
        const cui_bridge_notification_v1 *event = &record.notification;
        if (view->mode == WORKSPACE_APP_FILTERED &&
            event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND &&
            event->payload.command.reason == CUI_BRIDGE_COMMAND_QUERY_V1) {
            query_changed = true;
            suggest_export = !strcmp(query, "month-end");
        }
        if (event->kind == CUI_BRIDGE_NOTIFY_REQUEST &&
            event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL &&
            same_node(event->node, view->command)) {
            view->cancel_requests++;
            require(
                cui_bridge_dialog_close_v1(view->app, view->dialog, CUI_BRIDGE_SURFACE_CANCELLED));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   same_node(event->node, view->trigger)) {
            require(cui_bridge_set_open(view->app, view->dialog, 1));
            require(cui_bridge_command_request_focus_v1(view->app, view->command));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(event->node, view->clear))
            require(cui_bridge_set_text(view->app, view->command, ""));
        if (event->kind != CUI_BRIDGE_NOTIFY_ACTIVATE)
            continue;
        char item_title[48], label[64];
        const char *title;
        if (event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_ACTION) {
            switch (event->payload.command_action.action) {
            case OPEN_DASHBOARD:
                title = "Open dashboard";
                break;
            case EXPORT_MONTHLY_REPORT:
                title = "Export monthly report";
                view->exports++;
                break;
            default:
                continue;
            }
        } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND &&
                   event->payload.command.reason == CUI_BRIDGE_COMMAND_ACTIVATE_V1) {
            status = cui_bridge_get_text(view->app, event->node, item_title, sizeof item_title,
                                         &required);
            if (status != CUI_BRIDGE_OK)
                return status;
            title = item_title;
        } else
            continue;
        snprintf(label, sizeof label, "Last action: %s", title);
        status = cui_bridge_set_text(view->app, view->status, label);
        if (status != CUI_BRIDGE_OK)
            return status;
        puts(label);
        view->activations++;
    }
}

static void advance(workspace *view) {
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
}

static void click(workspace *view, cui_bridge_rect bounds) {
    float x = bounds.x + .8f * bounds.width, y = bounds.y + .5f * bounds.height;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    advance(view);
}

static void escape(workspace *view) {
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
    advance(view);
}

int main(int argc, char **argv) {
    const char *font = NULL;
    workspace_mode mode = WORKSPACE_SEARCH;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--native") && !font && i + 1 < argc)
            font = argv[++i];
        else if (!strcmp(argv[i], "--quick-actions") && mode == WORKSPACE_SEARCH)
            mode = WORKSPACE_QUICK_ACTIONS;
        else if (!strcmp(argv[i], "--app-filtered") && mode == WORKSPACE_SEARCH)
            mode = WORKSPACE_APP_FILTERED;
        else
            return EXIT_FAILURE;
    }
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
    workspace view = {.app = cui_bridge_create(&options, &status), .mode = mode};
    require(status);
    cui_bridge_node root = add(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    view.trigger = add(view.app, root, CUI_BRIDGE_BUTTON, "Open command palette");
    view.status = add(view.app, root, CUI_BRIDGE_LABEL, "Choose a command to see its result");
    view.dialog = add(view.app, root, CUI_BRIDGE_DIALOG, "Command palette");
    require(cui_bridge_set_text(view.app, view.dialog, "Command palette"));
    const cui_bridge_dialog_config_v1 placement = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1 |
                                                            CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1,
                                                   .width = 550};
    require(cui_bridge_dialog_configure_v1(view.app, view.dialog, sizeof placement, &placement));
    view.command = add(view.app, view.dialog, CUI_BRIDGE_COMMAND, "Workspace actions");
    require(cui_bridge_command_set_cancel_requests_v1(view.app, view.command, 1));
    require(cui_bridge_set_visual_size(view.app, view.command, -1, 300));
    if (mode == WORKSPACE_QUICK_ACTIONS)
        require(cui_bridge_command_set_presentation_v1(view.app, view.command,
                                                       CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1 |
                                                           CUI_BRIDGE_COMMAND_BORDERLESS_V1));
    else if (mode == WORKSPACE_APP_FILTERED)
        require(cui_bridge_command_set_presentation_v1(view.app, view.command,
                                                       CUI_BRIDGE_COMMAND_DISABLE_FILTER_V1));
    cui_bridge_node header, footer, empty;
    require(cui_bridge_command_slot_create_v1(view.app, view.command, CUI_BRIDGE_COMMAND_HEADER_V1,
                                              "Workspace header", &header));
    const char *hint = mode == WORKSPACE_QUICK_ACTIONS ? "Choose a workspace action"
                       : mode == WORKSPACE_APP_FILTERED
                           ? "Search for month-end to see a suggested action"
                           : "Find a workspace action";
    (void)add(view.app, header, CUI_BRIDGE_LABEL, hint);
    if (mode != WORKSPACE_QUICK_ACTIONS) {
        require(cui_bridge_command_slot_create_v1(
            view.app, view.command, CUI_BRIDGE_COMMAND_FOOTER_V1, "Search tools", &footer));
        cui_bridge_node advice = add(view.app, footer, CUI_BRIDGE_COLUMN, "Search tips");
        cui_bridge_node tools = add(view.app, footer, CUI_BRIDGE_COLUMN, "Query actions");
        cui_bridge_node caption =
            add(view.app, advice, CUI_BRIDGE_LABEL, "Use a shorter search to see more actions.");
        const cui_bridge_label_layout_v1 caption_layout = {
            .struct_size = sizeof caption_layout,
            .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
            .width = -1,
        };
        require(cui_bridge_label_configure_layout_v1(view.app, caption, &caption_layout));
        view.clear = add(view.app, tools, CUI_BRIDGE_BUTTON, "Clear search");
        const cui_bridge_responsive_pane_v1 panes[] = {
            {.pane = advice, .minimum = 200, .grow = 1},
            {.pane = tools, .minimum = 120},
        };
        require(cui_bridge_set_gap(view.app, footer, 12));
        require(cui_bridge_set_responsive_panes_v1(view.app, footer, panes, 2));
    }
    require(cui_bridge_command_slot_create_v1(view.app, view.command, CUI_BRIDGE_COMMAND_EMPTY_V1,
                                              "Empty results", &empty));
    cui_bridge_node advice = add(view.app, empty, CUI_BRIDGE_TEXT_VIEW, "Search suggestions");
    require(cui_bridge_set_text(view.app, advice,
                                "Try searching for reports or preferences. Clear search to see "
                                "all workspace actions again."));
    require(cui_bridge_set_visual_size(view.app, advice, -1, 58));
    cui_bridge_node dashboard = add(view.app, view.command, CUI_BRIDGE_ITEM, "Open dashboard");
    require(
        cui_bridge_command_item_set_action_v1(view.app, dashboard, OPEN_DASHBOARD, 0, 0, NULL, 0));

    cui_bridge_node reports, account, divider;
    require(cui_bridge_command_group_create_v1(view.app, view.command, "Reports", &reports));
    require(cui_bridge_command_separator_create_v1(view.app, view.command, reports,
                                                   "Reports divider", &divider));
    (void)add(view.app, reports, CUI_BRIDGE_ITEM, "Open scheduled reports");
    cui_bridge_node export = add(view.app, reports, CUI_BRIDGE_ITEM, "Export monthly report");
    require(cui_bridge_command_item_set_action_v1(view.app, export, EXPORT_MONTHLY_REPORT, 0, 0,
                                                  NULL, 0));
    require(cui_bridge_set_detail_text(view.app, export, "CSV spreadsheet"));
    cui_bridge_node export_content;
    require(cui_bridge_command_item_content_create_v1(view.app, export, 42, "Export result",
                                                      &export_content));
    require(cui_bridge_set_gap(view.app, export_content, 16));
    cui_bridge_node labels = add(view.app, export_content, CUI_BRIDGE_COLUMN, "Export labels");
    cui_bridge_node label = add(view.app, labels, CUI_BRIDGE_LABEL, "Export title");
    require(cui_bridge_set_text(view.app, label, "Export monthly report"));
    cui_bridge_node detail = add(view.app, labels, CUI_BRIDGE_COLUMN, "Export detail");
    require(cui_bridge_set_text_defaults_v1(view.app, detail, 12, 0, 0));
    (void)add(view.app, detail, CUI_BRIDGE_LABEL, "Download the current month's report");
    cui_bridge_node format = add(view.app, export_content, CUI_BRIDGE_BADGE, "Export format");
    require(cui_bridge_set_text(view.app, format, "CSV"));
    require(cui_bridge_command_group_create_v1(view.app, view.command, "Account", &account));
    (void)add(view.app, account, CUI_BRIDGE_ITEM, "Open preferences");
    cui_bridge_node billing = add(view.app, account, CUI_BRIDGE_ITEM, "Manage billing");
    require(cui_bridge_set_disabled(view.app, billing, 1));
    if (font)
        status = cui_bridge_run(view.app, after_step, &view);
    else {
        advance(&view);
        cui_bridge_rect button;
        require(cui_bridge_node_bounds(view.app, view.trigger, &button));
        click(&view, button);
        advance(&view);
        if (mode == WORKSPACE_SEARCH) {
            require(cui_bridge_set_text(view.app, view.command, "no such action"));
            advance(&view);
            require(cui_bridge_node_bounds(view.app, view.clear, &button));
            click(&view, button);
            char query[32];
            uint32_t needed;
            require(cui_bridge_get_text(view.app, view.command, query, sizeof query, &needed));
            if (query[0])
                require(CUI_BRIDGE_INVALID_STATE);
            require(cui_bridge_set_text(view.app, view.command, "csv"));
            advance(&view);
        } else if (mode == WORKSPACE_APP_FILTERED) {
            require(cui_bridge_set_text(view.app, view.command, "month-end"));
            advance(&view);
            advance(&view);
        }
        cui_bridge_rect row;
        require(cui_bridge_command_item_bounds(view.app, view.command, export, &row));
        if (mode == WORKSPACE_APP_FILTERED) {
            cui_bridge_node highlighted;
            require(cui_bridge_get_selected(view.app, view.command, &highlighted));
            if (!view.suggestion.slot || !same_node(highlighted, view.suggestion))
                require(CUI_BRIDGE_INVALID_STATE);
            require(
                cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
            advance(&view);
        } else {
            require(cui_bridge_node_bounds(view.app, format, &button));
            click(&view, button);
        }
        uint32_t open;
        if (mode != WORKSPACE_QUICK_ACTIONS) {
            escape(&view);
            require(cui_bridge_get_open(view.app, view.dialog, &open));
            if (!open || view.cancel_requests || view.suggestion.slot)
                require(CUI_BRIDGE_INVALID_STATE);
        }
        escape(&view);
        advance(&view);
        require(cui_bridge_get_open(view.app, view.dialog, &open));
        if (row.width <= 380 || row.height <= 42 || view.activations != 1 || view.exports != 1 ||
            view.cancel_requests != 1 || open)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
