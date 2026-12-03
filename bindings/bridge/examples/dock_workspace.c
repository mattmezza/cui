/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node dock, overview, activity, open_button, close_button, report;
    cui_bridge_node sidebar, overview_route, activity_route;
    cui_bridge_node refresh_button, reset_refreshes, refresh_status, overview_title;
    cui_bridge_node accent, accent_summary;
    cui_bridge_node activity_filter, mentions, activity_status, review_date, review_status;
    bool overview_renamed;
    cui_bridge_node close_dialog, keep_button, discard_button, pending_close;
    uint64_t pending_window_close;
    unsigned sequence, refreshes;
    bool split, native;
} workspace;

static cui_bridge_status add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, cui_bridge_node *node) {
    cui_bridge_status status = cui_bridge_node_create(app, parent, kind, key, node);
    if (status == CUI_BRIDGE_OK && (kind == CUI_BRIDGE_LABEL || kind == CUI_BRIDGE_BUTTON))
        status = cui_bridge_set_text(app, *node, key);
    return status;
}

static cui_bridge_status create_panel(workspace *view, const char *title, const char *body,
                                      cui_bridge_node *out) {
    cui_bridge_node panel, label;
    cui_bridge_status status = add(view->app, view->dock, CUI_BRIDGE_ITEM, title, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;

    char label_key[40];
    snprintf(label_key, sizeof label_key, "%s body", title);
    status = cui_bridge_node_create(view->app, panel, CUI_BRIDGE_LABEL, label_key, &label);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(view->app, label, body);
    if (status == CUI_BRIDGE_OK)
        *out = panel;
    else
        (void)cui_bridge_node_remove(view->app, panel);
    return status;
}

static cui_bridge_status build_navigation(workspace *view, cui_bridge_node root) {
    cui_bridge_app *app = view->app;
    cui_bridge_node header, footer;
    cui_bridge_status status;
    if ((status = add(app, root, CUI_BRIDGE_SIDEBAR, "Workspace navigation", &view->sidebar)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->sidebar, 176, -1)) != CUI_BRIDGE_OK ||
        (status = add(app, view->sidebar, CUI_BRIDGE_ITEM, "Overview page",
                      &view->overview_route)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->overview_route, "Overview")) != CUI_BRIDGE_OK ||
        (status = add(app, view->sidebar, CUI_BRIDGE_ITEM, "Activity page",
                      &view->activity_route)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->activity_route, "Activity")) != CUI_BRIDGE_OK ||
        (status =
             cui_bridge_sidebar_slot_create_v1(app, view->sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1,
                                               "Open actions", &header)) != CUI_BRIDGE_OK ||
        (status = add(app, header, CUI_BRIDGE_BUTTON, "Open report", &view->open_button)) !=
            CUI_BRIDGE_OK ||
        (status =
             cui_bridge_sidebar_slot_create_v1(app, view->sidebar, CUI_BRIDGE_SIDEBAR_FOOTER_V1,
                                               "Close shortcuts", &footer)) != CUI_BRIDGE_OK)
        return status;
    return add(app, footer, CUI_BRIDGE_BUTTON, "Close panel", &view->close_button);
}

static cui_bridge_status build_activity_toolbar(workspace *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node tools, all;
    cui_bridge_status status;
    if ((status = cui_bridge_dock_panel_toolbar_create_v1(app, view->activity, "Activity tools",
                                                          &tools)) != CUI_BRIDGE_OK ||
        (status = add(app, tools, CUI_BRIDGE_SELECT, "Activity filter", &view->activity_filter)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->activity_filter, "Activity filter")) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->activity_filter, 132, 0)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->activity_filter, CUI_BRIDGE_SIZE_SM)) !=
            CUI_BRIDGE_OK ||
        (status = add(app, view->activity_filter, CUI_BRIDGE_ITEM, "All activity", &all)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, all, "All activity")) != CUI_BRIDGE_OK ||
        (status = add(app, view->activity_filter, CUI_BRIDGE_ITEM, "Mentions", &view->mentions)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->mentions, "Mentions")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_selected(app, view->activity_filter, all)) != CUI_BRIDGE_OK)
        return status;
    if ((status = add(app, view->activity, CUI_BRIDGE_LABEL, "Showing all activity",
                      &view->activity_status)) != CUI_BRIDGE_OK ||
        (status = add(app, tools, CUI_BRIDGE_DATE_PICKER, "Review date", &view->review_date)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->review_date, CUI_BRIDGE_SIZE_SM)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->review_date, 120, 0)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_date(app, view->review_date, (cui_bridge_date){2026, 12, 1})) !=
            CUI_BRIDGE_OK)
        return status;
    return add(app, view->activity, CUI_BRIDGE_LABEL, "Review due 2026-12-01",
               &view->review_status);
}

