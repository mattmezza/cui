/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(cui_bridge_status status) {
    if (status == CUI_BRIDGE_OK)
        return;
    fprintf(stderr, "%s\n", cui_bridge_status_message(status));
    exit(EXIT_FAILURE);
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *label) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        require(cui_bridge_set_text(app, node, label));
    return node;
}

static void set_sales(cui_bridge_app *app, cui_bridge_node chart) {
    const cui_bridge_chart_datum_v1 sales[] = {{.label_utf8 = "Mon", .value = 46},
                                               {.label_utf8 = "Tue", .value = 57},
                                               {.label_utf8 = "Wed", .value = 52},
                                               {.label_utf8 = "Thu", .value = 79},
                                               {.label_utf8 = "Fri", .value = 86}};
    const double target[] = {48, 52, 58, 64, 72};
    const cui_bridge_chart_series_v1 benchmark = {
        .name_utf8 = "Target",
        .values = target,
        .count = sizeof target / sizeof target[0],
        .color_rgba = 0x329f8aff,
        .fill_rgba = 0x329f8a36,
    };
    const cui_bridge_chart_model_v1 model = {
        .struct_size = sizeof model,
        .schema_version = 1,
        .kind = CUI_BRIDGE_CHART_AREA_V1,
        .datum_count = sizeof sales / sizeof sales[0],
        .extra_series_count = 1,
        .primary_name_utf8 = "Sales",
        .primary_rgba = 0x6958ddff,
        .data = sales,
        .extra_series = &benchmark,
    };
    require(cui_bridge_chart_set_model_v1(app, chart, &model));
    /* The Chart owns copies, so these local arrays can go out of scope. */
}

static void set_pipeline(cui_bridge_app *app, cui_bridge_node chart) {
    const cui_bridge_chart_datum_v1 stages[] = {{.label_utf8 = "Intake", .value = 120},
                                                {.label_utf8 = "Review", .value = 120},
                                                {.label_utf8 = "Shipped", .value = 92},
                                                {.label_utf8 = "Backlog", .value = 28}};
    const cui_bridge_chart_link_v1 links[] = {{0, 1, 120, 0}, {1, 2, 92, 0}, {1, 3, 28, 0}};
    const cui_bridge_chart_model_v1 model = {
        .struct_size = sizeof model,
        .schema_version = 1,
        .kind = CUI_BRIDGE_CHART_SANKEY_V1,
        .datum_count = sizeof stages / sizeof stages[0],
        .link_count = sizeof links / sizeof links[0],
        .primary_name_utf8 = "Delivery pipeline",
        .data = stages,
        .links = links,
    };
    require(cui_bridge_chart_set_model_v1(app, chart, &model));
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
                                        .title_utf8 = "Operations dashboard",
                                        .font_path_utf8 = font,
                                        .width = 500,
                                        .height = 500};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    require(cui_bridge_set_gap(app, root, 12));
    cui_bridge_node title = child(app, root, CUI_BRIDGE_COLUMN, "heading", NULL);
    require(cui_bridge_set_text_defaults_v1(app, title, 24, 0, 0));
    (void)child(app, title, CUI_BRIDGE_LABEL, "title", "Operations dashboard");
    (void)child(app, root, CUI_BRIDGE_LABEL, "sales-label", "Weekly sales");
    cui_bridge_node sales = child(app, root, CUI_BRIDGE_CHART, "sales", NULL);
    require(cui_bridge_set_visual_size(app, sales, 420, 170));
    set_sales(app, sales);
    (void)child(app, root, CUI_BRIDGE_LABEL, "pipeline-label", "Delivery pipeline");
    cui_bridge_node pipeline = child(app, root, CUI_BRIDGE_CHART, "pipeline", NULL);
    require(cui_bridge_set_visual_size(app, pipeline, 420, 170));
    set_pipeline(app, pipeline);

    if (font) {
        status = cui_bridge_run(app, NULL, NULL);
    } else {
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect sales_bounds, pipeline_bounds;
        require(cui_bridge_node_bounds(app, sales, &sales_bounds));
        require(cui_bridge_node_bounds(app, pipeline, &pipeline_bounds));
        if (sales_bounds.width != 420 || pipeline_bounds.width != 420 ||
            pipeline_bounds.y < sales_bounds.y + sales_bounds.height)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
