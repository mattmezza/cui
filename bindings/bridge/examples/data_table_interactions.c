/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const headers[] = {"Subject", "Status", "Review"};
static const char *const messages[][2] = {
    {"Release notes", "Draft"}, {"Incident review", "Ready"}, {"Design feedback", ""}};
static const uint32_t keys[] = {101, 205, 309};
static const uint32_t notification_mask = CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 |
                                          CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 |
                                          CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1;

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node table, status, archive, subject_label, status_heading, review, watch, workflow;
    cui_bridge_node queued, team, release_actions, flag_release, hours_editor, note_editor;
    char saved_workflow[129], assigned_team[48];
    char review_note[4097];
    double review_hours;
    unsigned count, geometry_count, row_header_count, set_count, archived, review_count,
        watch_count, save_count, preview_count;
    uint32_t sort_column, sort_direction;
    bool multiple, pinned, custom_content, checked_workflow, live_footer, cell_layout;
    bool release_flagged;
} inbox;

static const char *message_cell(const inbox *view, unsigned row, unsigned column,
                                const char *hours) {
    if (column == 2)
        return row == 0 ? hours : row == 2 ? "Review note" : "";
    if (row == 0 && column == 1 && view->release_flagged)
        return "Flagged";
    if (view->cell_layout && row == 2 && column == 1)
        return view->assigned_team;
    return row == (view->cell_layout ? 1u : 2u) && column == 1 ? view->saved_workflow
                                                               : messages[row][column];
}

static cui_bridge_status show_rows(inbox *view, unsigned column, unsigned direction) {
    char hours[32];
    snprintf(hours, sizeof hours, "%.6g h", view->review_hours);
    unsigned order[] = {0, 1, 2};
    if (column && direction) {
        for (unsigned i = 1; i < 3; ++i)
            for (unsigned j = i; j > 0; --j) {
                int compare = strcmp(message_cell(view, order[j - 1], column - 1, hours),
                                     message_cell(view, order[j], column - 1, hours));
                if (direction == 1 ? compare <= 0 : compare >= 0)
                    break;
                unsigned swap = order[j];
                order[j] = order[j - 1];
                order[j - 1] = swap;
            }
    }
    const uint32_t columns = view->cell_layout ? 3 : 2;
    const char *cells[9];
    uint32_t row_keys[3];
    uint32_t count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (view->archived & (1u << order[i]))
            continue;
        row_keys[count] = keys[order[i]];
        for (uint32_t col = 0; col < columns; ++col)
            cells[columns * count + col] = message_cell(view, order[i], col, hours);
        ++count;
    }
    return cui_bridge_data_table_set_keyed(view->app, view->table, headers, columns, cells,
                                           row_keys, count);
}

static cui_bridge_status archive_selection(inbox *view) {
    cui_bridge_data_table_selection_pair_v1 selected[3];
    uint32_t count;
    cui_bridge_status status =
        cui_bridge_data_table_get_selection_set_v1(view->app, view->table, selected, 3, &count);
    if (status != CUI_BRIDGE_OK)
        return status;
    unsigned previous = view->archived;
    for (uint32_t row = 0; row < count; ++row)
        for (unsigned i = 0; i < 3; ++i)
            if (keys[i] == selected[row].row)
                view->archived |= 1u << i;
    status = show_rows(view, view->sort_column, view->sort_direction);
    if (status != CUI_BRIDGE_OK) {
        view->archived = previous;
        return status;
    }
    char summary[64];
    snprintf(summary, sizeof summary, "Archived %u %s", (unsigned)count,
             count == 1 ? "message" : "messages");
    return cui_bridge_set_text(view->app, view->status, summary);
}

static cui_bridge_status save_workflow(inbox *view, cui_bridge_node control, const char *text,
                                       uint32_t needed) {
    cui_bridge_node table;
    uint32_t row, column;
    cui_bridge_status status =
        cui_bridge_data_table_cell_control_address_v1(view->app, control, &table, &row, &column);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (table.slot != view->table.slot || table.generation != view->table.generation ||
        row != keys[view->cell_layout ? 1 : 2] || column != 1)
        return CUI_BRIDGE_OK;
    if (needed > sizeof view->saved_workflow)
        return cui_bridge_set_text(view->app, view->status,
                                   "Workflow status must fit in 128 UTF-8 bytes");
    memcpy(view->saved_workflow, text, needed);
    status = show_rows(view, view->sort_column, view->sort_direction);
    if (status != CUI_BRIDGE_OK)
        return status;
    ++view->save_count;
    return cui_bridge_set_text(view->app, view->status, "Saved workflow status");
}