static cui_bridge_status build(workspace *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root, footer, overview_tools;
    cui_bridge_status status;
    const cui_bridge_input_layout_v1 title = {.struct_size = sizeof title,
                                              .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
                                              .width = 96,
                                              .design_size = CUI_BRIDGE_SIZE_SM};
    const cui_bridge_dialog_config_v1 dialog = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
                                                .width = 340};
    if ((status = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "Workspace", &root)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_gap(app, root, 12)) != CUI_BRIDGE_OK ||
        (status = build_navigation(view, root)) != CUI_BRIDGE_OK ||
        (status = add(app, root, CUI_BRIDGE_DOCK, "Reports", &view->dock)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_dock_enable_live_panels_v1(app, view->dock)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->dock, -1, -1)) != CUI_BRIDGE_OK ||
        (status = create_panel(view, "Overview", "Reports and workspace activity",
                               &view->overview)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_dock_panel_toolbar_create_v1(app, view->overview, "Overview tools",
                                                          &overview_tools)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_gap(app, overview_tools, 8)) != CUI_BRIDGE_OK ||
        (status = add(app, overview_tools, CUI_BRIDGE_DROPDOWN_BUTTON, "Refresh",
                      &view->refresh_button)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->refresh_button, "Refresh")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_detail_text(app, view->refresh_button, "Refresh actions")) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->refresh_button, 88, 0)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->refresh_button, CUI_BRIDGE_SIZE_SM)) !=
            CUI_BRIDGE_OK ||
        (status = add(app, view->refresh_button, CUI_BRIDGE_ITEM, "Reset counter",
                      &view->reset_refreshes)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->reset_refreshes, "Reset")) != CUI_BRIDGE_OK ||
        (status = add(app, overview_tools, CUI_BRIDGE_INPUT, "Overview title",
                      &view->overview_title)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_input_configure_layout_v1(app, view->overview_title, &title)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_input_set_placeholder_v1(app, view->overview_title, "Rename tab")) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_input_set_submit_notifications_v1(app, view->overview_title, 1)) !=
            CUI_BRIDGE_OK ||
        (status = add(app, view->overview, CUI_BRIDGE_LABEL, "Summary ready",
                      &view->refresh_status)) != CUI_BRIDGE_OK ||
        (status = add(app, overview_tools, CUI_BRIDGE_COLOR_PICKER, "Accent", &view->accent)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->accent, 72, 0)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_color_rgba(app, view->accent, UINT32_C(0x3c82f6ff))) !=
            CUI_BRIDGE_OK ||
        (status = add(app, view->overview, CUI_BRIDGE_LABEL, "Report accent #3C82F6FF",
                      &view->accent_summary)) != CUI_BRIDGE_OK ||
        (status = create_panel(view, "Activity", "Your latest workspace activity",
                               &view->activity)) != CUI_BRIDGE_OK ||
        (status = build_activity_toolbar(view)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_dock_set_panel_controls_v1(
             app, view->activity, CUI_BRIDGE_DOCK_ZOOM_MENU_V1, 0)) != CUI_BRIDGE_OK ||
        (status = add(app, root, CUI_BRIDGE_DIALOG, "Confirm close", &view->close_dialog)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_dialog_configure_v1(app, view->close_dialog, sizeof dialog,
                                                 &dialog)) != CUI_BRIDGE_OK ||
        (status =
             cui_bridge_dialog_slot_create_v1(app, view->close_dialog, CUI_BRIDGE_DIALOG_FOOTER_V1,
                                              "Close actions", &footer)) != CUI_BRIDGE_OK ||
        (status = add(app, footer, CUI_BRIDGE_BUTTON, "Keep open", &view->keep_button)) !=
            CUI_BRIDGE_OK ||
        (status = add(app, footer, CUI_BRIDGE_BUTTON, "Discard changes", &view->discard_button)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_dialog_set_action_v1(
             app, view->keep_button, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1)) != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_dialog_set_action_v1(app, view->discard_button,
                                           CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1);
}

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status show_close_dialog(workspace *view, const char *title, const char *detail) {
    cui_bridge_status status = cui_bridge_set_text(view->app, view->close_dialog, title);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_detail_text(view->app, view->close_dialog, detail);
    return status == CUI_BRIDGE_OK ? cui_bridge_set_open(view->app, view->close_dialog, 1) : status;
}

