/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node tree, archive, clear, move, count_label;
} file_picker;

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void check(cui_bridge_status status) {
    if (status == CUI_BRIDGE_OK)
        return;
    fprintf(stderr, "%s\n", cui_bridge_status_message(status));
    exit(EXIT_FAILURE);
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *label) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        check(cui_bridge_set_text(app, node, label));
    return node;
}

static uint32_t selected_files(file_picker *picker, cui_bridge_node selected[64]) {
    uint32_t mode, count;
    check(cui_bridge_tree_get_selection_v1(picker->app, picker->tree, &mode, selected, 64, &count));
    return count;
}

static void refresh_count(file_picker *picker) {
    cui_bridge_node selected[64];
    uint32_t count = selected_files(picker, selected);
    char label[32];
    snprintf(label, sizeof label, "%u selected", (unsigned)count);
    check(cui_bridge_set_text(picker->app, picker->count_label, label));
    check(cui_bridge_set_disabled(picker->app, picker->move, count == 0));
}

static void move_to_archive(file_picker *picker, const cui_bridge_node *dragged,
                            cui_bridge_node anchor, uint32_t placement) {
    cui_bridge_node files[64];
    uint32_t count = selected_files(picker, files);
    if (dragged) {
        bool in_selection = false;
        for (uint32_t i = 0; i < count; ++i)
            in_selection |= same(files[i], *dragged);
        if (!in_selection) {
            files[0] = *dragged;
            count = 1;
        }
    }
    if (count)
        check(cui_bridge_tree_items_move_v1(picker->app, files, count, anchor, placement));
    refresh_count(picker);
}