static cui_bridge_status save_review_hours(inbox *view, cui_bridge_node control, double hours) {
    cui_bridge_node table;
    uint32_t row, column;
    cui_bridge_status status =
        cui_bridge_data_table_cell_control_address_v1(view->app, control, &table, &row, &column);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (table.slot != view->table.slot || table.generation != view->table.generation ||
        row != keys[0] || column != 2)
        return CUI_BRIDGE_INVALID_STATE;
    const double previous = view->review_hours;
    view->review_hours = hours;
    status = show_rows(view, view->sort_column, view->sort_direction);
    if (status != CUI_BRIDGE_OK) {
        view->review_hours = previous;
        return status;
    }
    return cui_bridge_set_text(view->app, view->status, "Updated review hours");
}

static cui_bridge_status after_frame(void *user) {
    inbox *view = user;
    cui_bridge_collection_notification_v1 collection;
    cui_bridge_data_table_selection_pair_v1 previous[3], value[3];
    cui_bridge_data_table_set_buffers_v1 sets = {previous, value, 3, 3, 0, 0};
    char text[4097];
    uint32_t needed, group_needed;
    const uint32_t mask =
        notification_mask | (view->multiple ? CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 : 0) |
        (view->checked_workflow || view->cell_layout ? CUI_BRIDGE_VALUE_SELECTION_V1 : 0) |
        (view->cell_layout ? CUI_BRIDGE_VALUE_COMBOBOX_V1 | CUI_BRIDGE_VALUE_MENU_COMMAND_V1 |
                                 CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1
                           : 0) |
        (view->custom_content || view->cell_layout ? CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1
                                                   : 0) |
        (view->custom_content ? CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 : 0);
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v1(
                view->app, sizeof collection, mask, &collection, text, sizeof text, &needed, NULL,
                0, &group_needed, &sets)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 event = collection.notification;
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT &&
            event.node.slot == view->note_editor.slot &&
            event.node.generation == view->note_editor.generation) {
            memcpy(view->review_note, text, needed);
            status = cui_bridge_set_text(view->app, view->status, "Updated design note");
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
            event.node.slot == view->hours_editor.slot &&
            event.node.generation == view->hours_editor.generation) {
            status = save_review_hours(view, event.node, event.payload.scalar_value);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
            event.node.slot == view->release_actions.slot &&
            event.node.generation == view->release_actions.generation) {
            cui_bridge_node table;
            uint32_t row, column;
            status = cui_bridge_data_table_cell_control_address_v1(view->app, event.node, &table,
                                                                   &row, &column);
            if (status != CUI_BRIDGE_OK)
                return status;
            if (table.slot != view->table.slot || table.generation != view->table.generation ||
                row != keys[0] || column != 1)
                return CUI_BRIDGE_INVALID_STATE;
            if (event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND &&
                event.payload.menu_command.command.slot == view->flag_release.slot &&
                event.payload.menu_command.command.generation == view->flag_release.generation) {
                const bool was_flagged = view->release_flagged;
                view->release_flagged = true;
                status = show_rows(view, view->sort_column, view->sort_direction);
                if (status == CUI_BRIDGE_OK) {
                    status = cui_bridge_set_text(view->app, view->status, "Flagged Release notes");
                } else {
                    view->release_flagged = was_flagged;
                }
            } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_NONE) {
                ++view->preview_count;
                status = cui_bridge_set_text(view->app, view->status, "Previewing Release notes");
            }
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON) {
            const cui_bridge_data_table_cell_button_notice_v1 *action =
                &event.payload.data_table_cell_button;
            if (action->row == keys[view->cell_layout ? 1 : 0] && action->column == 2) {
                status = cui_bridge_set_text(view->app, view->status,
                                             view->cell_layout ? "Incident review opened"
                                                               : "Release notes opened");
                if (status != CUI_BRIDGE_OK)
                    return status;
                ++view->review_count;
            }
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN) {
            cui_bridge_node table;
            uint32_t row, column;
            status = cui_bridge_data_table_cell_control_address_v1(view->app, event.node, &table,
                                                                   &row, &column);
            if (status != CUI_BRIDGE_OK)
                return status;
            if (table.slot == view->table.slot && table.generation == view->table.generation &&
                row == keys[1] && column == 1) {
                status = cui_bridge_set_text(view->app, view->status,
                                             event.payload.boolean_value
                                                 ? "Watching Incident review"
                                                 : "Stopped watching Incident review");
                if (status != CUI_BRIDGE_OK)
                    return status;
                ++view->watch_count;
            }
            continue;
        }
        /* Save a typed choice immediately, or save a free-text draft on Submit. */
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
            event.node_kind == CUI_BRIDGE_SELECT) {
            status =
                cui_bridge_get_text(view->app, event.payload.selected, text, sizeof text, &needed);
            if (status == CUI_BRIDGE_OK)
                status = save_workflow(view, event.node, text, needed);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX) {
            if (event.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1 &&
                event.node.slot == view->team.slot &&
                event.node.generation == view->team.generation) {
                status =
                    cui_bridge_get_text(view->app, event.payload.combobox.selected,
                                        view->assigned_team, sizeof view->assigned_team, &needed);
                if (status == CUI_BRIDGE_OK)
                    status = show_rows(view, view->sort_column, view->sort_direction);
                if (status == CUI_BRIDGE_OK)
                    status = cui_bridge_set_text(view->app, view->status, "Assigned review team");
                if (status != CUI_BRIDGE_OK)
                    return status;
            }
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT) {
            status = save_workflow(view, event.node, text, needed);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (view->multiple && event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
            event.node.slot == view->archive.slot &&
            event.node.generation == view->archive.generation) {
            status = archive_selection(view);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET) {
            char summary[64];
            uint32_t count = sets.required_value_count;
            snprintf(summary, sizeof summary, "%u %s selected", (unsigned)count,
                     count == 1 ? "message" : "messages");
            status = cui_bridge_set_text(view->app, view->status, summary);
            if (status != CUI_BRIDGE_OK)
                return status;
            ++view->set_count;
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY) {
            const cui_bridge_data_table_geometry_v1 *column = &event.payload.data_table_geometry;
            char summary[96];
            if (column->reason == CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1)
                snprintf(summary, sizeof summary, "%s width: %.0f px", headers[column->column - 1],
                         (double)column->value.resize.width);
            else
                snprintf(summary, sizeof summary, "%s moved to column %u",
                         headers[column->column - 1], (unsigned)column->value.move.index + 1);
            status = cui_bridge_set_text(view->app, view->status, summary);
            if (status != CUI_BRIDGE_OK)
                return status;
            ++view->geometry_count;
            continue;
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER) {
            const cui_bridge_data_table_row_header_notice_v1 header =
                event.payload.data_table_row_header;
            ++view->row_header_count;
            if (header.reason == CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1) {
                status = cui_bridge_set_text(view->app, view->status, "Row menu requested");
            } else if (!view->multiple) {
                for (unsigned i = 0; i < 3; ++i)
                    if (keys[i] == header.row)
                        status = cui_bridge_set_text(view->app, view->status, messages[i][0]);
            }
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (event.payload_kind != CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION)
            continue;
        const cui_bridge_data_table_interaction_v1 *action = &event.payload.data_table_interaction;
        ++view->count;
        switch (action->reason) {
        case CUI_BRIDGE_DATA_TABLE_SORT_V1:
            status = show_rows(view, action->value.sort.column, action->value.sort.direction);
            if (status == CUI_BRIDGE_OK) {
                view->sort_column = action->value.sort.column;
                view->sort_direction = action->value.sort.direction;
            }
            break;
        case CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1:
            for (unsigned i = 0; i < 3; ++i)
                if (!view->multiple && keys[i] == action->value.target.row)
                    status = cui_bridge_set_text(view->app, view->status, messages[i][0]);
            break;
        case CUI_BRIDGE_DATA_TABLE_CONTEXT_V1:
            status = cui_bridge_set_text(view->app, view->status, "Context action requested");
            break;
        default:
            break;
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static cui_bridge_status build_workflow_options(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_status status;
    const char *labels[] = {"Unread", "Queued", "Done"};
    cui_bridge_node items[3];
    for (size_t i = 0; i < 3; ++i) {
        status = cui_bridge_node_create(app, view->workflow, CUI_BRIDGE_ITEM, labels[i], &items[i]);
        if (status == CUI_BRIDGE_OK)
            status = cui_bridge_set_text(app, items[i], labels[i]);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    view->queued = items[1];
    const cui_bridge_shadow_target_v1 panel = {sizeof panel, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    const cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .top_left = 6,
        .top_right = 6,
        .bottom_left = 6,
        .bottom_right = 6,
        .layers = {{.offset_y = 6, .sigma = 8, .spread = -2, .rgba = 0x00000060}},
    };
    status = cui_bridge_set_target_box_shadows_v1(app, view->workflow, sizeof panel, &panel,
                                                  sizeof shadow, &shadow);
    return status == CUI_BRIDGE_OK ? cui_bridge_set_selected(app, view->workflow, items[0])
                                   : status;
}

static cui_bridge_status build_checked_workflow(inbox *view) {
    cui_bridge_status status = cui_bridge_data_table_cell_select_create_v1(
        view->app, view->table, keys[2], 1, "Workflow status", &view->workflow);
    return status == CUI_BRIDGE_OK ? build_workflow_options(view) : status;
}

/* Bound data supplies accessible names. The slots customize the visible content. */
static cui_bridge_status build_content(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node subject, badge, heading;
    cui_bridge_status status;
    const cui_bridge_data_table_column_padding_v1 status_padding = {
        .left = 12, .right = 8, .top = 2, .bottom = 2};
    if ((status = cui_bridge_data_table_set_column_padding_v1(
             app, view->table, 1, &status_padding, sizeof status_padding)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_content_create_v1(
             app, view->table, keys[2], 0, "design-subject", &subject)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_gap(app, subject, 6)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, subject, CUI_BRIDGE_BADGE, "new", &badge)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, badge, "New")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, subject, CUI_BRIDGE_LABEL, "label",
                                         &view->subject_label)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->subject_label, messages[2][0])) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_content_create_v1(app, view->table, 0, 1, "status-heading",
                                                          &heading)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, heading, CUI_BRIDGE_LABEL, "workflow",
                                         &view->status_heading)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->status_heading, "Workflow")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_cell_button_create_v1(
             app, view->table, keys[0], 1, "review", &view->review)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->review, "Review draft")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_control_cursor_v1(
             app, view->review, CUI_BRIDGE_CURSOR_POINTER_V1)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_cell_boolean_create_v1(app, view->table, keys[1], 1,
                                                               CUI_BRIDGE_SWITCH, "watch",
                                                               &view->watch)) != CUI_BRIDGE_OK)
        return status;
    if ((status = cui_bridge_set_text(app, view->watch, "Watch changes")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_control_cursor_v1(app, view->watch,
                                                   CUI_BRIDGE_CURSOR_POINTER_V1)) != CUI_BRIDGE_OK)
        return status;
    if (view->checked_workflow)
        return build_checked_workflow(view);
    if ((status = cui_bridge_data_table_cell_input_create_v1(app, view->table, keys[2], 1,
                                                             "Edit workflow status",
                                                             &view->workflow)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->workflow, view->saved_workflow)) != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_input_set_submit_notifications_v1(app, view->workflow, 1);
}