static cui_bridge_status begin_close(workspace *view, cui_bridge_node panel) {
    if (!panel.slot || view->pending_close.slot || view->pending_window_close)
        return CUI_BRIDGE_OK;
    cui_bridge_status status = show_close_dialog(
        view, "Close this panel?", "Unsaved changes in this panel will be discarded.");
    if (status == CUI_BRIDGE_OK)
        view->pending_close = panel;
    return status;
}

static cui_bridge_status begin_window_close(workspace *view) {
    if (!view->native || view->pending_close.slot || view->pending_window_close)
        return CUI_BRIDGE_OK;
    cui_bridge_window_close_request_v1 request;
    cui_bridge_status status =
        cui_bridge_get_window_close_request_v1(view->app, sizeof request, &request);
    if (status == CUI_BRIDGE_EMPTY)
        return CUI_BRIDGE_OK;
    if (status == CUI_BRIDGE_OK)
        status = show_close_dialog(view, "Close the reports workspace?",
                                   "Unsaved changes in this window will be discarded.");
    if (status == CUI_BRIDGE_OK)
        view->pending_window_close = request.request_id;
    return status;
}

static cui_bridge_status after_step(void *user) {
    workspace *view = user;
    cui_bridge_app *app = view->app;
    cui_bridge_status status;
    if (!view->split) {
        status =
            cui_bridge_dock_move_split(app, view->dock, view->activity, view->overview, 0, .45, 0);
        if (status != CUI_BRIDGE_OK)
            return status;
        status = cui_bridge_dock_activate(app, view->dock, view->activity);
        if (status != CUI_BRIDGE_OK)
            return status;
        view->split = true;
    }
    cui_bridge_collection_notification_v1 record;
    uint32_t bytes, selected;
    char text[4097]; /* The retained single-line editor's maximum, including NUL. */
    while ((status = cui_bridge_poll_collection_notification_v2(
                app, sizeof record,
                CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
                    CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_DATE_V1 |
                    CUI_BRIDGE_VALUE_COLOR_RGBA_V1,
                &record, text, sizeof text, &bytes, NULL, 0, &selected, NULL)) == CUI_BRIDGE_OK) {
        cui_bridge_notification_v1 event = record.notification;
        if (event.kind == CUI_BRIDGE_NOTIFY_REQUEST && same(event.node, view->dock) &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST) {
            status = begin_close(view, event.payload.dock_close_request.panel);
        } else if (event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
                   same(event.node, view->close_dialog)) {
            bool accepted = event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE &&
                            event.payload.surface_result == CUI_BRIDGE_SURFACE_ACCEPTED;
            if (view->pending_window_close) {
                status = cui_bridge_resolve_window_close_request_v1(app, view->pending_window_close,
                                                                    accepted);
                view->pending_window_close = 0;
                if (status == CUI_BRIDGE_OK && accepted)
                    return CUI_BRIDGE_CLOSED;
            } else if (view->pending_close.slot && accepted) {
                status = cui_bridge_node_remove(app, view->pending_close);
                if (status == CUI_BRIDGE_STALE_HANDLE)
                    status = CUI_BRIDGE_OK;
            }
            view->pending_close = (cui_bridge_node){0};
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   same(event.node, view->open_button)) {
            char key[32];
            snprintf(key, sizeof key, "Report %u", view->sequence + 1);
            status = create_panel(view, key, "Monthly account report", &view->report);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_dock_set_panel_closable_v1(app, view->report, 1);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_dock_set_panel_controls_v1(
                    app, view->report, CUI_BRIDGE_DOCK_ZOOM_MENU_V1,
                    CUI_BRIDGE_DOCK_PANEL_CLOSE_MENU_ONLY_V1);
            if (status == CUI_BRIDGE_OK) {
                ++view->sequence;
                status = cui_bridge_dock_activate(app, view->dock, view->report);
            }
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   same(event.node, view->close_button)) {
            cui_bridge_node current;
            status = cui_bridge_dock_get_active(app, view->dock, &current);
            if (status == CUI_BRIDGE_OK)
                status = begin_close(view, current);
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   same(event.node, view->refresh_button)) {
            if (event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
                if (same(event.payload.menu_command.command, view->reset_refreshes)) {
                    view->refreshes = 0;
                    status = cui_bridge_set_text(app, view->refresh_status, "Counter reset");
                }
            } else {
                char label[48];
                snprintf(label, sizeof label, "Refreshed %u times", ++view->refreshes);
                status = cui_bridge_set_text(app, view->refresh_status, label);
            }
        } else if (event.kind == CUI_BRIDGE_NOTIFY_SUBMIT &&
                   same(event.node, view->overview_title) && bytes > 1) {
            status = cui_bridge_set_text(app, view->overview, text);
            if (status == CUI_BRIDGE_OK)
                view->overview_renamed = true;
        } else if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   event.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_RGBA &&
                   same(event.node, view->accent)) {
            char summary[48];
            snprintf(summary, sizeof summary, "Report accent #%08" PRIX32,
                     event.payload.color_rgba);
            status = cui_bridge_set_text(app, view->accent_summary, summary);
        } else if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE &&
                   same(event.node, view->review_date)) {
            const cui_bridge_date date = event.payload.date;
            char review[48];
            snprintf(review, sizeof review, "Review due %04d-%02d-%02d", date.year, date.month,
                     date.day);
            status = cui_bridge_set_text(app, view->review_status, review);
        } else if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   same(event.node, view->activity_filter)) {
            cui_bridge_node selected_filter;
            status = cui_bridge_get_selected(app, view->activity_filter, &selected_filter);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_set_text(app, view->activity_status,
                                             same(selected_filter, view->mentions)
                                                 ? "Showing mentions"
                                                 : "Showing all activity");
        } else if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE && same(event.node, view->sidebar)) {
            cui_bridge_node route;
            status = cui_bridge_get_selected(app, view->sidebar, &route);
            if (status == CUI_BRIDGE_OK && same(route, view->overview_route))
                status = cui_bridge_dock_activate(app, view->dock, view->overview);
            if (status == CUI_BRIDGE_OK && same(route, view->activity_route))
                status = cui_bridge_dock_activate(app, view->dock, view->activity);
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? begin_window_close(view) : status;
}

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static void click_bounds(workspace *view, cui_bridge_rect bounds) {
    const float x = bounds.x + bounds.width * .5f, y = bounds.y + bounds.height * .5f;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
}

