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
        exit(1);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        check(cui_bridge_set_text(app, node, text));
    return node;
}

static void press_rect(cui_bridge_app *app, cui_bridge_rect rect) {
    if (rect.width <= 0 || rect.height <= 0)
        exit(1);
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(app, .016f));
}

static void press(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    check(cui_bridge_node_bounds(app, node, &rect));
    press_rect(app, rect);
}

static cui_bridge_status next_notice(cui_bridge_app *app, cui_bridge_notification_v1 *event,
                                     char *text, uint32_t capacity) {
    const uint64_t mask = CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2 |
                          CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2 |
                          CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
                          CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_DATE_V1 |
                          CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_SCALAR_V1;
    cui_bridge_collection_notification_v1 record;
    uint32_t required_text, required_selection;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        app, sizeof record, mask, &record, text, capacity, &required_text, NULL, 0,
        &required_selection, NULL);
    if (status == CUI_BRIDGE_OK)
        *event = record.notification;
    return status;
}

static bool same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node heading, card, review, archive;
    cui_bridge_node format, reviewer, date, more, visibility, title, save_title, copies;
} workspace;

static void show_choice(workspace *view, const char *label, cui_bridge_node item) {
    char value[32], summary[64];
    uint32_t required;
    check(cui_bridge_get_text(view->app, item, value, sizeof value, &required));
    snprintf(summary, sizeof summary, "%s: %s", label, value);
    check(cui_bridge_set_text(view->app, view->heading, summary));
}

