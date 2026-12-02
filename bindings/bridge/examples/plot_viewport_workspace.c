/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge_plot.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node plot, pan, zoom, reset, readout, detail, forecast;
    unsigned tooltip_count;
    bool categorical, series;
    cui_bridge_plot_bar_mode_v1 bar_mode;
} workspace;

static const char *const periods[] = {"Warm-up", "Morning peak", "Midday", "Afternoon", "Handoff"};

static const char *period_name(double index) {
    if (index >= 0 && index < sizeof periods / sizeof periods[0])
        return periods[(size_t)index];
    return "Unknown period";
}

static bool build_request_tooltip(const cui_bridge_plot_tooltip_info_v1 *hit,
                                  cui_chart_tooltip_builder *builder, void *user) {
    workspace *view = user;
    ++view->tooltip_count;
    char minute[32], requests[32];
    const char *time = minute;
    if (view->categorical)
        time = period_name(hit->point.x);
    else
        snprintf(minute, sizeof minute, "+%.0f min", hit->point.x);
    snprintf(requests, sizeof requests, "%.0f", hit->point.y);
    const cui_chart_tooltip_row time_row = {
        .label = view->categorical ? (cui_str){"Period", 6} : (cui_str){"Since 09:00", 11},
        .value = {time, strlen(time)}};
    const cui_chart_tooltip_row count_row = {.label = {"Requests", 8},
                                             .value = {requests, strlen(requests)}};
    return cui_bridge_chart_tooltip_set_title_v1(builder, (cui_str){"Traffic sample", 14}) &&
           cui_bridge_chart_tooltip_add_row_v1(builder, &time_row) &&
           cui_bridge_chart_tooltip_add_row_v1(builder, &count_row);
}

static bool build_series_tooltip(const cui_bridge_plot_series_tooltip_info_v1 *hit,
                                 cui_chart_tooltip_builder *builder, void *user) {
    workspace *view = user;
    ++view->tooltip_count;
    char value[32];
    snprintf(value, sizeof value, "%.0f requests", hit->datum.point.y);
    const cui_chart_tooltip_row row = {.label = {"Requests", 8}, .value = {value, strlen(value)}};
    const cui_str title = {hit->series_label_utf8, strlen(hit->series_label_utf8)};
    return cui_bridge_chart_tooltip_set_title_v1(builder, title) &&
           cui_bridge_chart_tooltip_add_row_v1(builder, &row);
}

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

static void setup_series(workspace *view, const cui_bridge_plot_point *samples, uint32_t count) {
    cui_bridge_plot_series_point_v1 observed[10], forecast[10];
    if (count > sizeof observed / sizeof observed[0])
        exit(EXIT_FAILURE);
    for (uint32_t i = 0; i < count; ++i) {
        const uint16_t key = (uint16_t)(i + 1);
        observed[i] = (cui_bridge_plot_series_point_v1){.point = samples[i], .key = key};
        forecast[i] = (cui_bridge_plot_series_point_v1){.point = {samples[i].x, samples[i].y + 45},
                                                        .key = key};
    }
    const cui_bridge_plot_connected_v1 curve = {
        .struct_size = sizeof curve,
        .schema_version = 1,
        .curve = CUI_PLOT_CURVE_NATURAL,
        .show_dots = true,
    };
    const cui_bridge_plot_bars_v1 observed_bars = {
        .struct_size = sizeof observed_bars,
        .schema_version = 1,
        .thickness = view->categorical ? 0 : 20,
        .fill = {49, 112, 218, 255},
    };
    cui_bridge_plot_bars_v1 forecast_bars = observed_bars;
    forecast_bars.fill = (cui_color){207, 123, 32, 255};
    const bool use_bars = view->bar_mode != CUI_BRIDGE_PLOT_BARS_OVERLAY_V1;
    const cui_bridge_plot_series_v1 series[] = {
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 1,
         .label_utf8 = "Observed",
         .points = observed,
         .count = count,
         .bars = use_bars ? &observed_bars : NULL},
        {.struct_size = sizeof series[0],
         .schema_version = 1,
         .key = 2,
         .label_utf8 = "Forecast",
         .points = forecast,
         .count = count,
         .bars = use_bars ? &forecast_bars : NULL,
         .connected = use_bars ? NULL : &curve},
    };
    require(cui_bridge_plot_set_series_v1(view->app, view->plot, series,
                                          sizeof series / sizeof series[0]));
    if (use_bars) {
        const cui_bridge_plot_bar_layout_v1 layout = {.struct_size = sizeof layout,
                                                      .schema_version = 1,
                                                      .mode = view->bar_mode,
                                                      .gap_fraction = .2f};
        require(cui_bridge_plot_set_bar_layout_v1(view->app, view->plot, &layout));
    }
    const cui_bridge_plot_series_tooltip_v1 tip = {
        .struct_size = sizeof tip,
        .schema_version = 1,
        .build = build_series_tooltip,
        .user = view,
    };
    require(cui_bridge_plot_set_series_tooltip_v1(view->app, view->plot, &tip));
}

