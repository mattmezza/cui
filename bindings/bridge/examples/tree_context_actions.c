/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node filter, tree, workspace, readme, actions, dialog, target_label, inspect, status;
    cui_bridge_node reveal, target, inspected, archive, move, moved;
} explorer;

static int same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void require_at(cui_bridge_status status, const char *operation) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s: %s\n", operation, cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

#define require(operation) require_at((operation), #operation)

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *label) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        require(cui_bridge_set_text(app, node, label));
    return node;
}

static void open_actions(explorer *files, cui_bridge_node item) {
    if (!same(item, files->readme) && !same(item, files->workspace))
        return;
    files->target = item;
    require(cui_bridge_set_text(files->app, files->target_label,
                                same(item, files->readme) ? "README.md" : "Workspace"));
    require(cui_bridge_set_open(files->app, files->dialog, 1));
}

static cui_bridge_status move_entry(explorer *files, cui_bridge_node item, cui_bridge_node anchor,
                                    cui_bridge_tree_move_placement_v1 placement) {
    cui_bridge_status status = cui_bridge_tree_item_move_v1(files->app, item, anchor, placement);
    if (status == CUI_BRIDGE_STALE_HANDLE || status == CUI_BRIDGE_INVALID_STATE)
        return cui_bridge_set_text(files->app, files->status, "Choose another destination.");
    if (status != CUI_BRIDGE_OK)
        return status;
    files->moved = item;
    status = cui_bridge_tree_reveal_item_v1(files->app, files->tree, item,
                                            CUI_BRIDGE_TREE_REVEAL_NEAREST_V1, 1);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_set_text(files->app, files->status, "Moved entry.");
}

