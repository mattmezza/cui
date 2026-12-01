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

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static cui_bridge_node row(cui_bridge_app *app, cui_bridge_node table, const char *key,
                           const char *file, const char *review, const char *changed) {
    cui_bridge_node item = child(app, table, CUI_BRIDGE_ITEM, key, NULL);
    const char *values[] = {file, review, changed};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        char cell_key[64];
        int length = snprintf(cell_key, sizeof cell_key, "%s-cell-%zu", key, i);
        if (length < 0 || (size_t)length >= sizeof cell_key)
            require(CUI_BRIDGE_INVALID_ARGUMENT);
        (void)child(app, item, CUI_BRIDGE_ITEM, cell_key, values[i]);
    }
    return item;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node review, approve, caption;
    bool reviewed, approved;
} review_actions;

static cui_bridge_status handle_actions(void *user) {
    review_actions *actions = user;
    cui_bridge_notification_v1 notice;
    char text[64];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(
                actions->app, sizeof notice, CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                sizeof text, &required)) == CUI_BRIDGE_OK) {
        if (notice.node.slot != actions->review.slot ||
            notice.node.generation != actions->review.generation)
            continue;
        if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
            const cui_bridge_node item = notice.payload.menu_command.command;
            actions->approved = item.slot == actions->approve.slot &&
                                item.generation == actions->approve.generation;
            status =
                cui_bridge_set_text(actions->app, actions->caption,
                                    actions->approved ? "Draft approved" : "Changes requested");
            if (status != CUI_BRIDGE_OK)
                return status;
        } else if (notice.legacy.type == CUI_BRIDGE_EVENT_CLICK) {
            status = cui_bridge_set_text(actions->app, actions->caption, "Review queued");
            if (status != CUI_BRIDGE_OK)
                return status;
            actions->reviewed = true;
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
                                        .title_utf8 = "Review files",
                                        .font_path_utf8 = font,
                                        .width = 544,
                                        .height = 324};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_COLUMN, "heading", NULL);
    require(cui_bridge_set_text_defaults_v1(app, heading, 24, 0, 0));
    (void)child(app, heading, CUI_BRIDGE_LABEL, "title", "Review files");
    cui_bridge_node table = child(app, root, CUI_BRIDGE_TABLE, "Document review queue", NULL);
    require(cui_bridge_set_visual_size(app, table, 480, 0));
    require(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_LG));
    const cui_bridge_table_row_style_v1 palette = {
        .struct_size = sizeof palette,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1 | CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1,
        .header_rgba = UINT32_C(0xdceaffff),
        .alternate_rgba = UINT32_C(0xf1f5fbff),
    };
    require(cui_bridge_table_set_row_style_v1(app, table, &palette));
    const cui_bridge_table_column_style_v1 columns[] = {
        {.minimum = 144, .grow = 3},
        {.minimum = 96,
         .grow = 2,
         .header_align = CUI_BRIDGE_TABLE_ALIGN_CENTER_V1,
         .cell_align = CUI_BRIDGE_TABLE_ALIGN_CENTER_V1},
        {.minimum = 120,
         .header_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1,
         .cell_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1},
    };
    require(cui_bridge_table_configure_grid_v1(
        app, table, columns, sizeof columns / sizeof columns[0], sizeof columns[0],
        CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1));

    cui_bridge_node header, body, footer, caption;
    require(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_HEADER_V1,
                                               "table-header", &header));
    require(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_BODY_V1,
                                               "table-body", &body));
    require(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_FOOTER_V1,
                                               "table-footer", &footer));
    require(cui_bridge_table_caption_create_v1(app, table, "table-caption", &caption));
    require(cui_bridge_set_text(app, caption, "Workspace files ready for review"));
    const cui_bridge_table_part_style_v1 footer_style = {
        .struct_size = sizeof footer_style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1 |
                  CUI_BRIDGE_TABLE_PART_STYLE_BORDER_V1 | CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1,
        .background_rgba = UINT32_C(0x18426aff),
        .border_rgba = UINT32_C(0x74b9eeff),
        .border_widths = {0, 0, 2, 0},
        .text_rgba = UINT32_C(0xffffffff),
    };
    require(cui_bridge_table_set_part_style_v1(app, footer, &footer_style));
    (void)row(app, header, "header", "File", "Review", "Changed");
    (void)row(app, body, "outline", "Outline", "Approved", "Today");
    cui_bridge_node draft = row(app, body, "draft", "Draft", "In review", "Yesterday");
    (void)row(app, body, "appendix", "Appendix", "Queued", "Monday");
    cui_bridge_node summary = child(app, footer, CUI_BRIDGE_ITEM, "summary-row", NULL);
    cui_bridge_node message =
        child(app, summary, CUI_BRIDGE_ITEM, "summary-cell", "1 of 3 files approved");
    require(cui_bridge_table_set_cell_span_v1(app, message, 3));
    const cui_bridge_table_cell_style_v1 summary_style = {
        .struct_size = sizeof summary_style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1 | CUI_BRIDGE_TABLE_CELL_STYLE_BORDER_V1,
        .padding = {16, 4, 2, 2},
        .border_widths = {3, 0, 0, 0},
        .border_rgba = UINT32_C(0x74b9eeff),
    };
    require(cui_bridge_table_set_cell_style_v1(app, message, &summary_style));
    cui_bridge_node summary_content;
    require(cui_bridge_table_cell_live_content_create_v1(app, message, "summary-content",
                                                         &summary_content));
    require(cui_bridge_set_gap(app, summary_content, 8));
    (void)child(app, summary_content, CUI_BRIDGE_BADGE, "summary-badge", "Review");
    (void)child(app, summary_content, CUI_BRIDGE_LABEL, "summary-label", "1 of 3 files approved");

    cui_bridge_node review =
        child(app, summary_content, CUI_BRIDGE_DROPDOWN_BUTTON, "review", "Review files");
    require(cui_bridge_set_design_size(app, review, CUI_BRIDGE_SIZE_XS));
    require(cui_bridge_set_visual_size(app, review, 132, 0));
    const cui_bridge_node approve = child(app, review, CUI_BRIDGE_ITEM, "approve", "Approve draft");
    (void)child(app, review, CUI_BRIDGE_ITEM, "changes", "Request changes");
    review_actions actions = {.app = app, .review = review, .approve = approve, .caption = caption};
    if (font)
        status = cui_bridge_run(app, handle_actions, &actions);
    else {
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect bounds;
        cui_bridge_rect merged;
        cui_bridge_rect content, footnote, button;
        require(cui_bridge_node_bounds(app, draft, &bounds));
        require(cui_bridge_node_bounds(app, message, &merged));
        require(cui_bridge_node_bounds(app, summary_content, &content));
        require(cui_bridge_node_bounds(app, caption, &footnote));
        require(cui_bridge_dropdown_part_bounds(app, review, 0, &button));
        if (bounds.height != 40 || merged.width != 480 || content.width != 460 ||
            footnote.y < merged.y + merged.height || button.width <= 0 ||
            button.x + button.width > content.x + content.width)
            status = CUI_BRIDGE_INVALID_STATE;
        if (status == CUI_BRIDGE_OK) {
            float x = button.x + button.width / 2, y = button.y + button.height / 2;
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
            require(cui_bridge_step(app, .016f));
            status = handle_actions(&actions);
            if (status == CUI_BRIDGE_OK && !actions.reviewed)
                status = CUI_BRIDGE_INVALID_STATE;
        }
        if (status == CUI_BRIDGE_OK) {
            require(cui_bridge_dropdown_part_bounds(app, review, 1, &button));
            float x = button.x + button.width / 2, y = button.y + button.height / 2;
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
            require(cui_bridge_step(app, .016f));
            require(cui_bridge_node_bounds(app, approve, &button));
            if (button.width <= 0 || button.height <= 0)
                require(CUI_BRIDGE_INVALID_STATE);
            x = button.x + button.width / 2;
            y = button.y + button.height / 2;
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
            require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
            require(cui_bridge_step(app, .016f));
            status = handle_actions(&actions);
            if (status == CUI_BRIDGE_OK && !actions.approved)
                status = CUI_BRIDGE_INVALID_STATE;
        }
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
