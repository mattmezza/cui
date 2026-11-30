/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge_plot.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node plot, pan, zoom, reset, readout;
} workspace;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *label) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        require(cui_bridge_set_text(app, node, label));
    return node;
}

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status update(void *user) {
    workspace *view = user;
    cui_bridge_event event;
    cui_bridge_status status;
    const cui_plot_point center = {.5, .5};
    while ((status = cui_bridge_poll_event(view->app, &event)) == CUI_BRIDGE_OK) {
        if (same(event.node, view->pan))
            status = cui_bridge_plot_transform_viewport_v1(view->app, view->plot, 40, 0, 1, center);
        else if (same(event.node, view->zoom))
            status = cui_bridge_plot_transform_viewport_v1(view->app, view->plot, 0, 0, 2, center);
        else if (same(event.node, view->reset))
            status = cui_bridge_plot_reset_viewport_v1(view->app, view->plot);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    if (status != CUI_BRIDGE_EMPTY)
        return status;
    cui_bridge_plot_scales_v1 scales;
    status = cui_bridge_plot_get_scales_v1(view->app, view->plot, &scales);
    if (status != CUI_BRIDGE_OK)
        return status;
    char readout[128], current[128];
    uint32_t required;
    snprintf(readout, sizeof readout, "Minutes %.1f to %.1f   Requests %.0f to %.0f",
             scales.x.domain_min, scales.x.domain_max, scales.y.domain_min, scales.y.domain_max);
    status = cui_bridge_get_text(view->app, view->readout, current, sizeof current, &required);
    if (status != CUI_BRIDGE_OK || !strcmp(current, readout))
        return status;
    return cui_bridge_set_text(view->app, view->readout, readout);
}

static void click(workspace *view, cui_bridge_node node) {
    cui_bridge_rect rect;
    require(cui_bridge_node_bounds(view->app, node, &rect));
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(update(view));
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
                                        .title_utf8 = "Request activity",
                                        .font_path_utf8 = font,
                                        .width = 520,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    require(cui_bridge_set_gap(app, root, 12));
    (void)child(app, root, CUI_BRIDGE_LABEL, "title", "Requests over the last hour");
    workspace view = {.app = app,
                      .plot = child(app, root, CUI_BRIDGE_PLOT, "Request count by minute", NULL),
                      .readout = child(app, root, CUI_BRIDGE_LABEL, "range", "")};
    require(cui_bridge_set_visual_size(app, view.plot, 420, 220));
    const cui_bridge_plot_point samples[] = {
        {4, 80},   {8, 120},  {14, 100}, {21, 230}, {27, 180},
        {35, 240}, {41, 140}, {47, 290}, {55, 260}, {58, 320},
    };
    require(
        cui_bridge_plot_set_points(app, view.plot, samples, sizeof samples / sizeof samples[0]));
    const cui_bridge_plot_viewport_v1 viewport = {
        .struct_size = sizeof viewport,
        .schema_version = 1,
        .x = {CUI_PLOT_LINEAR, 0, 60, false},
        .y = {CUI_PLOT_LINEAR, 0, 400, true},
        .navigation =
            {.enabled = true, .pan_x = true, .pan_y = true, .zoom_x = true, .zoom_y = true},
    };
    require(cui_bridge_plot_configure_viewport_v1(app, view.plot, &viewport));
    cui_bridge_node controls = child(app, root, CUI_BRIDGE_ROW, "controls", NULL);
    require(cui_bridge_set_gap(app, controls, 8));
    view.pan = child(app, controls, CUI_BRIDGE_BUTTON, "back", "Earlier");
    view.zoom = child(app, controls, CUI_BRIDGE_BUTTON, "zoom", "Zoom in");
    view.reset = child(app, controls, CUI_BRIDGE_BUTTON, "reset", "Reset view");
    require(update(&view));
    if (font) {
        status = cui_bridge_run(app, update, &view);
    } else {
        require(cui_bridge_step(app, .016f));
        click(&view, view.pan);
        cui_bridge_plot_scales_v1 scales;
        require(cui_bridge_plot_get_scales_v1(app, view.plot, &scales));
        bool passed = scales.x.domain_min < 0 && scales.x.domain_max < 60;
        click(&view, view.zoom);
        require(cui_bridge_plot_get_scales_v1(app, view.plot, &scales));
        const double span = scales.x.domain_max - scales.x.domain_min;
        passed = passed && span > 29.99 && span < 30.01;
        click(&view, view.reset);
        require(cui_bridge_plot_get_scales_v1(app, view.plot, &scales));
        passed = passed && scales.x.domain_min == 0 && scales.x.domain_max == 60;
        status = passed ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