static cui_bridge_status update(void *user) {
    workspace *view = user;
    cui_bridge_collection_notification_v1 record;
    cui_bridge_status status;
    char event_text[128];
    uint32_t text_required, selection_required;
    const cui_plot_point center = {.5, .5};
    while ((status = cui_bridge_poll_collection_notification_v2(
                view->app, sizeof record,
                CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2 |
                    CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2,
                &record, event_text, sizeof event_text, &text_required, NULL, 0,
                &selection_required, NULL)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (view->series && event->kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            same(event->node, view->forecast)) {
            status = cui_bridge_plot_set_series_visible_v1(view->app, view->plot, 2,
                                                           event->legacy.checked);
            if (status != CUI_BRIDGE_OK)
                return status;
        }
        if (event->kind != CUI_BRIDGE_NOTIFY_ACTIVATE)
            continue;
        if (same(event->node, view->plot) &&
            (event->payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION ||
             event->payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_SERIES_ACTIVATION)) {
            double x, y;
            const char *prefix = "";
            if (event->payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_SERIES_ACTIVATION) {
                const cui_bridge_plot_series_activation_notice_v1 hit =
                    event->payload.plot_series_activation;
                x = hit.x;
                y = hit.y;
                prefix = hit.series_key == 1 ? "Observed · " : "Forecast · ";
            } else {
                const cui_bridge_plot_activation_notice_v1 point = event->payload.plot_activation;
                x = point.x;
                y = point.y;
            }
            char summary[96];
            if (view->categorical)
                snprintf(summary, sizeof summary, "%s%s  Requests %.0f", prefix, period_name(x), y);
            else
                snprintf(summary, sizeof summary, "%sMinute %.1f  Requests %.0f", prefix, x, y);
            status = cui_bridge_set_text(view->app, view->detail, summary);
        } else if (same(event->node, view->pan))
            status = cui_bridge_plot_transform_viewport_v1(view->app, view->plot, 40, 0, 1, center);
        else if (same(event->node, view->zoom))
            status = cui_bridge_plot_transform_viewport_v1(view->app, view->plot, 0, 0, 2, center);
        else if (same(event->node, view->reset))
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
    snprintf(readout, sizeof readout, "%s %.1f to %.1f   Requests %.0f to %.0f",
             view->categorical ? "Period slots" : "Minutes", scales.x.domain_min,
             scales.x.domain_max, scales.y.domain_min, scales.y.domain_max);
    status = cui_bridge_get_text(view->app, view->readout, current, sizeof current, &required);
    if (status != CUI_BRIDGE_OK || !strcmp(current, readout))
        return status;
    return cui_bridge_set_text(view->app, view->readout, readout);
}

static void click_at(workspace *view, float x, float y) {
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(update(view));
}

static void click(workspace *view, cui_bridge_node node) {
    cui_bridge_rect rect;
    require(cui_bridge_node_bounds(view->app, node, &rect));
    click_at(view, rect.x + rect.width / 2, rect.y + rect.height / 2);
}

int main(int argc, char **argv) {
    const char *font = NULL;
    enum { DOTS, BARS, LINE, AREA, SERIES, GROUPED, STACKED } mark = DOTS;
    bool categorical = false, natural = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--categories") && !categorical)
            categorical = true;
        else if (!strcmp(argv[i], "--bars") && mark == DOTS)
            mark = BARS;
        else if (!strcmp(argv[i], "--line") && mark == DOTS)
            mark = LINE;
        else if (!strcmp(argv[i], "--area") && mark == DOTS)
            mark = AREA;
        else if (!strcmp(argv[i], "--series") && mark == DOTS)
            mark = SERIES;
        else if (!strcmp(argv[i], "--grouped") && mark == DOTS)
            mark = GROUPED;
        else if (!strcmp(argv[i], "--stacked") && mark == DOTS)
            mark = STACKED;
        else if (!strcmp(argv[i], "--natural") && !natural)
            natural = true;
        else if (!strcmp(argv[i], "--native") && !font && i + 1 < argc)
            font = argv[++i];
        else {
            fprintf(stderr,
                    "Usage: %s [--categories] [--bars|--line|--area|--series|--grouped|--stacked] "
                    "[--natural] [--native FONT_PATH]\n",
                    argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (natural && mark != LINE && mark != AREA) {
        fputs("--natural requires --line or --area\n", stderr);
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
    (void)child(app, root, CUI_BRIDGE_LABEL, "title",
                categorical ? "Requests by period" : "Requests from 09:00 to 10:00");
    workspace view = {
        .app = app,
        .plot = child(app, root, CUI_BRIDGE_PLOT,
                      categorical ? "Request count by period" : "Request count by minute", NULL),
        .readout = child(app, root, CUI_BRIDGE_LABEL, "range", ""),
        .categorical = categorical,
        .series = mark == SERIES || mark == GROUPED || mark == STACKED,
        .bar_mode = mark == GROUPED   ? CUI_BRIDGE_PLOT_BARS_GROUPED_V1
                    : mark == STACKED ? CUI_BRIDGE_PLOT_BARS_STACKED_V1
                                      : CUI_BRIDGE_PLOT_BARS_OVERLAY_V1};
    require(cui_bridge_set_visual_size(app, view.plot, 420, 220));
    const cui_bridge_plot_point samples[] = {
        {4, 80},   {8, 120},  {14, 100}, {21, 230}, {27, 180},
        {35, 240}, {41, 140}, {47, 290}, {55, 260}, {58, 320},
    };
    const cui_bridge_plot_point by_period[] = {{0, 80}, {1, 120}, {2, 230}, {3, 180}, {4, 320}};
    const cui_bridge_plot_point *points = categorical ? by_period : samples;
    const uint32_t count =
        categorical ? sizeof by_period / sizeof by_period[0] : sizeof samples / sizeof samples[0];
    if (!view.series)
        require(cui_bridge_plot_set_points(app, view.plot, points, count));
    const float max_requests = mark == STACKED ? 800 : 400;
    const cui_bridge_plot_viewport_v1 viewport = {
        .struct_size = sizeof viewport,
        .schema_version = 1,
        .x = {CUI_PLOT_LINEAR, 0, 60, false},
        .y = {CUI_PLOT_LINEAR, 0, max_requests, true},
        .navigation =
            {.enabled = true, .pan_x = true, .pan_y = true, .zoom_x = true, .zoom_y = true},
    };
    require(cui_bridge_plot_configure_viewport_v1(app, view.plot, &viewport));
    const cui_bridge_plot_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .x_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1,
        .y_flags = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1 |
                   CUI_BRIDGE_PLOT_AXIS_GRID_V1,
    };
    require(cui_bridge_plot_configure_axes_v1(app, view.plot, &axes));
    const cui_bridge_plot_axis_tick_v1 times[] = {
        {0, "09:00"}, {15, "09:15"}, {30, "09:30"}, {45, "09:45"}, {60, "10:00"},
    };
    if (categorical) {
        const cui_bridge_plot_categories_v1 categories = {
            .struct_size = sizeof categories,
            .schema_version = 1,
            .kind = CUI_BRIDGE_PLOT_CATEGORY_BAND_V1,
            .count = sizeof periods / sizeof periods[0],
            .labels_utf8 = periods,
            .padding_inner = mark == BARS ? .24 : 0,
        };
        require(cui_bridge_plot_set_axis_categories_v1(app, view.plot, CUI_BRIDGE_PLOT_X_AXIS_V1,
                                                       &categories));
    } else
        require(cui_bridge_plot_set_axis_ticks_v1(app, view.plot, CUI_BRIDGE_PLOT_X_AXIS_V1, times,
                                                  sizeof times / sizeof times[0]));
    if (mark == BARS) {
        const cui_bridge_plot_bars_v1 bars = {.struct_size = sizeof bars,
                                              .schema_version = 1,
                                              .thickness = categorical ? 0 : 18,
                                              .corner_radius = 3};
        require(cui_bridge_plot_set_bars_v1(app, view.plot, &bars));
    } else if (mark == LINE || mark == AREA) {
        const cui_bridge_plot_connected_v1 connected = {
            .struct_size = sizeof connected,
            .schema_version = 1,
            .curve = natural ? CUI_PLOT_CURVE_NATURAL : CUI_PLOT_CURVE_LINEAR,
            .area = mark == AREA,
            .baseline = 0,
            .show_dots = true,
        };
        require(cui_bridge_plot_set_connected_v1(app, view.plot, &connected));
    }
    require(cui_bridge_plot_set_hover_radius_v1(app, view.plot, 9));
    const cui_bridge_plot_tooltip_v1 tooltip = {.struct_size = sizeof tooltip,
                                                .schema_version = 1,
                                                .build = build_request_tooltip,
                                                .user = &view};
    if (view.series)
        setup_series(&view, points, count);
    else
        require(cui_bridge_plot_set_tooltip_v1(app, view.plot, &tooltip));
    require(cui_bridge_plot_capture_activation_v1(app, view.plot, 9));
    require(cui_bridge_plot_set_point_navigation_v1(app, view.plot, 1));
    view.detail = child(app, root, CUI_BRIDGE_LABEL, "point-detail",
                        "Pick a point, or browse with Tab and arrow keys.");
    cui_bridge_node controls = child(app, root, CUI_BRIDGE_ROW, "controls", NULL);
    require(cui_bridge_set_gap(app, controls, 8));
    if (view.series) {
        view.forecast = child(app, controls, CUI_BRIDGE_CHECKBOX, "forecast", "Show forecast");
        require(cui_bridge_set_checked(app, view.forecast, 1));
    }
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
        const double first = categorical ? -.5 : 0, last = categorical ? 4.5 : 60;
        const double half_span = (last - first) / 2;
        bool passed = scales.x.domain_min < first && scales.x.domain_max < last;
        click(&view, view.zoom);
        require(cui_bridge_plot_get_scales_v1(app, view.plot, &scales));
        const double span = scales.x.domain_max - scales.x.domain_min;
        passed = passed && span > half_span - .01 && span < half_span + .01;
        click(&view, view.reset);
        require(cui_bridge_plot_get_scales_v1(app, view.plot, &scales));
        passed = passed && scales.x.domain_min == first && scales.x.domain_max == last;
        require(cui_bridge_step(app, .016f));
        cui_bridge_rect plot_bounds;
        require(cui_bridge_plot_get_viewport_bounds_v1(app, view.plot, &plot_bounds));
        double first_point = categorical ? by_period[0].x : samples[0].x;
        const float center_x =
            plot_bounds.x + plot_bounds.width * (float)((first_point - first) / (last - first));
        const float cluster_width = categorical ? plot_bounds.width / (float)(last - first) : 20;
        const float slot_shift = mark == GROUPED ? cluster_width / 4 : 0;
        const float point_x = center_x - slot_shift;
        const float picked_requests = mark == BARS || mark == GROUPED || mark == STACKED ? 40 : 80;
        const float point_y =
            plot_bounds.y + plot_bounds.height * (1 - picked_requests / max_requests);
        unsigned tooltip_count = view.tooltip_count;
        require(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, point_x, point_y));
        require(cui_bridge_step(app, .016f));
        passed = passed && view.tooltip_count == tooltip_count + 1;
        click_at(&view, point_x, point_y);
        char detail[96];
        uint32_t required;
        require(cui_bridge_get_text(app, view.detail, detail, sizeof detail, &required));
        char expected[96];
        snprintf(expected, sizeof expected, "%s%s", view.series ? "Observed · " : "",
                 categorical ? "Warm-up  Requests 80" : "Minute 4.0  Requests 80");
        passed = passed && !strcmp(detail, expected);
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(update(&view));
        require(cui_bridge_get_text(app, view.detail, detail, sizeof detail, &required));
        snprintf(expected, sizeof expected, "%s%s", view.series ? "Observed · " : "",
                 categorical ? "Morning peak  Requests 120" : "Minute 8.0  Requests 120");
        passed = passed && !strcmp(detail, expected);
        if (view.series) {
            click(&view, view.forecast);
            require(cui_bridge_step(app, .016f));
            const float forecast_requests = mark == STACKED   ? 142.5f
                                            : mark == GROUPED ? 102.5f
                                                              : 125;
            const float forecast_y =
                plot_bounds.y + plot_bounds.height * (1 - forecast_requests / max_requests);
            click_at(&view, center_x + slot_shift, forecast_y);
            require(cui_bridge_get_text(app, view.detail, detail, sizeof detail, &required));
            passed = passed && !strcmp(detail, expected);
            click(&view, view.forecast);
            require(cui_bridge_step(app, .016f));
            click_at(&view, center_x + slot_shift, forecast_y);
            require(cui_bridge_get_text(app, view.detail, detail, sizeof detail, &required));
            passed = passed && !strcmp(detail, categorical ? "Forecast · Warm-up  Requests 125"
                                                           : "Forecast · Minute 4.0  Requests 125");
        }
        status = passed ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
