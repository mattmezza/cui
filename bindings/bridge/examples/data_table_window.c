/* SPDX-License-Identifier: MIT */
/* Scroll or jump through 100,000 records with an offline service. */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { messages = 100000, capacity = 24, deep_link = 75000 };
static const char *const columns[] = {"Subject", "Status"};

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node table, status, jump, deliver, fail;
    cui_bridge_data_table_window_request_v1 pending;
} inbox;

/* In an application, the worker would produce this data using a copied request.
   Apply it on the UI thread. The bridge copies the strings before returning. */
static cui_bridge_status deliver(inbox *view, cui_bridge_data_table_window_request_v1 request) {
    char subjects[capacity][32];
    const char *cells[capacity * 2];
    uint32_t keys[capacity];
    for (uint32_t i = 0; i < request.count; ++i) {
        const uint32_t row = request.first + i;
        snprintf(subjects[i], sizeof subjects[i], "Inbox message %u", (unsigned)(row + 1));
        cells[i * 2] = subjects[i];
        cells[i * 2 + 1] = row % 3 ? "Read" : "New";
        keys[i] = row + 1;
    }
    return cui_bridge_data_table_complete_window_v1(view->app, view->table, request.id, 2, cells,
                                                    keys, request.count);
}

static cui_bridge_status after_frame(void *user) {
    inbox *view = user;
    cui_bridge_event event;
    cui_bridge_status status;
    bool failed = false;
    while ((status = cui_bridge_poll_event(view->app, &event)) == CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        if (event.node.slot == view->jump.slot) {
            status = cui_bridge_data_table_reveal_index_v1(view->app, view->table, deep_link);
        } else if (event.node.slot == view->deliver.slot && view->pending.id) {
            status = deliver(view, view->pending);
            view->pending.id = 0;
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_set_text(view->app, view->status, "Rows loaded");
        } else if (event.node.slot == view->fail.slot && view->pending.id) {
            status =
                cui_bridge_data_table_cancel_window_v1(view->app, view->table, view->pending.id, 1);
            view->pending.id = 0;
            failed = status == CUI_BRIDGE_OK;
        }
        if (status != CUI_BRIDGE_OK && status != CUI_BRIDGE_STALE_HANDLE)
            return status;
    }
    if (status != CUI_BRIDGE_EMPTY)
        return status;

    cui_bridge_data_table_window_request_v1 request;
    status =
        cui_bridge_data_table_claim_window_v1(view->app, view->table, sizeof request, &request);
    if (status != CUI_BRIDGE_OK)
        return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
    view->pending = request;
    char label[120];
    snprintf(label, sizeof label, "%s rows %u–%u. Select Deliver rows to complete.",
             failed ? "Retrying" : "Loading", (unsigned)(request.first + 1),
             (unsigned)(request.first + request.count));
    return cui_bridge_set_text(view->app, view->status, label);
}

static bool click(inbox *view, cui_bridge_node button) {
    cui_bridge_rect rect;
    if (cui_bridge_node_bounds(view->app, button, &rect) != CUI_BRIDGE_OK)
        return false;
    const float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    return cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK &&
           cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK &&
           cui_bridge_step(view->app, .016f) == CUI_BRIDGE_OK && after_frame(view) == CUI_BRIDGE_OK;
}

static bool simulate(inbox *view) {
    if (cui_bridge_step(view->app, .016f) != CUI_BRIDGE_OK || after_frame(view) != CUI_BRIDGE_OK ||
        !view->pending.id)
        return false;
    const cui_bridge_data_table_window_request_v1 initial = view->pending;
    if (!click(view, view->jump) || cui_bridge_step(view->app, .016f) != CUI_BRIDGE_OK ||
        after_frame(view) != CUI_BRIDGE_OK || view->pending.visible_begin != deep_link ||
        deliver(view, initial) != CUI_BRIDGE_STALE_HANDLE)
        return false;
    const cui_bridge_data_table_window_request_v1 missed = view->pending;
    char copied[32];
    uint32_t required;
    return click(view, view->fail) && view->pending.id && view->pending.id != missed.id &&
           deliver(view, missed) == CUI_BRIDGE_STALE_HANDLE && click(view, view->deliver) &&
           !view->pending.id &&
           cui_bridge_data_table_get_cell(view->app, view->table, deep_link, 0, copied,
                                          sizeof copied, &required) == CUI_BRIDGE_OK &&
           strcmp(copied, "Inbox message 75001") == 0;
}

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "DataTable window example failed at line %d\n", __LINE__);             \
            goto failed;                                                                           \
        }                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    const bool smoke = argc == 3 && strcmp(argv[1], "--smoke") == 0;
    if (argc > 2 && !smoke) {
        fprintf(stderr, "Usage: %s [[--smoke] font.ttf]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *font = argc > 1 ? argv[argc - 1] : NULL;
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
        .width = 590,
        .height = 420,
        .title_utf8 = "Indexed inbox",
        .font_path_utf8 = font,
    };
    cui_bridge_status status;
    inbox view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, toolbar, statusbar;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "inbox",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_ROW, "toolbar", &toolbar) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_visual_size(view.app, toolbar, -1, 40) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, toolbar, CUI_BRIDGE_BUTTON, "jump", &view.jump) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.jump, "Jump to row 75,001") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, toolbar, CUI_BRIDGE_BUTTON, "deliver", &view.deliver) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.deliver, "Deliver rows") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, toolbar, CUI_BRIDGE_BUTTON, "fail", &view.fail) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.fail, "Simulate failure") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_DATA_TABLE, "messages", &view.table) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_visual_size(view.app, view.table, -1, -1) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_ROW, "statusbar", &statusbar) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_visual_size(view.app, statusbar, -1, 30) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, statusbar, CUI_BRIDGE_LABEL, "status", &view.status) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_design_size(view.app, view.table, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_data_table_set_window_source_v1(view.app, view.table, columns, 2, messages,
                                                     capacity) == CUI_BRIDGE_OK);
    if (font && !smoke) {
        status = cui_bridge_run(view.app, after_frame, &view);
        CHECK(status == CUI_BRIDGE_OK || status == CUI_BRIDGE_CLOSED);
    } else {
        CHECK(simulate(&view));
        puts("Loaded a far inbox window after retry. Stale responses were discarded.");
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;
failed:
    cui_bridge_destroy(view.app);
    return EXIT_FAILURE;
}