static cui_bridge_status update_workspace(void *user) {
    workspace *view = user;
    cui_bridge_notification_v1 event;
    cui_bridge_status status;
    char text[4097];
    while ((status = next_notice(view->app, &event, text, sizeof text)) == CUI_BRIDGE_OK) {
        if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(event.node, view->save_title)) {
            uint32_t required;
            check(cui_bridge_get_text(view->app, view->title, text, sizeof text, &required));
            check(cui_bridge_set_text(view->app, view->heading, text));
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT &&
            same_node(event.node, view->title))
            check(cui_bridge_set_text(view->app, view->heading, text));
        if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(event.node, view->review))
            check(cui_bridge_set_text(view->app, view->heading, "Reviewing the latest draft"));
        if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(event.node, view->archive)) {
            check(cui_bridge_set_text(view->app, view->heading, "Draft archived"));
            check(cui_bridge_set_open(view->app, view->card, 0));
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
            same_node(event.node, view->copies)) {
            char summary[64];
            snprintf(summary, sizeof summary, "Export copies: %g", event.payload.scalar_value);
            check(cui_bridge_set_text(view->app, view->heading, summary));
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
            same_node(event.node, view->format))
            show_choice(view, "Export format", event.payload.selected);
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
            same_node(event.node, view->visibility))
            show_choice(view, "Visibility", event.payload.selected);
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
            event.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1 &&
            same_node(event.node, view->reviewer))
            show_choice(view, "Assigned reviewer", event.payload.combobox.selected);
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE && same_node(event.node, view->date)) {
            cui_bridge_date date = event.payload.date;
            char summary[64];
            snprintf(summary, sizeof summary, "Review date: %02u/%02u/%04d", (unsigned)date.day,
                     (unsigned)date.month, (int)date.year);
            check(cui_bridge_set_text(view->app, view->heading, summary));
        }
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND &&
            same_node(event.node, view->more))
            show_choice(view, "Report action", event.payload.menu_command.command);
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND &&
            same_node(event.node, view->review))
            show_choice(view, "Review action", event.payload.menu_command.command);
        if (!same_node(event.node, view->card))
            continue;
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION &&
            event.payload.notification_activation.control ==
                CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1)
            check(cui_bridge_set_text(view->app, view->heading, "Dismissed the report notice"));
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE)
            printf("Report notice %s after exit.\n",
                   event.payload.notification_close.cause ==
                           CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1
                       ? "expired"
                       : "closed");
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
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend =
                                      font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                  .title_utf8 = "Reports workspace",
                                  .font_path_utf8 = font,
                                  .width = 320,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_LABEL, "heading", "Reports workspace");
    cui_bridge_node card = child(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Report ready");
    check(cui_bridge_set_detail_text(app, card, "Review this draft or archive it for later."));
    const cui_bridge_text_defaults_v2 card_type = {.struct_size = sizeof card_type,
                                                   .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                                   .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                             CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                                   .font_size = 18,
                                                   .line_height = 22};
    check(cui_bridge_set_text_defaults_v2(app, card, &card_type));
    cui_bridge_notification_card_style_v1 surface = {
        .struct_size = sizeof surface,
        .schema_version = 1,
        .fields =
            CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1 | CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1 |
            CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1 | CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1,
        .fill_rgba = 0xf3f6ffff,
        .border_rgba = 0x8a9cb4ff,
        .border_width = 2,
        .top_left = 10,
        .top_right = 10,
        .bottom_left = 10,
        .bottom_right = 10};
    check(cui_bridge_notification_set_card_style_v1(app, card, sizeof surface, &surface));
    cui_bridge_notification_close_style_v1 close_button = {
        .struct_size = sizeof close_button,
        .schema_version = 1,
        .fields =
            CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_PRESSED_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1 |
            CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1,
        .hover_rgba = 0xdde7faff,
        .pressed_rgba = 0xc8d6efff,
        .icon_rgba = 0x344c79ff,
        .cursor = CUI_BRIDGE_CURSOR_POINTER_V1,
        .focus_mode = CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1};
    check(
        cui_bridge_notification_set_close_style_v1(app, card, sizeof close_button, &close_button));
    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
    cui_bridge_shadow_target_info_v1 info;
    check(cui_bridge_shadow_target_query_v1(app, card, sizeof target, &target, sizeof info, &info));
    if (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED) {
        cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                            .schema_version = 1,
                                            .count = 1,
                                            .top_left = 10,
                                            .top_right = 10,
                                            .bottom_left = 10,
                                            .bottom_right = 10};
        check(cui_bridge_box_shadow_from_css_v1(0, 6, 16, -2, 0x18306050, 0,
                                                sizeof shadow.layers[0], &shadow.layers[0]));
        check(cui_bridge_set_target_box_shadows_v1(app, card, sizeof target, &target, sizeof shadow,
                                                   &shadow));
    }

    cui_bridge_node body, actions;
    check(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                 "report-content", &body));
    check(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1,
                                                 "report-actions", &actions));
    (void)child(app, body, CUI_BRIDGE_LABEL, "visibility-label", "Report visibility");
    cui_bridge_node visibility =
        child(app, body, CUI_BRIDGE_RADIO_GROUP, "visibility", "Report visibility");
    cui_bridge_node private_report = child(app, visibility, CUI_BRIDGE_ITEM, "private", "Private");
    cui_bridge_node team_report = child(app, visibility, CUI_BRIDGE_ITEM, "team", "Workspace");
    check(cui_bridge_set_selected(app, visibility, private_report));
    cui_bridge_node notes = child(app, body, CUI_BRIDGE_COLLAPSIBLE, "notes", "Review checklist");
    cui_bridge_node checklist = child(app, notes, CUI_BRIDGE_TEXT_VIEW, "checklist",
                                      "**Before publishing**\n\n- Confirm the export format.\n"
                                      "- Check the review date and assigned reviewer.\n"
                                      "- Share the report with the workspace.");
    check(cui_bridge_set_visual_size(app, checklist, -1, 84));
    cui_bridge_node comment = child(app, notes, CUI_BRIDGE_TEXTAREA, "review-comment", NULL);
    check(cui_bridge_set_detail_text(app, comment, "Write a review comment"));
    const cui_bridge_textarea_layout_v1 comment_layout = {.struct_size = sizeof comment_layout,
                                                          .schema_version =
                                                              CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                                          .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
                                                          .min_rows = 1,
                                                          .max_rows = 3};
    check(cui_bridge_textarea_configure_layout_v1(app, comment, &comment_layout));
    cui_bridge_node details = child(app, body, CUI_BRIDGE_COLLAPSIBLE, "details", "Review details");
    cui_bridge_node checks = child(app, details, CUI_BRIDGE_GROUP_BOX, "checks", "Checks");
    cui_bridge_node summary = child(app, checks, CUI_BRIDGE_ALERT, "summary", "Checks passed");
    check(cui_bridge_set_detail_text(app, summary, "Ready to publish."));
    check(cui_bridge_set_severity_v1(app, summary, CUI_BRIDGE_SEVERITY_SUCCESS_V1));
    check(
        cui_bridge_shadow_target_query_v1(app, checks, sizeof target, &target, sizeof info, &info));
    if (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED) {
        cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                            .schema_version = 1,
                                            .count = 1,
                                            .top_left = 6,
                                            .top_right = 6,
                                            .bottom_left = 6,
                                            .bottom_right = 6};
        check(cui_bridge_box_shadow_from_css_v1(0, 3, 8, -1, 0x18306030, 0, sizeof shadow.layers[0],
                                                &shadow.layers[0]));
        check(cui_bridge_set_target_box_shadows_v1(app, checks, sizeof target, &target,
                                                   sizeof shadow, &shadow));
    }
    cui_bridge_node rating = child(app, checks, CUI_BRIDGE_RATING, "rating", "Rate this draft");
    check(cui_bridge_set_total(app, rating, 3));
    check(cui_bridge_set_design_size(app, rating, CUI_BRIDGE_SIZE_SM));
    check(cui_bridge_set_control_cursor_v1(app, rating, CUI_BRIDGE_CURSOR_POINTER_V1));
    (void)child(app, checks, CUI_BRIDGE_LABEL, "copies-label", "Export copies");
    cui_bridge_node copies = child(app, checks, CUI_BRIDGE_NUMBER_INPUT, "copies", "Export copies");
    check(cui_bridge_set_range(app, copies, 1, 10, 1));
    check(cui_bridge_set_value(app, copies, 2));
    check(cui_bridge_set_design_size(app, copies, CUI_BRIDGE_SIZE_SM));
    check(cui_bridge_set_visual_size(app, copies, 168, 0));
    cui_bridge_node title = child(app, details, CUI_BRIDGE_INPUT_GROUP, "Report title", "Draft");
    check(cui_bridge_set_detail_text(app, title, "Report title"));
    check(cui_bridge_input_set_submit_notifications_v1(app, title, 1));
    cui_bridge_node save_title = child(app, title, CUI_BRIDGE_ITEM, "save-title", "Save");
    check(cui_bridge_set_step_status(app, save_title, CUI_INPUT_GROUP_INLINE_END));
    cui_bridge_node format = child(app, details, CUI_BRIDGE_SELECT, "format", "Export format");
    cui_bridge_node pdf = child(app, format, CUI_BRIDGE_ITEM, "pdf", "PDF");
    (void)child(app, format, CUI_BRIDGE_ITEM, "csv", "CSV");
    check(cui_bridge_set_selected(app, format, pdf));
    cui_bridge_node reviewer = child(app, details, CUI_BRIDGE_COMBOBOX, "reviewer", NULL);
    check(cui_bridge_set_detail_text(app, reviewer, "Find a reviewer"));
    (void)child(app, reviewer, CUI_BRIDGE_ITEM, "ada", "Ada");
    (void)child(app, reviewer, CUI_BRIDGE_ITEM, "mae", "Mae");
    cui_bridge_node date =
        child(app, details, CUI_BRIDGE_DATE_PICKER, "review-date", "Review date");
    const cui_bridge_date_presentation_v1 date_display = {
        .struct_size = sizeof date_display,
        .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
        .locale = CUI_BRIDGE_DATE_LOCALE_EN_GB_V1};
    check(cui_bridge_set_date_presentation_v1(app, date, &date_display));
    check(cui_bridge_set_date(app, date, (cui_bridge_date){2026, 12, 1}));
    check(cui_bridge_set_gap(app, actions, 6));
    cui_bridge_node review = child(app, actions, CUI_BRIDGE_DROPDOWN_BUTTON, "review", "Review");
    check(cui_bridge_set_detail_text(app, review, "Review options"));
    cui_bridge_node draft = child(app, review, CUI_BRIDGE_ITEM, "draft", "Open latest draft");
    (void)child(app, review, CUI_BRIDGE_ITEM, "comments", "Show review comments");
    cui_bridge_node archive = child(app, actions, CUI_BRIDGE_BUTTON, "archive", "Archive");
    check(cui_bridge_set_button_variant(app, archive, CUI_BRIDGE_BUTTON_OUTLINE));
    cui_bridge_node more = child(app, actions, CUI_BRIDGE_MENU, "more", "More report actions");
    (void)child(app, more, CUI_BRIDGE_ITEM, "revisions", "Show revisions");
    cui_bridge_node history = child(app, more, CUI_BRIDGE_ITEM, "history", "Show export history");

    check(cui_bridge_notification_set_close_activation_v1(app, card, 1));
    check(cui_bridge_set_open(app, card, 1));
    workspace view = {.app = app,
                      .heading = heading,
                      .card = card,
                      .review = review,
                      .archive = archive,
                      .format = format,
                      .reviewer = reviewer,
                      .date = date,
                      .more = more,
                      .visibility = visibility,
                      .title = title,
                      .save_title = save_title,
                      .copies = copies};
    if (font) {
        status = cui_bridge_run(app, update_workspace, &view);
        cui_bridge_destroy(app);
        if (status != CUI_BRIDGE_CLOSED)
            check(status);
        return EXIT_SUCCESS;
    }
    check(cui_bridge_step(app, .4f));
    check(cui_bridge_step(app, .016f));
    /* A native host would queue real input before each step. */
    press(app, team_report);
    check(update_workspace(&view));
    char heading_text[64];
    uint32_t required;
    press(app, notes);
    check(update_workspace(&view));
    press(app, checklist);
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0));
    check(cui_bridge_step(app, .016f));
    char selected[256];
    check(
        cui_bridge_text_view_copy_selection(app, checklist, selected, sizeof selected, &required));
    if (strstr(selected, "Before publishing") != selected || !strstr(selected, "assigned reviewer"))
        exit(1);
    puts("Selected the Markdown review checklist");
    check(update_workspace(&view));
    press(app, comment);
    check(cui_bridge_queue_text(app, "Double-check the export format."));
    check(cui_bridge_step(app, .016f));
    cui_bridge_notification_v1 edited_comment;
    check(cui_bridge_poll_value_notification_v1(app, sizeof edited_comment,
                                                CUI_BRIDGE_VALUE_TEXT_V1, &edited_comment, selected,
                                                sizeof selected, &required));
    if (!same_node(edited_comment.node, comment) ||
        edited_comment.payload_kind != CUI_BRIDGE_PAYLOAD_TEXT ||
        strcmp(selected, "Double-check the export format.")) {
        fprintf(stderr, "Expected the copied text Change for the review comment.\n");
        exit(1);
    }
    puts(selected);
    press(app, notes);
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (strcmp(heading_text, "Visibility: Workspace"))
        exit(1);
    puts(heading_text);

    cui_bridge_rect primary;
    check(cui_bridge_dropdown_part_bounds(app, review, 0, &primary));
    press_rect(app, primary);

    cui_bridge_event event;
    check(cui_bridge_poll_event(app, &event));
    uint32_t open;
    check(cui_bridge_get_open(app, card, &open));
    if (event.type != CUI_BRIDGE_EVENT_CLICK || event.node.slot != review.slot ||
        event.node.generation != review.generation || !open) {
        fprintf(stderr, "Expected the Review action on a card that is still open.\n");
        cui_bridge_destroy(app);
        return 1;
    }
    check(cui_bridge_set_text(app, heading, "Reviewing the latest draft"));
    check(cui_bridge_step(app, .016f));
    puts("Reviewing the latest draft");

    cui_bridge_rect dropdown;
    check(cui_bridge_dropdown_part_bounds(app, review, 1, &dropdown));
    press_rect(app, dropdown);
    press(app, draft);
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (strcmp(heading_text, "Review action: Open latest draft"))
        exit(1);

    press(app, details);
    cui_bridge_event_ex disclosure;
    char text[1];
    check(cui_bridge_poll_event_ex(app, &disclosure, text, sizeof text, &required));
    if (disclosure.type != CUI_BRIDGE_EVENT_CHANGE || disclosure.node.slot != details.slot ||
        disclosure.node.generation != details.generation)
        exit(1);

    /* Rating star part indices start at 10. */
    cui_bridge_rect second_star;
    check(cui_bridge_numeric_part_bounds(app, rating, 11, &second_star));
    press_rect(app, second_star);
    cui_bridge_notification_v1 change;
    check(cui_bridge_poll_value_notification_v1(app, sizeof change, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                &change, text, sizeof text, &required));
    check(cui_bridge_get_open(app, card, &open));
    if (change.kind != CUI_BRIDGE_EVENT_CHANGE || change.node.slot != rating.slot ||
        change.node.generation != rating.generation ||
        change.payload_kind != CUI_BRIDGE_PAYLOAD_SCALAR || change.payload.scalar_value != 2 ||
        !open)
        exit(1);
    puts("Draft rated 2 of 3");
    cui_bridge_rect increment;
    check(cui_bridge_numeric_part_bounds(app, copies, 2, &increment));
    press_rect(app, increment);
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    check(cui_bridge_get_open(app, card, &open));
    if (strcmp(heading_text, "Export copies: 3") || !open)
        exit(1);
    puts(heading_text);
    check(cui_bridge_set_text(app, title, "Quarterly report"));
    press(app, save_title);
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (strcmp(heading_text, "Quarterly report"))
        exit(1);
    puts(heading_text);

    press(app, reviewer);
    check(cui_bridge_queue_text(app, "Ma"));
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
    check(cui_bridge_step(app, .016f));
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (strcmp(heading_text, "Assigned reviewer: Mae"))
        exit(1);

    press(app, date);
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0));
    check(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
    check(cui_bridge_step(app, .016f));
    check(update_workspace(&view));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (strcmp(heading_text, "Review date: 02/12/2026"))
        exit(1);
    puts(heading_text);

    press(app, more);
    press(app, history);
    check(update_workspace(&view));
    check(cui_bridge_get_open(app, card, &open));
    check(cui_bridge_get_text(app, heading, heading_text, sizeof heading_text, &required));
    if (!open || strcmp(heading_text, "Report action: Show export history"))
        exit(1);
    puts(heading_text);

    check(cui_bridge_set_open(app, card, 0));
    check(cui_bridge_step(app, .4f));
    check(next_notice(app, &change, text, sizeof text));
    if (change.payload_kind != CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE ||
        !same_node(change.node, card) ||
        change.payload.notification_close.cause != CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1)
        exit(1);
    puts("Report notice closed after exit.");
    cui_bridge_destroy(app);
    return 0;
}