static cui_bridge_status dispatch(void *user) {
    file_picker *picker = user;
    cui_bridge_collection_notification_v1 record;
    uint32_t required_text, required_items;
    char text[1];
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                picker->app, sizeof record,
                CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2 | CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2,
                &record, text, sizeof text, &required_text, NULL, 0, &required_items, NULL)) ==
           CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP) {
            refresh_count(picker);
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event->node, picker->clear)) {
            check(cui_bridge_tree_set_selection_v1(picker->app, picker->tree,
                                                   CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1, NULL, 0));
            refresh_count(picker);
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event->node, picker->move)) {
            move_to_archive(picker, NULL, picker->archive, CUI_BRIDGE_TREE_MOVE_INTO_V1);
        } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_TRANSFER) {
            cui_bridge_tree_transfer_notice_v1 request = event->payload.tree_transfer;
            if (same(request.destination, picker->archive))
                move_to_archive(picker, &event->node, request.anchor, request.placement);
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(file_picker *picker, cui_bridge_node item) {
    cui_bridge_rect bounds;
    check(cui_bridge_node_bounds(picker->app, item, &bounds));
    const float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    check(cui_bridge_queue_pointer(picker->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(picker->app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(picker->app, .016f));
    check(dispatch(picker));
}

static void drag_to_archive(file_picker *picker, cui_bridge_node item) {
    cui_bridge_rect from, to;
    check(cui_bridge_node_bounds(picker->app, item, &from));
    check(cui_bridge_node_bounds(picker->app, picker->archive, &to));
    check(cui_bridge_queue_pointer(picker->app, CUI_BRIDGE_POINTER_DOWN, from.x + from.width / 2,
                                   from.y + from.height / 2));
    check(cui_bridge_queue_pointer(picker->app, CUI_BRIDGE_POINTER_MOVE, to.x + to.width / 2,
                                   to.y + to.height / 2));
    check(cui_bridge_queue_pointer(picker->app, CUI_BRIDGE_POINTER_UP, to.x + to.width / 2,
                                   to.y + to.height / 2));
    check(cui_bridge_step(picker->app, .016f));
    check(dispatch(picker));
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
                                  .font_path_utf8 = font,
                                  .title_utf8 = "Select project files",
                                  .width = 480,
                                  .height = 420};
    cui_bridge_status status;
    file_picker picker = {.app = cui_bridge_create(&options, &status)};
    check(status);
    cui_bridge_app *app = picker.app;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    check(cui_bridge_set_root_padding(app, root, 24));
    add(app, root, CUI_BRIDGE_LABEL, "title", "Project files");
    picker.tree = add(app, root, CUI_BRIDGE_TREE, "files", NULL);
    check(cui_bridge_set_visual_size(app, picker.tree, 432, 100));
    cui_bridge_node folder = add(app, picker.tree, CUI_BRIDGE_ITEM, "docs", "Documentation");
    cui_bridge_node readme, release;
    check(cui_bridge_tree_item_append_child_v1(app, folder, "readme", &readme));
    check(cui_bridge_set_text(app, readme, "README.md"));
    check(cui_bridge_tree_item_set_row_height_v1(app, readme, 44));
    cui_bridge_node readme_content;
    check(cui_bridge_tree_item_content_create_v1(app, readme, "readme details", &readme_content));
    cui_bridge_node details = add(app, readme_content, CUI_BRIDGE_COLUMN, "summary", NULL);
    add(app, details, CUI_BRIDGE_LABEL, "name", "README.md");
    add(app, details, CUI_BRIDGE_LABEL, "type", "Markdown");
    check(cui_bridge_tree_item_append_child_v1(app, folder, "release", &release));
    check(cui_bridge_set_text(app, release, "Release notes.md"));
    check(cui_bridge_set_checked(app, folder, 1));
    check(cui_bridge_tree_set_selection_v1(app, picker.tree, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1,
                                           NULL, 0));
    cui_bridge_node actions = add(app, root, CUI_BRIDGE_ROW, "actions", NULL);
    check(cui_bridge_set_gap(app, actions, 8));
    picker.move = add(app, actions, CUI_BRIDGE_BUTTON, "move", "Move selected to Archive");
    picker.clear = add(app, actions, CUI_BRIDGE_BUTTON, "clear", "Clear selection");
    picker.count_label = add(app, root, CUI_BRIDGE_LABEL, "count", "0 selected");
    add(app, root, CUI_BRIDGE_LABEL, "archive title", "Archive");
    picker.archive = add(app, root, CUI_BRIDGE_TREE, "archive", NULL);
    check(cui_bridge_set_visual_size(app, picker.archive, 432, 100));
    check(
        cui_bridge_tree_set_drop_requests_v1(app, picker.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
    check(cui_bridge_tree_set_drop_requests_v1(app, picker.archive,
                                               CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1));
    check(cui_bridge_tree_set_drop_group_v1(app, picker.tree, 1));
    check(cui_bridge_tree_set_drop_group_v1(app, picker.archive, 1));
    refresh_count(&picker);
    if (font) {
        status = cui_bridge_run(app, dispatch, &picker);
    } else {
        check(cui_bridge_step(app, .016f));
        click(&picker, readme);
        click(&picker, release);
        cui_bridge_node selected[64];
        status = selected_files(&picker, selected) == 2 && selected[0].slot == readme.slot &&
                         selected[1].slot == release.slot
                     ? CUI_BRIDGE_OK
                     : CUI_BRIDGE_INVALID_STATE;
        check(status);
        click(&picker, picker.clear);
        check(selected_files(&picker, selected) == 0 ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE);
        click(&picker, readme);
        click(&picker, release);
        cui_bridge_rect before, after;
        check(cui_bridge_node_bounds(app, readme, &before));
        click(&picker, picker.move);
        check(cui_bridge_step(app, .016f));
        check(cui_bridge_node_bounds(app, readme, &after));
        check(selected_files(&picker, selected) == 0 && after.y > before.y
                  ? CUI_BRIDGE_OK
                  : CUI_BRIDGE_INVALID_STATE);
        const cui_bridge_node files[] = {readme, release};
        check(cui_bridge_tree_items_move_v1(app, files, 2, folder, CUI_BRIDGE_TREE_MOVE_INTO_V1));
        check(cui_bridge_step(app, .016f));
        click(&picker, readme);
        click(&picker, release);
        drag_to_archive(&picker, readme);
        check(cui_bridge_step(app, .016f));
        check(cui_bridge_node_bounds(app, readme, &after));
        status = selected_files(&picker, selected) == 0 && after.y > before.y
                     ? CUI_BRIDGE_OK
                     : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        check(status);
    return EXIT_SUCCESS;
}