static cui_bridge_status build_cell_layout(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node actions;
    cui_bridge_status status;
    if ((status = cui_bridge_data_table_cell_live_content_create_v1(
             app, view->table, keys[1], 1, "incident actions", &actions)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_gap(app, actions, 8)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "open", &view->review)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->review, "Open")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->review, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_CHECKBOX, "watch",
                                         &view->watch)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->watch, "Watch")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->watch, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_SELECT, "workflow select",
                                         &view->workflow)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->workflow, "Workflow status")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->workflow, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK)
        return status;
    return build_workflow_options(view);
}

static cui_bridge_status build_team_assignment(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node slot, label;
    cui_bridge_status status;
    if ((status = cui_bridge_data_table_cell_live_content_create_v1(
             app, view->table, keys[2], 1, "team assignment", &slot)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_gap(app, slot, 8)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, slot, CUI_BRIDGE_LABEL, "team label", &label)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, label, "Team")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, slot, CUI_BRIDGE_COMBOBOX, "team search",
                                         &view->team)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_detail_text(app, view->team, "Find a team")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->team, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->team, 142, 0)) != CUI_BRIDGE_OK)
        return status;
    const char *teams[] = {"Design", "Research", "Support"};
    for (size_t i = 0; i < sizeof teams / sizeof *teams; ++i) {
        cui_bridge_node option;
        if ((status = cui_bridge_node_create(app, view->team, CUI_BRIDGE_ITEM, teams[i],
                                             &option)) != CUI_BRIDGE_OK ||
            (status = cui_bridge_set_text(app, option, teams[i])) != CUI_BRIDGE_OK)
            return status;
    }
    return CUI_BRIDGE_OK;
}

