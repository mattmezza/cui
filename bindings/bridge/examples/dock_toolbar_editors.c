/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node filter, apply, limit, summary;
    char query[4097];
    double count_limit;
} reports;

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status update_summary(reports *view) {
    const char *titles[] = {"Sales review", "Support review", "June budget", "July budget"};
    unsigned matches = 0;
    for (size_t i = 0; i < sizeof(titles) / sizeof(*titles); ++i)
        matches += strstr(titles[i], view->query) != NULL;
    char label[64];
    unsigned visible = matches;
    if (view->count_limit < visible)
        visible = view->count_limit > 0 ? (unsigned)view->count_limit : 0;
    snprintf(label, sizeof label, "Showing %u of %u matching reports", visible, matches);
    return cui_bridge_set_text(view->app, view->summary, label);
}

static cui_bridge_status after_frame(void *userdata) {
    reports *view = userdata;
    cui_bridge_notification_v1 event;
    char text[4097];
    uint32_t bytes;
    cui_bridge_status status;
    while (
        (status = cui_bridge_poll_value_notification_v1(
             view->app, sizeof event, CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_SCALAR_V1,
             &event, text, sizeof text, &bytes)) == CUI_BRIDGE_OK) {
        if (event.kind == CUI_BRIDGE_NOTIFY_SUBMIT && same(event.node, view->filter)) {
            memcpy(view->query, text, bytes);
        } else if (event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, view->apply)) {
            status = cui_bridge_get_text(view->app, view->filter, view->query, sizeof view->query,
                                         &bytes);
        } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
                   same(event.node, view->limit)) {
            view->count_limit = event.payload.scalar_value;
        } else {
            continue;
        }
        if (status == CUI_BRIDGE_OK)
            status = update_summary(view);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "Dock toolbar example failed with status %u\n", (unsigned)status);
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node node(reports *view, cui_bridge_node parent, cui_bridge_kind kind,
                            const char *name) {
    cui_bridge_node result;
    require(cui_bridge_node_create(view->app, parent, kind, name, &result));
    return result;
}

static void click(reports *view, cui_bridge_node target) {
    cui_bridge_rect bounds;
    require(cui_bridge_node_bounds(view->app, target, &bounds));
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
}

int main(int argc, char **argv) {
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [font.ttf]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *font = argc == 2 ? argv[1] : NULL;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .width = 620,
                                        .height = 360,
                                        .title_utf8 = "Reports",
                                        .font_path_utf8 = font};
    cui_bridge_status status;
    reports view = {.app = cui_bridge_create(&options, &status), .count_limit = 1};
    require(status);
    cui_bridge_app *app = view.app;
    cui_bridge_node root = node(&view, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node dock = node(&view, root, CUI_BRIDGE_DOCK, "Panels");
    cui_bridge_node panel = node(&view, dock, CUI_BRIDGE_ITEM, "Reports");
    cui_bridge_node activity = node(&view, dock, CUI_BRIDGE_ITEM, "Activity");
    cui_bridge_node description = node(&view, activity, CUI_BRIDGE_LABEL, "Description");
    require(cui_bridge_set_text(app, description, "Activity has its own panel."));
    view.summary = node(&view, panel, CUI_BRIDGE_LABEL, "Results");
    cui_bridge_node toolbar;
    require(cui_bridge_dock_panel_toolbar_create_v1(app, panel, "Report filters", &toolbar));
    require(cui_bridge_set_gap(app, toolbar, 8));
    view.filter = node(&view, toolbar, CUI_BRIDGE_INPUT_GROUP, "Filter report titles");
    require(cui_bridge_set_detail_text(app, view.filter, "Search titles"));
    require(cui_bridge_set_visual_size(app, view.filter, 220, 0));
    require(cui_bridge_set_design_size(app, view.filter, CUI_BRIDGE_SIZE_SM));
    require(cui_bridge_input_set_submit_notifications_v1(app, view.filter, 1));
    view.apply = node(&view, view.filter, CUI_BRIDGE_ITEM, "Apply");
    require(cui_bridge_set_text(app, view.apply, "Apply"));
    require(cui_bridge_set_step_status(app, view.apply, 1)); /* Inline end. */
    view.limit = node(&view, toolbar, CUI_BRIDGE_NUMBER_INPUT, "Result limit");
    require(cui_bridge_set_text(app, view.limit, "Result limit"));
    require(cui_bridge_set_visual_size(app, view.limit, 94, 0));
    require(cui_bridge_set_design_size(app, view.limit, CUI_BRIDGE_SIZE_SM));
    require(cui_bridge_set_range(app, view.limit, 1, 4, 1));
    require(cui_bridge_set_value(app, view.limit, 1));
    require(update_summary(&view));
    if (font) {
        status = cui_bridge_run(app, after_frame, &view);
        if (status != CUI_BRIDGE_CLOSED)
            require(status);
    } else {
        require(cui_bridge_step(app, .016f));
        click(&view, view.filter);
        require(cui_bridge_queue_text(app, "review"));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(after_frame(&view));
        click(&view, view.limit);
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(after_frame(&view));
        char summary[64];
        uint32_t bytes;
        require(cui_bridge_get_text(app, view.summary, summary, sizeof summary, &bytes));
        if (strcmp(summary, "Showing 2 of 2 matching reports")) {
            cui_bridge_destroy(app);
            return EXIT_FAILURE;
        }
    }
    cui_bridge_destroy(app);
    return EXIT_SUCCESS;
}