static cui_bridge_status handle_events(void *user) {
    explorer *files = user;
    cui_bridge_collection_notification_v1 record;
    uint32_t required_text, required_items;
    char text[4097]; /* The retained Input accepts at most 4096 UTF-8 bytes. */
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                files->app, sizeof record,
                CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2 | CUI_BRIDGE_COLLECTION_TREE_DROP_V2, &record,
                text, sizeof text, &required_text, NULL, 0, &required_items, NULL)) ==
           CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (event->kind == CUI_BRIDGE_NOTIFY_CHANGE && same(event->node, files->filter)) {
            status = cui_bridge_tree_set_filter_v1(files->app, files->tree, text);
            if (status == CUI_BRIDGE_CAPACITY)
                require(cui_bridge_set_text(files->app, files->status,
                                            "Use at most 255 UTF-8 bytes to filter."));
            else if (status == CUI_BRIDGE_OK)
                require(
                    cui_bridge_set_text(files->app, files->status, "Choose a file to inspect."));
            else
                return status;
        } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_CONTEXT &&
                   same(event->payload.tree_context.tree, files->tree)) {
            open_actions(files, event->node);
        } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_DROP &&
                   same(event->payload.tree_drop.tree, files->tree)) {
            cui_bridge_tree_drop_notice_v1 request = event->payload.tree_drop;
            status = move_entry(files, event->node, request.anchor, request.placement);
            if (status != CUI_BRIDGE_OK)
                return status;
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE) {
            if (same(event->node, files->reveal)) {
                require(cui_bridge_tree_reveal_item_v1(files->app, files->tree, files->readme,
                                                       CUI_BRIDGE_TREE_REVEAL_CENTER_V1, 1));
            } else if (same(event->node, files->actions)) {
                cui_bridge_node selected;
                require(cui_bridge_get_selected(files->app, files->tree, &selected));
                open_actions(files, selected);
            } else if (same(event->node, files->inspect)) {
                files->inspected = files->target;
                require(cui_bridge_set_text(files->app, files->status,
                                            same(files->target, files->readme)
                                                ? "Inspected README.md"
                                                : "Inspected Workspace"));
                require(cui_bridge_set_open(files->app, files->dialog, 0));
            } else if (same(event->node, files->move)) {
                status =
                    move_entry(files, files->target, files->archive, CUI_BRIDGE_TREE_MOVE_INTO_V1);
                if (status != CUI_BRIDGE_OK)
                    return status;
                require(cui_bridge_set_open(files->app, files->dialog, 0));
            }
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(explorer *files, cui_bridge_node node, cui_bridge_pointer_button button) {
    cui_bridge_rect bounds;
    require(cui_bridge_node_bounds(files->app, node, &bounds));
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    require(cui_bridge_queue_pointer_button_v1(files->app, CUI_BRIDGE_POINTER_DOWN, button, x, y));
    require(cui_bridge_queue_pointer_button_v1(files->app, CUI_BRIDGE_POINTER_UP, button, x, y));
    require(cui_bridge_step(files->app, .016f));
    require(handle_events(files));
}

static void drag_into(explorer *files, cui_bridge_node item, cui_bridge_node target) {
    cui_bridge_rect source, anchor;
    require(cui_bridge_node_bounds(files->app, item, &source));
    require(cui_bridge_node_bounds(files->app, target, &anchor));
    float x = anchor.x + anchor.width * .7f, y = anchor.y + anchor.height * .5f;
    require(cui_bridge_queue_pointer(files->app, CUI_BRIDGE_POINTER_DOWN,
                                     source.x + source.width * .7f,
                                     source.y + source.height * .5f));
    require(cui_bridge_queue_pointer(files->app, CUI_BRIDGE_POINTER_MOVE, x, y));
    require(cui_bridge_queue_pointer(files->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(files->app, .016f));
    require(handle_events(files));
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
                                  .title_utf8 = "File actions",
                                  .font_path_utf8 = font,
                                  .width = 520,
                                  .height = 420};
    cui_bridge_status status;
    explorer files = {.app = cui_bridge_create(&options, &status)};
    require(status);
    cui_bridge_app *app = files.app;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    require(cui_bridge_set_root_padding(app, root, 24));
    add(app, root, CUI_BRIDGE_LABEL, "title", "Project files");
    files.filter = add(app, root, CUI_BRIDGE_INPUT, "Filter files", NULL);
    require(cui_bridge_input_set_placeholder_v1(app, files.filter, "Filter files"));
    files.reveal = add(app, root, CUI_BRIDGE_BUTTON, "reveal", "Reveal README.md");
    cui_bridge_node pane = add(app, root, CUI_BRIDGE_COLUMN, "file-pane", NULL);
    const cui_bridge_text_defaults_v2 file_type = {
        .struct_size = sizeof file_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 16,
        .line_height = 20,
        .weight = CUI_BRIDGE_FONT_WEIGHT_MEDIUM,
    };
    require(cui_bridge_set_visual_size(app, pane, -1, 0));
    require(cui_bridge_set_text_defaults_v2(app, pane, &file_type));
    files.tree = add(app, pane, CUI_BRIDGE_TREE, "files", NULL);
    require(cui_bridge_set_visual_size(app, files.tree, -1, 200));
    files.workspace = add(app, files.tree, CUI_BRIDGE_ITEM, "workspace", "Workspace");
    require(cui_bridge_tree_item_append_child_v1(app, files.workspace, "readme", &files.readme));
    require(cui_bridge_set_text(app, files.readme, "README.md"));
    cui_bridge_node readme_row;
    require(
        cui_bridge_tree_item_content_create_v1(app, files.readme, "Readme content", &readme_row));
    require(cui_bridge_set_gap(app, readme_row, 8));
    cui_bridge_node icon = add(app, readme_row, CUI_BRIDGE_ICON, "Readme icon", "file-text");
    require(cui_bridge_set_visual_size(app, icon, 14, 14));
    (void)add(app, readme_row, CUI_BRIDGE_LABEL, "Readme label", "README.md");
    cui_bridge_node type = add(app, readme_row, CUI_BRIDGE_BADGE, "Readme type", "MD");
    cui_bridge_node license;
    require(cui_bridge_tree_item_append_child_v1(app, files.workspace, "license", &license));
    require(cui_bridge_set_text(app, license, "LICENSE"));
    files.archive = add(app, files.tree, CUI_BRIDGE_ITEM, "archive", "Archive");
    cui_bridge_node archive_note;
    require(
        cui_bridge_tree_item_append_child_v1(app, files.archive, "archive-guide", &archive_note));
    require(cui_bridge_set_text(app, archive_note, "Archive guide.md"));
    require(cui_bridge_set_selected(app, files.tree, files.workspace));
    require(cui_bridge_tree_set_context_requests_v1(app, files.tree, 1));
    require(
        cui_bridge_tree_set_drop_requests_v1(app, files.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
    files.actions = add(app, root, CUI_BRIDGE_BUTTON, "actions", "File actions");
    files.status = add(app, root, CUI_BRIDGE_LABEL, "status", "Choose a file to inspect.");
    files.dialog = add(app, root, CUI_BRIDGE_DIALOG, "dialog", "File actions");
    files.target_label = add(app, files.dialog, CUI_BRIDGE_LABEL, "target", NULL);
    files.inspect = add(app, files.dialog, CUI_BRIDGE_BUTTON, "inspect", "Inspect entry");
    files.move = add(app, files.dialog, CUI_BRIDGE_BUTTON, "move", "Move to Archive");

    if (font)
        status = cui_bridge_run(app, handle_events, &files);
    else {
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect bounds;
        require(cui_bridge_node_bounds(app, files.tree, &bounds));
        if (bounds.width != options.width - 48)
            require(CUI_BRIDGE_INVALID_STATE);
        if (cui_bridge_node_bounds(app, files.readme, &bounds) != CUI_BRIDGE_INVALID_STATE)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&files, files.reveal, CUI_BRIDGE_POINTER_PRIMARY);
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_node_bounds(app, files.readme, &bounds));
        require(cui_bridge_set_checked(app, files.workspace, 0));
        click(&files, files.filter, CUI_BRIDGE_POINTER_PRIMARY);
        require(cui_bridge_queue_text(app, "EADME"));
        require(cui_bridge_step(app, .016f));
        require(handle_events(&files));
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect hidden;
        if (cui_bridge_node_bounds(app, license, &hidden) != CUI_BRIDGE_INVALID_STATE)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&files, type, CUI_BRIDGE_POINTER_SECONDARY);
        require(cui_bridge_step(app, .016f));
        click(&files, files.inspect, CUI_BRIDGE_POINTER_PRIMARY);
        require(cui_bridge_step(app, .016f));
        click(&files, type, CUI_BRIDGE_POINTER_SECONDARY);
        require(cui_bridge_step(app, .016f));
        click(&files, files.move, CUI_BRIDGE_POINTER_PRIMARY);
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_node_bounds(app, type, &bounds));
        cui_bridge_node selected;
        require(cui_bridge_get_selected(app, files.tree, &selected));
        status = same(selected, files.workspace) && same(files.inspected, files.readme) &&
                         same(files.moved, files.readme)
                     ? CUI_BRIDGE_OK
                     : CUI_BRIDGE_INVALID_STATE;
        if (status == CUI_BRIDGE_OK) {
            require(cui_bridge_tree_set_filter_v1(app, files.tree, ""));
            require(cui_bridge_tree_reveal_item_v1(app, files.tree, files.readme,
                                                   CUI_BRIDGE_TREE_REVEAL_NEAREST_V1, 1));
            require(cui_bridge_step(app, .016f));
            files.moved = (cui_bridge_node){0};
            drag_into(&files, files.readme, files.workspace);
            require(cui_bridge_step(app, .016f));
            if (!same(files.moved, files.readme)) {
                fprintf(stderr, "Expected README.md drop into Workspace.\n");
                status = CUI_BRIDGE_INVALID_STATE;
            }
        }
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