static cui_bridge_status build_release_actions(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node cell;
    cui_bridge_status status;
    if ((status = cui_bridge_data_table_cell_live_content_create_v1(
             app, view->table, keys[0], 1, "release actions", &cell)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, cell, CUI_BRIDGE_DROPDOWN_BUTTON, "preview",
                                         &view->release_actions)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->release_actions, "Preview")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_detail_text(app, view->release_actions,
                                             "Release notes actions")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_design_size(app, view->release_actions, CUI_BRIDGE_SIZE_XS)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_visual_size(app, view->release_actions, 126, 0)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, view->release_actions, CUI_BRIDGE_ITEM, "flag",
                                         &view->flag_release)) != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_text(app, view->flag_release, "Flag for review");
}

static cui_bridge_status build_review_hours(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_status status = cui_bridge_data_table_cell_number_input_create_v1(
        app, view->table, keys[0], 2, "Review hours", &view->hours_editor);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_range(app, view->hours_editor, .5, 8, .5);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_value(app, view->hours_editor, view->review_hours);
    return status;
}

static cui_bridge_status build_review_note(inbox *view) {
    cui_bridge_status status = cui_bridge_data_table_cell_textarea_create_v1(
        view->app, view->table, keys[2], 2, "Design review note", &view->note_editor);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_NO_INDENT_V1};
    status = cui_bridge_textarea_configure_layout_v1(view->app, view->note_editor, &layout);
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(view->app, view->note_editor, view->review_note);
    return status;
}

