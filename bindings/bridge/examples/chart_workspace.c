/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge_chart.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node details, sales, legend[2];
    uint32_t hidden_series;
    unsigned tooltip_paints;
    size_t tooltip_values;
} dashboard;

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

static bool build_sales_tooltip(const cui_chart_tooltip_info *info,
                                cui_chart_tooltip_builder *builder, void *user) {
    dashboard *view = user;
    ++view->tooltip_paints;
    view->tooltip_values = info->value_count;
    char sales[32], variance[32];
    int sales_size = snprintf(sales, sizeof sales, "%.0f", info->values[0]);
    if (sales_size < 0 || sales_size >= (int)sizeof sales)
        return false;
    const cui_chart_tooltip_row actual = {.has_swatch = true,
                                          .swatch = info->series_colors[0],
                                          .label = info->series_labels[0],
                                          .value = {sales, (size_t)sales_size}};
    if (!cui_bridge_chart_tooltip_set_title_v1(builder, info->fallback_title) ||
        !cui_bridge_chart_tooltip_add_row_v1(builder, &actual))
        return false;
    if (info->value_count < 2)
        return true;
    int variance_size =
        snprintf(variance, sizeof variance, "%+.0f", info->values[0] - info->values[1]);
    if (variance_size < 0 || variance_size >= (int)sizeof variance)
        return false;
    const cui_chart_tooltip_row from_target = {.label = {"From target", 11},
                                               .value = {variance, (size_t)variance_size}};
    return cui_bridge_chart_tooltip_add_row_v1(builder, &from_target);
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

static cui_bridge_status update_legend(dashboard *view) {
    const cui_bridge_chart_series_visibility_v1 visibility = {
        .struct_size = sizeof visibility,
        .schema_version = 1,
        .hidden_series = view->hidden_series,
        .hide_text_legend = true,
    };
    return cui_bridge_chart_set_series_visibility_v1(view->app, view->sales, &visibility);
}

static cui_bridge_status show_datum(void *user) {
    dashboard *view = user;
    cui_bridge_collection_notification_v1 event;
    char label[129];
    uint32_t text_required, selection_required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                view->app, sizeof event,
                CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2 |
                    CUI_BRIDGE_COLLECTION_CHART_SERIES_ACTIVATION_V2,
                &event, label, sizeof label, &text_required, NULL, 0, &selection_required, NULL)) ==
           CUI_BRIDGE_OK) {
        if (event.notification.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN) {
            for (size_t i = 0; i < sizeof view->legend / sizeof view->legend[0]; ++i) {
                cui_bridge_node origin = event.notification.node;
                if (origin.slot == view->legend[i].slot &&
                    origin.generation == view->legend[i].generation) {
                    const uint32_t bit = 1u << i;
                    if (event.notification.payload.boolean_value)
                        view->hidden_series &= ~bit;
                    else
                        view->hidden_series |= bit;
                    status = update_legend(view);
                    if (status != CUI_BRIDGE_OK)
                        return status;
                    break;
                }
            }
        }
        char summary[192];
        if (event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CHART_SERIES_ACTIVATION) {
            const cui_bridge_chart_series_activation_notice_v1 pick =
                event.notification.payload.chart_series_activation;
            snprintf(summary, sizeof summary, "%s / %s: %.0f", label,
                     pick.series_index == 0 ? "Sales" : "Target", pick.value);
        } else if (event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION) {
            snprintf(summary, sizeof summary, "%s: %.0f", label,
                     event.notification.payload.chart_activation.value);
        } else {
            continue;
        }
        status = cui_bridge_set_text(view->app, view->details, summary);
        if (status != CUI_BRIDGE_OK)
            return status;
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
    dashboard view = {.app = app,
                      .details =
                          child(app, root, CUI_BRIDGE_LABEL, "details",
                                "Click a datum, or Tab to a chart and use the arrows and Enter.")};
    (void)child(app, root, CUI_BRIDGE_LABEL, "sales-label", "Weekly sales");
    cui_bridge_node sales = child(app, root, CUI_BRIDGE_CHART, "sales", NULL);
    view.sales = sales;
    require(cui_bridge_set_visual_size(app, sales, -1, 170));
    set_sales(app, sales);
    cui_bridge_node legend = child(app, root, CUI_BRIDGE_ROW, "series-legend", NULL);
    require(cui_bridge_set_gap(app, legend, 12));
    view.legend[0] = child(app, legend, CUI_BRIDGE_CHECKBOX, "show-sales", "Sales");
    view.legend[1] = child(app, legend, CUI_BRIDGE_CHECKBOX, "show-target", "Target");
    require(cui_bridge_set_checked(app, view.legend[0], 1));
    require(cui_bridge_set_checked(app, view.legend[1], 1));
    require(update_legend(&view));
    const cui_bridge_chart_axes_v1 sales_axes = {
        .struct_size = sizeof sales_axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 | CUI_BRIDGE_CHART_AXES_SOLID_GRID_V1 |
                 CUI_BRIDGE_CHART_AXES_EXPLICIT_CATEGORY_COUNT_V1 |
                 CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1,
        .category_count = 3,
        .value_tick_count = 12,
    };
    require(cui_bridge_chart_set_axes_v1(app, sales, &sales_axes));
    const cui_bridge_chart_tooltip_v1 sales_tooltip = {
        .struct_size = sizeof sales_tooltip,
        .schema_version = 1,
        .build = build_sales_tooltip,
        .user = &view,
    };
    require(cui_bridge_chart_set_tooltip_v1(app, sales, &sales_tooltip));
    require(cui_bridge_chart_capture_activation_v1(app, sales, 1));
    require(cui_bridge_chart_set_datum_navigation_v1(app, sales, 1));
    (void)child(app, root, CUI_BRIDGE_LABEL, "pipeline-label", "Delivery pipeline");
    cui_bridge_node pipeline_pane = child(app, root, CUI_BRIDGE_COLUMN, "pipeline-pane", NULL);
    require(cui_bridge_set_visual_size(app, pipeline_pane, -1, 0));
    const cui_bridge_text_defaults_v2 pipeline_type = {
        .struct_size = sizeof pipeline_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 13,
        .line_height = 19,
    };
    require(cui_bridge_set_text_defaults_v2(app, pipeline_pane, &pipeline_type));
    cui_bridge_node pipeline = child(app, pipeline_pane, CUI_BRIDGE_CHART, "pipeline", NULL);
    require(cui_bridge_set_visual_size(app, pipeline, -1, 170));
    set_pipeline(app, pipeline);
    require(cui_bridge_chart_capture_activation_v1(app, pipeline, 1));
    require(cui_bridge_chart_set_datum_navigation_v1(app, pipeline, 1));

    if (font) {
        require(cui_bridge_chart_set_series_activation_v1(app, sales, 1));
        status = cui_bridge_run(app, show_datum, &view);
    } else {
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect sales_bounds, pipeline_bounds;
        require(cui_bridge_node_bounds(app, sales, &sales_bounds));
        require(cui_bridge_node_bounds(app, pipeline, &pipeline_bounds));
        if (sales_bounds.width != options.width - 32 ||
            pipeline_bounds.width != sales_bounds.width ||
            pipeline_bounds.y < sales_bounds.y + sales_bounds.height)
            status = CUI_BRIDGE_INVALID_STATE;
        const float x = sales_bounds.x + sales_bounds.width / 2, y = sales_bounds.y + 48;
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
        require(cui_bridge_step(app, .016f));
        require(show_datum(&view));
        char label[192];
        uint32_t required;
        require(cui_bridge_get_text(app, view.details, label, sizeof label, &required));
        if (view.tooltip_paints == 0 || strcmp(label, "Wed: 52"))
            status = CUI_BRIDGE_INVALID_STATE;
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(show_datum(&view));
        require(cui_bridge_get_text(app, view.details, label, sizeof label, &required));
        if (strcmp(label, "Tue: 57"))
            status = CUI_BRIDGE_INVALID_STATE;
        require(cui_bridge_chart_set_series_activation_v1(app, sales, 1));
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(show_datum(&view));
        require(cui_bridge_get_text(app, view.details, label, sizeof label, &required));
        if (strcmp(label, "Tue / Target: 52"))
            status = CUI_BRIDGE_INVALID_STATE;
        cui_bridge_rect legend_bounds;
        require(cui_bridge_node_bounds(app, view.legend[0], &legend_bounds));
        const float checkbox_x = legend_bounds.x + legend_bounds.width / 2;
        const float checkbox_y = legend_bounds.y + legend_bounds.height / 2;
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, checkbox_x, checkbox_y));
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, checkbox_x, checkbox_y));
        require(cui_bridge_step(app, .016f));
        require(show_datum(&view));
        if (view.hidden_series != 1)
            status = CUI_BRIDGE_INVALID_STATE;
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y));
        require(cui_bridge_step(app, .016f));
        if (view.tooltip_values != 1)
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
