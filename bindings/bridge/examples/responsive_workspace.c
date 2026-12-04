/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include "cui/cui_form.h"
#include <stdbool.h>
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
    cui_bridge_node projects, account, heading, tip, checklist, guide, copy_guide;
    cui_bridge_node status_choice, ready_choice, project_status;
    cui_bridge_node draft_title, reset_title;
} workspace;

static const char default_draft_title[] = "Workspace refresh";
static const char in_review[] = "In review";
static const char ready_to_share[] = "Ready to share";
static const char workspace_guide[] =
    "**Workspace guide**\n\nKeep project notes in the field above. Use the navigation to "
    "switch between Projects and Account. When the window narrows, the navigation moves "
    "above this page and the guide wraps to fit the new width.";
static const char review_checklist[] =
    "**Review checklist**\n\n- Confirm project notes.\n- Verify workspace access.\n"
    "- Share the report with your team.";

static cui_bridge_status update(void *user) {
    const workspace *work = user;
    cui_bridge_notification_v1 event;
    char text[4097];
    uint32_t needed;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(
                work->app, sizeof event, CUI_BRIDGE_VALUE_SELECTION_V1, &event, text, sizeof text,
                &needed)) == CUI_BRIDGE_OK) {
        if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            event.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN &&
            event.node.slot == work->checklist.slot) {
            const char *content = event.payload.boolean_value ? review_checklist : workspace_guide;
            check(cui_bridge_set_text(work->app, work->guide, content));
            check(cui_bridge_clipboard_set_value_v1(work->app, work->copy_guide, content));
        } else if (event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   event.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
                   event.node.slot == work->status_choice.slot) {
            const bool ready = event.payload.selected.slot == work->ready_choice.slot;
            check(cui_bridge_set_text(work->app, work->project_status,
                                      ready ? ready_to_share : in_review));
        } else if (event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE) {
            continue;
        } else if (event.node.slot == work->projects.slot) {
            check(cui_bridge_set_text(work->app, work->heading, "Projects"));
            check(cui_bridge_set_text(work->app, work->tip, "Drafts stay here."));
        } else if (event.node.slot == work->account.slot) {
            check(cui_bridge_set_text(work->app, work->heading, "Account"));
            check(cui_bridge_set_text(work->app, work->tip, "Manage your account."));
        } else if (event.node.slot == work->reset_title.slot) {
            check(cui_bridge_set_text(work->app, work->draft_title, default_draft_title));
        }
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
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .width = width,
                                        .height = 560,
                                        .title_utf8 = "Projects workspace",
                                        .font_path_utf8 = font};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace", NULL);
    cui_bridge_node nav = create(app, root, CUI_BRIDGE_COLUMN, "navigation", NULL);
    cui_bridge_node main = create(app, root, CUI_BRIDGE_COLUMN, "content", NULL);
    const cui_bridge_responsive_pane_v2 panes[] = {
        {.pane = nav, .minimum = 174, .flags = CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2},
        {.pane = main, .minimum = 340, .grow = 1},
    };
    const cui_bridge_container_layout_v1 gutter = {
        .struct_size = sizeof gutter,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 24,
        .padding_right = 24,
        .padding_top = 16,
        .padding_bottom = 16,
    };
    check(cui_bridge_set_container_layout_v1(app, root, &gutter));
    check(cui_bridge_set_gap(app, root, 16));
    check(cui_bridge_set_gap(app, nav, 8));
    check(cui_bridge_set_gap(app, main, 10));
    check(cui_bridge_set_responsive_panes_v2(app, root, panes, 2));
    workspace work = {.app = app};
    work.projects = create(app, nav, CUI_BRIDGE_BUTTON, "projects", "Projects");
    work.account = create(app, nav, CUI_BRIDGE_BUTTON, "account", "Account");
    cui_bridge_node title = create(app, main, CUI_BRIDGE_COLUMN, "title", NULL);
    check(cui_bridge_set_visual_size(app, title, -1, 0));
    const cui_bridge_text_defaults_v2 title_type = {
        .struct_size = sizeof title_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 26,
        .line_height = 34,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
    };
    check(cui_bridge_set_text_defaults_v2(app, title, &title_type));
    work.heading = create(app, title, CUI_BRIDGE_LABEL, "heading", "Projects");
    const cui_bridge_label_layout_v1 heading_layout = {
        .struct_size = sizeof heading_layout,
        .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
        .alignment = CUI_BRIDGE_LABEL_ALIGN_CENTER_V1,
        .width = -1,
    };
    check(cui_bridge_label_configure_layout_v1(app, work.heading, &heading_layout));
    const cui_bridge_text_gradient_v1 heading_gradient = {
        .struct_size = sizeof heading_gradient,
        .schema_version = CUI_BRIDGE_TEXT_GRADIENT_V1,
        .anchor = CUI_BRIDGE_TEXT_GRADIENT_LINE_V1,
        .stop_count = 2,
        .x1 = 1,
        .stops = {{0, 0x2457c5ff}, {1, 0x9a2d9bff}},
    };
    check(cui_bridge_label_set_text_gradient_v1(app, work.heading, &heading_gradient));
    cui_bridge_node status_row = create(app, main, CUI_BRIDGE_ROW, "status-row", NULL);
    check(cui_bridge_set_visual_size(app, status_row, -1, 0));
    check(cui_bridge_set_gap(app, status_row, 12));
    cui_bridge_node phase = create(app, status_row, CUI_BRIDGE_LABEL, "phase", "Planning");
    cui_bridge_node progress =
        create(app, status_row, CUI_BRIDGE_SLIDER, "progress", "Review progress");
    check(cui_bridge_set_range(app, progress, 0, 100, 1));
    check(cui_bridge_set_value(app, progress, 40));
    check(cui_bridge_set_design_size(app, progress, CUI_BRIDGE_SIZE_SM));
    check(cui_bridge_set_visual_size(app, progress, -1, 0));
    const float editor_gap = 12;
    cui_bridge_node draft_row = create(app, main, CUI_BRIDGE_ROW, "draft-row", NULL);
    check(cui_bridge_set_visual_size(app, draft_row, -1, 0));
    check(cui_bridge_set_gap(app, draft_row, editor_gap));
    const cui_bridge_text_defaults_v2 draft_type = {
        .struct_size = sizeof draft_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 16,
        .line_height = 24,
    };
    check(cui_bridge_set_text_defaults_v2(app, draft_row, &draft_type));
    work.draft_title =
        create(app, draft_row, CUI_BRIDGE_INPUT_GROUP, "Draft title", default_draft_title);
    work.reset_title = create(app, work.draft_title, CUI_BRIDGE_ITEM, "reset-title", "Reset");
    check(cui_bridge_set_step_status(app, work.reset_title, CUI_INPUT_GROUP_INLINE_END));
    check(cui_bridge_set_visual_size(app, work.draft_title, -1, 0));
    check(cui_bridge_set_control_cursor_v1(app, work.draft_title, CUI_BRIDGE_CURSOR_TEXT_V1));
    check(cui_bridge_set_control_cursor_v1(app, work.reset_title, CUI_BRIDGE_CURSOR_POINTER_V1));
    const cui_bridge_shadow_target_v1 field_shadow_target = {sizeof field_shadow_target, 1,
                                                             CUI_BRIDGE_SHADOW_ROOT, 0};
    cui_bridge_box_shadows_v1 field_shadow;
    check(
        cui_bridge_shadow_preset_v1(CUI_SHADOW_SM, 4, 4, 4, 4, sizeof field_shadow, &field_shadow));
    check(cui_bridge_set_target_box_shadows_v1(app, work.draft_title, sizeof field_shadow_target,
                                               &field_shadow_target, sizeof field_shadow,
                                               &field_shadow));
    cui_bridge_box_shadows_v1 action_shadow = {
        .struct_size = sizeof action_shadow,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 1, .sigma = 1, .kind = CUI_BOX_SHADOW_INSET, .rgba = 0xffffff36}}};
    check(cui_bridge_set_target_box_shadows_v1(app, work.reset_title, sizeof field_shadow_target,
                                               &field_shadow_target, sizeof action_shadow,
                                               &action_shadow));
    cui_bridge_node notes = create(app, draft_row, CUI_BRIDGE_TEXTAREA, "notes",
                                   "Keep your notes here. Resize the window and continue editing "
                                   "in the same field as the navigation moves above the page.");
    const cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                  .width = -1,
                                                  .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                  .min_rows = 2,
                                                  .max_rows = 8};
    check(cui_bridge_textarea_configure_layout_v1(app, notes, &layout));
    check(cui_bridge_set_control_cursor_v1(app, notes, CUI_BRIDGE_CURSOR_TEXT_V1));
    cui_bridge_node reading = create(app, main, CUI_BRIDGE_COLUMN, "reading", NULL);
    check(cui_bridge_set_visual_size(app, reading, -1, 0));
    const cui_bridge_container_layout_v1 reading_inset = {
        .struct_size = sizeof reading_inset,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 8,
        .padding_right = 8,
    };
    check(cui_bridge_set_container_layout_v1(app, reading, &reading_inset));
    const cui_bridge_text_defaults_v2 reading_type = {
        .struct_size = sizeof reading_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 16,
        .line_height = 24,
    };
    check(cui_bridge_set_text_defaults_v2(app, reading, &reading_type));
    const float guide_gap = 12;
    cui_bridge_node guide_row = create(app, reading, CUI_BRIDGE_ROW, "guide-row", NULL);
    check(cui_bridge_set_visual_size(app, guide_row, -1, 0));
    check(cui_bridge_set_gap(app, guide_row, guide_gap));
    cui_bridge_node guide_card =
        create(app, guide_row, CUI_BRIDGE_GROUP_BOX, "guide-card", "Workspace guide");
    check(cui_bridge_set_visual_size(app, guide_card, -1, 0));
    cui_bridge_node guide =
        create(app, guide_card, CUI_BRIDGE_TEXT_VIEW, "workspace-guide", workspace_guide);
    check(cui_bridge_set_visual_size(app, guide, -1, 160));
    check(cui_bridge_text_view_set_reflow_policy_v1(app, guide,
                                                    CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1));
    work.guide = guide;
    cui_bridge_node tips = create(app, guide_row, CUI_BRIDGE_COLUMN, "quick-tips", NULL);
    cui_bridge_node tools = create(app, tips, CUI_BRIDGE_TOOLBAR, "guide-tools", "Guide tools");
    (void)create(app, tools, CUI_BRIDGE_ITEM, "tips", "Quick tips");
    cui_bridge_node actions = create(app, tools, CUI_BRIDGE_ITEM, "guide-actions", NULL);
    work.copy_guide = create(app, actions, CUI_BRIDGE_CLIPBOARD, "copy-guide", "Copy guide");
    check(cui_bridge_clipboard_set_value_v1(app, work.copy_guide, workspace_guide));
    work.tip = create(app, tips, CUI_BRIDGE_TAG, "context-tip", "Drafts stay here.");
    const cui_bridge_node focus_hint =
        create(app, tips, CUI_BRIDGE_KBD, "next-control-hint", "Tab");
    const char focus_hint_name[] = "Tab moves focus to the next control";
    check(cui_bridge_set_kbd_stroke_v1(app, focus_hint, 0, CUI_BRIDGE_KBD_OUTLINE_V1, "Tab", 3,
                                       focus_hint_name, sizeof focus_hint_name - 1));
    work.checklist = create(app, tips, CUI_BRIDGE_CHECKBOX, "checklist", "Show checklist");
    check(cui_bridge_set_design_size(app, work.checklist, CUI_BRIDGE_SIZE_SM));
    const cui_bridge_node hint =
        create(app, tips, CUI_BRIDGE_TOOLTIP, "checklist-help", "Show the checklist in the guide");
    check(cui_bridge_set_anchor(app, hint, work.checklist));
    work.status_choice = create(app, tips, CUI_BRIDGE_SELECT, "status-choice", "Project status");
    const cui_bridge_node review_choice =
        create(app, work.status_choice, CUI_BRIDGE_ITEM, "review", in_review);
    work.ready_choice = create(app, work.status_choice, CUI_BRIDGE_ITEM, "ready", ready_to_share);
    check(cui_bridge_set_selected(app, work.status_choice, review_choice));
    check(cui_bridge_set_gap(app, reading, 8));
    const float report_gap = 12;
    cui_bridge_node report_row = create(app, reading, CUI_BRIDGE_ROW, "report-row", NULL);
    check(cui_bridge_set_visual_size(app, report_row, -1, 0));
    check(cui_bridge_set_gap(app, report_row, report_gap));
    cui_bridge_node table = create(app, report_row, CUI_BRIDGE_TABLE, "project-status", NULL);
    check(cui_bridge_set_visual_size(app, table, -1, 0));
    const cui_bridge_table_column_style_v1 columns[] = {
        {.minimum = 140, .grow = 1},
        {.minimum = 96},
    };
    check(cui_bridge_table_configure_grid_v1(app, table, columns, 2, sizeof columns[0],
                                             CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1));
    cui_bridge_node header = create(app, table, CUI_BRIDGE_ITEM, "project-header", NULL);
    (void)create(app, header, CUI_BRIDGE_ITEM, "project", "Project");
    (void)create(app, header, CUI_BRIDGE_ITEM, "status", "Status");
    cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "workspace-row", NULL);
    (void)create(app, row, CUI_BRIDGE_ITEM, "workspace-name", "Workspace refresh");
    work.project_status = create(app, row, CUI_BRIDGE_ITEM, "workspace-status", in_review);
    cui_bridge_node details =
        create(app, report_row, CUI_BRIDGE_DESCRIPTION_LIST, "project-details", NULL);
    check(cui_bridge_set_visual_size(app, details, -1, 0));
    cui_bridge_node area = create(app, details, CUI_BRIDGE_ITEM, "area", "Area");
    check(cui_bridge_set_detail_text(app, area, "Southwest region and nearby cities"));
    cui_bridge_node owner = create(app, details, CUI_BRIDGE_ITEM, "owner", "Owner");
    check(cui_bridge_set_detail_text(app, owner, "Workspace team"));

    if (font) {
        status = cui_bridge_run(app, update, &work);
        cui_bridge_destroy(app);
        if (status != CUI_BRIDGE_CLOSED)
            check(status);
        return EXIT_SUCCESS;
    }

    check(cui_bridge_step(app, .016f));
    cui_bridge_rect nav_bounds, main_bounds, action, guide_bounds, heading_bounds, table_bounds;
    cui_bridge_rect details_bounds, tips_bounds, phase_bounds, progress_bounds, draft_bounds;
    cui_bridge_rect notes_bounds, guide_card_bounds;
    check(cui_bridge_node_bounds(app, nav, &nav_bounds));
    check(cui_bridge_node_bounds(app, main, &main_bounds));
    check(cui_bridge_node_bounds(app, work.account, &action));
    check(cui_bridge_node_bounds(app, guide_card, &guide_card_bounds));
    check(cui_bridge_node_bounds(app, guide, &guide_bounds));
    check(cui_bridge_node_bounds(app, tips, &tips_bounds));
    check(cui_bridge_node_bounds(app, work.heading, &heading_bounds));
    check(cui_bridge_node_bounds(app, table, &table_bounds));
    check(cui_bridge_node_bounds(app, details, &details_bounds));
    check(cui_bridge_node_bounds(app, phase, &phase_bounds));
    check(cui_bridge_node_bounds(app, progress, &progress_bounds));
    check(cui_bridge_node_bounds(app, work.draft_title, &draft_bounds));
    check(cui_bridge_node_bounds(app, notes, &notes_bounds));
    const float reading_width =
        main_bounds.width - reading_inset.padding_left - reading_inset.padding_right;
    const float report_width = (reading_width - report_gap) / 2;
    const float guide_inset = guide_bounds.x - guide_card_bounds.x;
    if (nav_bounds.x != gutter.padding_left || nav_bounds.y != gutter.padding_top ||
        (width == 380 ? main_bounds.y <= nav_bounds.y : main_bounds.x <= nav_bounds.x) ||
        heading_bounds.x != main_bounds.x || heading_bounds.width != main_bounds.width ||
        draft_bounds.x != main_bounds.x ||
        draft_bounds.width != (main_bounds.width - editor_gap) / 2 ||
        notes_bounds.width != draft_bounds.width ||
        notes_bounds.x != draft_bounds.x + draft_bounds.width + editor_gap ||
        progress_bounds.x != phase_bounds.x + phase_bounds.width + 12 ||
        progress_bounds.width != main_bounds.width - phase_bounds.width - 12 ||
        guide_card_bounds.x != main_bounds.x + reading_inset.padding_left ||
        tips_bounds.x != guide_card_bounds.x + guide_card_bounds.width + guide_gap ||
        table_bounds.x != guide_card_bounds.x || table_bounds.width != report_width ||
        guide_card_bounds.width != reading_width - guide_gap - tips_bounds.width ||
        guide_inset <= 0 || guide_bounds.width != guide_card_bounds.width - 2 * guide_inset ||
        details_bounds.x != table_bounds.x + report_width + report_gap ||
        details_bounds.width != report_width)
        return EXIT_FAILURE;
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    check(cui_bridge_step(app, .016f));
    cui_bridge_rect updated_card, updated_guide, updated_tips;
    check(cui_bridge_node_bounds(app, guide_card, &updated_card));
    check(cui_bridge_node_bounds(app, guide, &updated_guide));
    check(cui_bridge_node_bounds(app, tips, &updated_tips));
    if (updated_tips.width <= tips_bounds.width ||
        updated_card.width != reading_width - guide_gap - updated_tips.width ||
        updated_guide.width != updated_card.width - 2 * guide_inset)
        return EXIT_FAILURE;

    char heading[32];
    uint32_t needed;
    check(cui_bridge_get_text(app, work.heading, heading, sizeof heading, &needed));
    printf("%s navigation: %s\n", width == 380 ? "Stacked" : "Side-by-side", heading);
    check(cui_bridge_node_bounds(app, work.checklist, &action));
    const float checklist_x = action.x + action.width / 2,
                checklist_y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, checklist_x, checklist_y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, checklist_x, checklist_y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    char guide_copy[256];
    check(cui_bridge_get_text(app, guide, guide_copy, sizeof guide_copy, &needed));
    const bool opened_checklist = !strcmp(guide_copy, review_checklist);
    check(cui_bridge_step(app, .016f));
    check(cui_bridge_node_bounds(app, work.checklist, &action));
    const float restore_x = action.x + action.width / 2, restore_y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, restore_x, restore_y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, restore_x, restore_y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    check(cui_bridge_get_text(app, guide, guide_copy, sizeof guide_copy, &needed));
    const bool restored_guide = !strcmp(guide_copy, workspace_guide);
    check(cui_bridge_node_bounds(app, work.status_choice, &action));
    const float choice_x = action.x + action.width / 2, choice_y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, choice_x, choice_y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, choice_x, choice_y));
    check(cui_bridge_step(app, .016f));
    check(cui_bridge_node_bounds(app, work.ready_choice, &action));
    const float ready_x = action.x + action.width / 2, ready_y = action.y + action.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, ready_x, ready_y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, ready_x, ready_y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    char project_status[32];
    check(cui_bridge_get_text(app, work.project_status, project_status, sizeof project_status,
                              &needed));
    const bool status_changed = !strcmp(project_status, ready_to_share);
    check(cui_bridge_set_text(app, work.draft_title, "Edited title"));
    cui_bridge_rect reset;
    check(cui_bridge_node_bounds(app, work.reset_title, &reset));
    const float reset_x = reset.x + reset.width / 2, reset_y = reset.y + reset.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, reset_x, reset_y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, reset_x, reset_y));
    check(cui_bridge_step(app, .016f));
    check(update(&work));
    char draft_title[32];
    check(cui_bridge_get_text(app, work.draft_title, draft_title, sizeof draft_title, &needed));
    cui_bridge_destroy(app);
    if (strcmp(heading, "Account") || !opened_checklist || !restored_guide || !status_changed ||
        strcmp(draft_title, default_draft_title)) {
        fprintf(stderr,
                "Workspace actions: Account %s, show Checklist %s, restore guide %s, "
                "set project status %s, Reset %s\n",
                !strcmp(heading, "Account") ? "passed" : "failed",
                opened_checklist ? "passed" : "failed", restored_guide ? "passed" : "failed",
                status_changed ? "passed" : "failed",
                !strcmp(draft_title, default_draft_title) ? "passed" : "failed");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