static cui_bridge_status build_inbox(inbox *view) {
    cui_bridge_node root;
    cui_bridge_app *app = view->app;
    cui_bridge_status status;
    const uint32_t flags =
        CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 | CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1;
    const cui_bridge_data_table_column_layout_v1 layouts[] = {
        {208, 120, 320, flags},
        {view->cell_layout ? 224 : 128, 86, view->cell_layout ? 280 : 200, flags},
        {112, 80, 160, flags}};
    if ((status = cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "inbox",
                                         &root)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, root, CUI_BRIDGE_DATA_TABLE, "Messages",
                                         &view->table)) != CUI_BRIDGE_OK ||
        (status = show_rows(view, 0, 0)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_configure_row_headers_v1(app, view->table, 1, 0)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_set_row_header_events_v1(app, view->table, 1)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_configure_columns_v1(app, view->table, layouts,
                                                             view->cell_layout ? 3 : 2,
                                                             sizeof layouts[0])) != CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_set_column_events_v1(app, view->table, 1)) != CUI_BRIDGE_OK)
        return status;
    cui_bridge_node actions = root;
    if (view->live_footer &&
        ((status = cui_bridge_data_table_footer_live_content_create_v1(
              app, view->table, 0, "actions", &actions)) != CUI_BRIDGE_OK ||
         (status = cui_bridge_set_text(app, actions, "Selection actions")) != CUI_BRIDGE_OK ||
         (status = cui_bridge_set_gap(app, actions, 12)) != CUI_BRIDGE_OK))
        return status;
    if ((status = cui_bridge_node_create(app, actions, CUI_BRIDGE_LABEL, "current",
                                         &view->status)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(app, view->status, "Open a message")) != CUI_BRIDGE_OK)
        return status;
    if (view->custom_content && (status = build_content(view)) != CUI_BRIDGE_OK)
        return status;
    if (view->cell_layout && ((status = build_cell_layout(view)) != CUI_BRIDGE_OK ||
                              (status = build_team_assignment(view)) != CUI_BRIDGE_OK ||
                              (status = build_release_actions(view)) != CUI_BRIDGE_OK ||
                              (status = build_review_hours(view)) != CUI_BRIDGE_OK ||
                              (status = build_review_note(view)) != CUI_BRIDGE_OK ||
                              (status = cui_bridge_set_design_size(
                                   app, view->table, CUI_BRIDGE_SIZE_LG)) != CUI_BRIDGE_OK))
        return status;
    if (view->pinned) {
        status = cui_bridge_data_table_set_pinned_column_count_v1(app, view->table, 1);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    if (view->pinned || view->cell_layout) {
        status = cui_bridge_set_visual_size(app, view->table, -1, 192);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    status = cui_bridge_data_table_set_interactions_v1(app, view->table, 1);
    if (status != CUI_BRIDGE_OK || !view->multiple)
        return status;
    if ((!view->pinned && !view->cell_layout &&
         (status = cui_bridge_set_visual_size(app, view->table, 480, 192)) != CUI_BRIDGE_OK) ||
        (status = cui_bridge_data_table_configure_multi_selection_v1(app, view->table, 3)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_set_selection_set_events_v1(app, view->table, 1)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_set_text(
             app, view->status, "Shift selects a range. Ctrl toggles a row.")) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "archive",
                                         &view->archive)) != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_text(app, view->archive, "Archive selected");
}