static void click(workspace *view, cui_bridge_node button) {
    cui_bridge_rect bounds;
    require(cui_bridge_node_bounds(view->app, button, &bounds));
    click_bounds(view, bounds);
}

static cui_bridge_status test_workspace(workspace *view) {
    require(cui_bridge_step(view->app, .016f));
    cui_bridge_rect navigation, dock;
    require(cui_bridge_node_bounds(view->app, view->sidebar, &navigation));
    require(cui_bridge_node_bounds(view->app, view->dock, &dock));
    if (dock.x != navigation.x + navigation.width + 12 || dock.x + dock.width != 844 ||
        dock.y != navigation.y || dock.height != navigation.height || dock.y + dock.height != 424)
        return CUI_BRIDGE_INVALID_STATE;
    require(after_step(view));
    /* The split changes the toolbar geometry. Wait for the updated hit targets. */
    require(cui_bridge_step(view->app, .016f));
    require(cui_bridge_step(view->app, .016f));
    cui_bridge_rect refresh, refresh_menu;
    require(cui_bridge_dropdown_part_bounds(view->app, view->refresh_button, 0, &refresh));
    require(cui_bridge_dropdown_part_bounds(view->app, view->refresh_button, 1, &refresh_menu));
    click_bounds(view, refresh);
    if (view->refreshes != 1) {
        fprintf(stderr, "The primary Refresh action did not update the count.\n");
        return CUI_BRIDGE_INVALID_STATE;
    }
    click_bounds(view, refresh_menu);
    click(view, view->reset_refreshes);
    if (view->refreshes != 0) {
        fprintf(stderr, "The Reset menu command did not clear the count.\n");
        return CUI_BRIDGE_INVALID_STATE;
    }
    click(view, view->overview_title);
    require(cui_bridge_queue_text(view->app, "Account summary"));
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
    if (!view->overview_renamed)
        return CUI_BRIDGE_INVALID_STATE;
    click(view, view->accent);
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A,
                                 CUI_BRIDGE_MOD_CTRL, 0));
    require(cui_bridge_queue_text(view->app, "#008866"));
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
    char summary[48];
    uint32_t summary_bytes;
    require(cui_bridge_get_text(view->app, view->accent_summary, summary, sizeof summary,
                                &summary_bytes));
    if (strcmp(summary, "Report accent #008866FF"))
        return CUI_BRIDGE_INVALID_STATE;
    click(view, view->review_date);
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0));
    require(cui_bridge_step(view->app, .016f));
    require(cui_bridge_queue_key(view->app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
    require(cui_bridge_step(view->app, .016f));
    require(after_step(view));
    char review[48];
    uint32_t bytes;
    require(cui_bridge_get_text(view->app, view->review_status, review, sizeof review, &bytes));
    if (strcmp(review, "Review due 2026-12-02"))
        return CUI_BRIDGE_INVALID_STATE;

    click(view, view->open_button);
    require(cui_bridge_step(view->app, .016f));

    cui_bridge_node active;
    cui_bridge_rect activity, report;
    require(cui_bridge_dock_get_active(view->app, view->dock, &active));
    require(cui_bridge_dock_panel_bounds(view->app, view->dock, view->activity, &activity));
    require(cui_bridge_dock_panel_bounds(view->app, view->dock, view->report, &report));
    if (!same(view->report, active) || report.x <= activity.x || report.y != activity.y)
        return CUI_BRIDGE_INVALID_STATE;

    cui_bridge_node first_report = view->report;
    click(view, view->open_button);
    require(cui_bridge_dock_get_active(view->app, view->dock, &active));
    if (same(first_report, active) || !same(view->report, active))
        return CUI_BRIDGE_INVALID_STATE;

    click(view, view->close_button);
    require(cui_bridge_step(view->app, .016f));
    click(view, view->keep_button);
    require(cui_bridge_step(view->app, .016f));
    require(cui_bridge_dock_get_active(view->app, view->dock, &active));
    if (!same(view->report, active))
        return CUI_BRIDGE_INVALID_STATE;

    click(view, view->close_button);
    require(cui_bridge_step(view->app, .016f));
    click(view, view->discard_button);
    require(cui_bridge_step(view->app, .016f));
    require(cui_bridge_dock_get_active(view->app, view->dock, &active));
    if (!same(first_report, active))
        return CUI_BRIDGE_INVALID_STATE;
    click(view, view->close_button);
    require(cui_bridge_step(view->app, .016f));
    click(view, view->discard_button);
    require(cui_bridge_step(view->app, .016f));
    require(cui_bridge_dock_get_active(view->app, view->dock, &active));
    if (!same(view->activity, active))
        return CUI_BRIDGE_INVALID_STATE;
    puts("Kept a report open on cancellation, then confirmed both report closures.");
    return CUI_BRIDGE_OK;
}

static cui_bridge_status reopen_workspace(workspace *original, const cui_bridge_options *options) {
    uint32_t bytes;
    cui_bridge_status status =
        cui_bridge_dock_save_layout_v1(original->app, original->dock, NULL, 0, &bytes);
    if (status != CUI_BRIDGE_CAPACITY)
        return status;
    uint8_t *layout = malloc(bytes);
    if (!layout)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    require(cui_bridge_dock_save_layout_v1(original->app, original->dock, layout, bytes, &bytes));

    workspace reopened = {.app = cui_bridge_create(options, &status)};
    require(status);
    require(build(&reopened));
    /* The app has recreated the saved panels. Restore before first paint. */
    require(cui_bridge_dock_restore_layout_v1(reopened.app, reopened.dock, layout, bytes));
    free(layout);

    require(cui_bridge_step(reopened.app, .016f));
    cui_bridge_node active;
    cui_bridge_rect overview, activity;
    require(cui_bridge_dock_get_active(reopened.app, reopened.dock, &active));
    require(
        cui_bridge_dock_panel_bounds(reopened.app, reopened.dock, reopened.overview, &overview));
    require(
        cui_bridge_dock_panel_bounds(reopened.app, reopened.dock, reopened.activity, &activity));
    cui_bridge_destroy(reopened.app);
    if (!same(active, reopened.activity) || overview.x >= activity.x)
        return CUI_BRIDGE_INVALID_STATE;
    puts("Restored the saved split and active tab in a fresh workspace.");
    return CUI_BRIDGE_OK;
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
        .title_utf8 = "Reports workspace",
        .font_path_utf8 = font,
        .width = 860,
        .height = 440,
    };
    cui_bridge_status status;
    workspace view = {.app = cui_bridge_create(&options, &status), .native = font != NULL};
    require(status);
    status = build(&view);
    if (status == CUI_BRIDGE_OK && font)
        status = cui_bridge_set_window_close_guard_v1(view.app, 1);
    if (status == CUI_BRIDGE_OK && font)
        status = cui_bridge_run(view.app, after_step, &view);
    if (status == CUI_BRIDGE_OK && !font) {
        status = test_workspace(&view);
        if (status == CUI_BRIDGE_OK)
            status = reopen_workspace(&view, &options);
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