static cui_bridge_status queue_click(cui_bridge_app *app, cui_bridge_rect bounds) {
    const float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    cui_bridge_status status = cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    return status == CUI_BRIDGE_OK ? cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y)
                                   : status;
}

static cui_bridge_status verify_pinned_scroll(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node table = view->table;
    uint32_t count;
    cui_bridge_rect first, second, fixed, moved;
    cui_bridge_status result;
    if ((result = cui_bridge_data_table_get_pinned_column_count_v1(app, table, &count)) !=
            CUI_BRIDGE_OK ||
        (result = cui_bridge_data_table_cell_bounds(app, table, 0, 0, &first)) != CUI_BRIDGE_OK ||
        (result = cui_bridge_data_table_cell_bounds(app, table, 0, 1, &second)) != CUI_BRIDGE_OK ||
        (result = cui_bridge_queue_scroll(app, second.x + 8, second.y + 8, -1, 0)) !=
            CUI_BRIDGE_OK ||
        (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
        (result = cui_bridge_data_table_cell_bounds(app, table, 0, 0, &fixed)) != CUI_BRIDGE_OK ||
        (result = cui_bridge_data_table_cell_bounds(app, table, 0, 1, &moved)) != CUI_BRIDGE_OK)
        return result;
    if (count != 1 || first.x != fixed.x || moved.x >= second.x)
        return CUI_BRIDGE_INVALID_STATE;
    puts("Subject stays pinned while Status scrolls.");
    return CUI_BRIDGE_OK;
}

static bool placed_in(cui_bridge_rect label, cui_bridge_rect bounds) {
    return label.width > 0 && label.height > 0 && label.x >= bounds.x && label.y >= bounds.y &&
           label.x + label.width <= bounds.x + bounds.width &&
           label.y + label.height <= bounds.y + bounds.height;
}

static cui_bridge_status verify_content(inbox *view, uint32_t row) {
    cui_bridge_app *app = view->app;
    cui_bridge_rect cell, header, subject, workflow;
    cui_bridge_status status;
    if ((status = cui_bridge_data_table_cell_bounds(app, view->table, row, 0, &cell)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_data_table_header_bounds(app, view->table, 1, &header)) !=
            CUI_BRIDGE_OK ||
        (status = cui_bridge_node_bounds(app, view->subject_label, &subject)) != CUI_BRIDGE_OK ||
        (status = cui_bridge_node_bounds(app, view->status_heading, &workflow)) != CUI_BRIDGE_OK)
        return status;
    return placed_in(subject, cell) && placed_in(workflow, header) && workflow.x == header.x + 12
               ? CUI_BRIDGE_OK
               : CUI_BRIDGE_INVALID_STATE;
}

static cui_bridge_status headless(inbox *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_rect bounds;
    cui_bridge_status result = cui_bridge_step(app, .016f);
    if (result != CUI_BRIDGE_OK)
        return result;
    if (view->custom_content && (result = verify_content(view, 2)) != CUI_BRIDGE_OK)
        return result;
    if ((view->custom_content || view->cell_layout) && !view->pinned) {
        if ((result = cui_bridge_node_bounds(app, view->review, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (view->review_count != 1 || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
        uint32_t checked;
        if ((result = cui_bridge_node_bounds(app, view->watch, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_get_checked(app, view->watch, &checked)) != CUI_BRIDGE_OK)
            return result;
        if (view->watch_count != 1 || checked != 1 || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
    }
    if ((view->custom_content || view->cell_layout) && !view->pinned) {
        if ((result = cui_bridge_node_bounds(app, view->workflow, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK)
            return result;
        if (view->checked_workflow || view->cell_layout) {
            if ((result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
                (result = cui_bridge_node_bounds(app, view->queued, &bounds)) != CUI_BRIDGE_OK ||
                (result = queue_click(app, bounds)) != CUI_BRIDGE_OK)
                return result;
        } else if ((result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A,
                                                  CUI_BRIDGE_MOD_CTRL, 0)) != CUI_BRIDGE_OK ||
                   (result = cui_bridge_queue_text(app, "Queued")) != CUI_BRIDGE_OK ||
                   (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0,
                                                  0)) != CUI_BRIDGE_OK)
            return result;
        if ((result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (view->save_count != 1 || strcmp(view->saved_workflow, "Queued") || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
    }
    if (view->cell_layout && !view->pinned) {
        if ((result = cui_bridge_node_bounds(app, view->team, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_queue_text(app, "res")) != CUI_BRIDGE_OK ||
            (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0)) !=
                CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (strcmp(view->assigned_team, "Research") || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
        if ((result = cui_bridge_dropdown_part_bounds(app, view->release_actions, 0, &bounds)) !=
                CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (view->preview_count != 1 || view->release_flagged || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
        if ((result = cui_bridge_dropdown_part_bounds(app, view->release_actions, 1, &bounds)) !=
                CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_node_bounds(app, view->flag_release, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (view->preview_count != 1 || !view->release_flagged || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
        if ((result = cui_bridge_numeric_part_bounds(app, view->hours_editor, 2, &bounds)) !=
                CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        char updated[32];
        uint32_t required;
        result = cui_bridge_data_table_get_cell(app, view->table, 0, 2, updated, sizeof updated,
                                                &required);
        if (result != CUI_BRIDGE_OK)
            return result;
        if (view->review_hours != 2.5 || strcmp(updated, "2.5 h") || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
        if ((result = cui_bridge_node_bounds(app, view->note_editor, &bounds)) != CUI_BRIDGE_OK ||
            (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
            (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_END, 0, 0)) !=
                CUI_BRIDGE_OK ||
            (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0)) !=
                CUI_BRIDGE_OK ||
            (result = cui_bridge_queue_text(app, "Ready")) != CUI_BRIDGE_OK ||
            (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
            (result = after_frame(view)) != CUI_BRIDGE_OK)
            return result;
        if (strcmp(view->review_note, "Draft\nReady") || view->count != 0)
            return CUI_BRIDGE_INVALID_STATE;
    }
    result = cui_bridge_data_table_header_bounds(app, view->table, 0, &bounds);
    if (result != CUI_BRIDGE_OK)
        return result;
    if ((result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
        (!view->pinned &&
         (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT,
                                        CUI_BRIDGE_MOD_CTRL, 0)) != CUI_BRIDGE_OK) ||
        (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
        (result = after_frame(view)) != CUI_BRIDGE_OK)
        return result;
    char subject[64];
    uint32_t needed;
    result =
        cui_bridge_data_table_get_cell(app, view->table, 0, 0, subject, sizeof subject, &needed);
    if (result != CUI_BRIDGE_OK)
        return result;
    uint32_t display;
    cui_bridge_data_table_column_layout_v1 subject_column;
    result = cui_bridge_data_table_get_column_layout_v1(app, view->table, 0, sizeof subject_column,
                                                        &subject_column, &display);
    if (result != CUI_BRIDGE_OK)
        return result;
    unsigned expected_move = view->pinned ? 0 : 1;
    if (view->count != 1 || view->geometry_count != expected_move || display != expected_move ||
        subject_column.width != 208 || strcmp(subject, "Design feedback"))
        return CUI_BRIDGE_INVALID_STATE;
    if ((result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
        (view->custom_content && (result = verify_content(view, 0)) != CUI_BRIDGE_OK) ||
        (view->pinned && (result = verify_pinned_scroll(view)) != CUI_BRIDGE_OK) ||
        (result = cui_bridge_data_table_row_header_bounds_v1(app, view->table, keys[2], &bounds)) !=
            CUI_BRIDGE_OK ||
        (result = queue_click(app, bounds)) != CUI_BRIDGE_OK)
        return result;
    if (view->multiple &&
        (result = cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW,
                                       CUI_BRIDGE_MOD_SHIFT, 0)) != CUI_BRIDGE_OK)
        return result;
    if ((result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
        (result = after_frame(view)) != CUI_BRIDGE_OK)
        return result;
    if (view->row_header_count != 1)
        return CUI_BRIDGE_INVALID_STATE;
    if (!view->multiple) {
        result = cui_bridge_get_text(app, view->status, subject, sizeof subject, &needed);
        if (result != CUI_BRIDGE_OK)
            return result;
        return strcmp(subject, "Design feedback") ? CUI_BRIDGE_INVALID_STATE : CUI_BRIDGE_OK;
    }
    if ((result = cui_bridge_node_bounds(app, view->archive, &bounds)) != CUI_BRIDGE_OK ||
        (result = queue_click(app, bounds)) != CUI_BRIDGE_OK ||
        (result = cui_bridge_step(app, .016f)) != CUI_BRIDGE_OK ||
        (result = after_frame(view)) != CUI_BRIDGE_OK)
        return result;
    result =
        cui_bridge_data_table_get_cell(app, view->table, 0, 0, subject, sizeof subject, &needed);
    if (result != CUI_BRIDGE_OK)
        return result;
    return view->set_count == 2 && view->archived == ((1u << 1) | (1u << 2)) &&
                   !strcmp(subject, "Release notes")
               ? CUI_BRIDGE_OK
               : CUI_BRIDGE_INVALID_STATE;
}

int main(int argc, char **argv) {
    const char *font = NULL;
    bool multiple = false, pinned = false, custom_content = false, checked_workflow = false;
    bool live_footer = false, cell_layout = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--multi") && !multiple)
            multiple = true;
        else if (!strcmp(argv[i], "--pin") && !pinned)
            pinned = true;
        else if (!strcmp(argv[i], "--content") && !custom_content)
            custom_content = true;
        else if (!strcmp(argv[i], "--select") && !checked_workflow)
            checked_workflow = true;
        else if (!strcmp(argv[i], "--footer") && !live_footer)
            live_footer = true;
        else if (!strcmp(argv[i], "--cell-layout") && !cell_layout)
            cell_layout = true;
        else if (!strcmp(argv[i], "--native") && !font && i + 1 < argc)
            font = argv[++i];
        else {
            fprintf(stderr,
                    "Usage: %s [--multi] [--pin] [--content] [--select] [--cell-layout] [--footer] "
                    "[--native FONT_PATH]\n",
                    argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (cell_layout && (custom_content || checked_workflow)) {
        fputs("--cell-layout uses the same cell as --content and --select\n", stderr);
        return EXIT_FAILURE;
    }
    if ((cui_bridge_notification_value_payloads_v1() & notification_mask) != notification_mask)
        return EXIT_FAILURE;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Message inbox",
                                        .font_path_utf8 = font,
                                        .width = pinned ? 348 : (cell_layout ? 660 : 520),
                                        .height = 340};
    cui_bridge_status result;
    inbox view = {.app = cui_bridge_create(&options, &result),
                  .multiple = multiple || live_footer,
                  .pinned = pinned,
                  .custom_content = custom_content || checked_workflow,
                  .checked_workflow = checked_workflow,
                  .live_footer = live_footer,
                  .cell_layout = cell_layout,
                  .review_hours = 2,
                  .review_note = "Draft",
                  .saved_workflow = "Unread",
                  .assigned_team = "Unassigned"};
    if (view.app) {
        if ((result = build_inbox(&view)) == CUI_BRIDGE_OK)
            result = font ? cui_bridge_run(view.app, after_frame, &view) : headless(&view);
        cui_bridge_destroy(view.app);
    }
    if (result == CUI_BRIDGE_OK || result == CUI_BRIDGE_CLOSED)
        return EXIT_SUCCESS;
    fprintf(stderr, "Inbox stopped with bridge status %d\n", (int)result);
    return EXIT_FAILURE;
}
