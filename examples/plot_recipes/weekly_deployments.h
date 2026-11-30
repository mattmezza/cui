/* SPDX-License-Identifier: MIT */
#ifndef WEEKLY_DEPLOYMENTS_EXAMPLE_H
#define WEEKLY_DEPLOYMENTS_EXAMPLE_H

#include "cui/cui_plot_view.h"
#include <math.h>
#include <stdio.h>

enum { weekly_deployment_days = 5 };
typedef struct {
    cui_color color;
    char values[weekly_deployment_days][16];
} weekly_deployment_label_data;

static inline size_t weekly_deployment_value(void *user, const cui_plot_bar_label_context *bar,
                                             cui_plot_label *labels, size_t capacity) {
    if (capacity) {
        const weekly_deployment_label_data *data = user;
        labels[0] = (cui_plot_label){.text = cui_string(data->values[bar->index]),
                                     .origin = bar->geometry.label_origin,
                                     .color = data->color,
                                     .align = CUI_ALIGN_CENTER};
    }
    return 1;
}

static inline void weekly_deployment_legend_item(cui_context *ui, const cui_theme *theme,
                                                 cui_color fill, cui_str label) {
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 6});
    cui_begin_box(ui, 0, (cui_box){.width = 10, .height = 10, .radius = 3, .background = fill});
    cui_end_box(ui);
    cui_text(ui, label, 12, theme->text);
    cui_end_box(ui);
}

/* Call inside a CUI frame with a stable id and the current content width.
 * Pass true to show the series separately in a stack, or false for daily totals. */
static inline cui_plot_result plot_weekly_deployments(cui_context *ui, cui_id id,
                                                      const cui_theme *theme, float width,
                                                      bool stacked) {
    if (!ui || !id || !theme || !isfinite(width) || width < 80 || width > 16384)
        return CUI_PLOT_INVALID;

    enum { days = weekly_deployment_days, height = 180, baseline = 148, y_axis = 30 };
    const cui_str weekdays[days] = {{"Mon", 3}, {"Tue", 3}, {"Wed", 3}, {"Thu", 3}, {"Fri", 3}};
    const unsigned staging[days] = {8, 11, 5, 9, 12};
    const unsigned production[days] = {4, 7, 3, 6, 8};
    cui_plot_value values[2 * days];
    for (size_t i = 0; i < days; ++i) {
        values[i] = (cui_plot_value){staging[i], true};
        values[days + i] = (cui_plot_value){production[i], true};
    }
    cui_plot_stack_point cells[2 * days];
    size_t count;
    cui_plot_result status = cui_plot_stack(values, 2, days, cells, 2 * days, &count);
    if (status != CUI_PLOT_OK)
        return status;

    const uint64_t keys[days] = {1, 2, 3, 4, 5};
    uint64_t domain[days];
    cui_plot_band_scale x_scale;
    status = cui_plot_band_init(&x_scale, domain, days, keys, days,
                                (cui_plot_band_options){.range_start = y_axis + 6,
                                                        .range_end = width - 10,
                                                        .padding_inner = .28,
                                                        .padding_outer = .15,
                                                        .max_band_width = 50,
                                                        .has_max_band_width = true},
                                &count);
    if (status != CUI_PLOT_OK)
        return status;

    cui_plot_axis_text x_labels[days];
    status = cui_plot_band_axis_labels(&x_scale, weekdays, days, x_labels, days, &count);
    if (status != CUI_PLOT_OK)
        return status;
    cui_plot_band_geometry bands;
    status = cui_plot_band_layout(&x_scale, &bands);
    if (status != CUI_PLOT_OK)
        return status;

    double maximum = 5;
    cui_plot_stack_point totals[days];
    weekly_deployment_label_data labels = {.color = theme->text};
    for (size_t i = 0; i < days; ++i) {
        totals[i] = (cui_plot_stack_point){0, cells[days + i].y1};
        maximum = fmax(maximum, totals[i].y1);
        snprintf(labels.values[i], sizeof labels.values[i], "%.0f", totals[i].y1);
    }
    cui_plot_scale y_scale = {CUI_PLOT_LINEAR, 0, ceil(maximum / 5) * 5, baseline, 14, false};
    cui_plot_bar_sample lower[days], upper[days];
    if (stacked) {
        status =
            cui_plot_project_stack_series(&x_scale, &y_scale, cells, days, lower, days, &count);
        if (status != CUI_PLOT_OK)
            return status;
    }
    status = cui_plot_project_stack_series(&x_scale, &y_scale, stacked ? cells + days : totals,
                                           days, upper, days, &count);
    if (status != CUI_PLOT_OK)
        return status;

    cui_plot_numeric_tick y_ticks[8];
    size_t y_count;
    status = cui_plot_axis_ticks(&y_scale, 5, y_ticks, 8, &y_count);
    if (status != CUI_PLOT_OK)
        return status;
    cui_plot_axis_text y_labels[8];
    for (size_t i = 0; i < y_count; ++i) {
        y_labels[i] = y_ticks[i].label;
        y_labels[i].align = CUI_ALIGN_END;
    }

    cui_plot_axis_options axis = cui_plot_axis_defaults(width, height);
    axis.has_x = axis.has_y = true;
    axis.y_line = true;
    axis.x = baseline;
    axis.y = y_axis;
    axis.y_side = CUI_PLOT_AXIS_START;
    axis.x_labels = x_labels;
    axis.x_count = days;
    axis.y_labels = y_labels;
    axis.y_count = y_count;

    char description[256];
    if (stacked)
        snprintf(description, sizeof description,
                 "Staging then Production. Mon %u and %u. Tue %u and %u. Wed %u and %u. "
                 "Thu %u and %u. Fri %u and %u.",
                 staging[0], production[0], staging[1], production[1], staging[2], production[2],
                 staging[3], production[3], staging[4], production[4]);
    else
        snprintf(description, sizeof description, "Mon %s, Tue %s, Wed %s, Thu %s, Fri %s.",
                 labels.values[0], labels.values[1], labels.values[2], labels.values[3],
                 labels.values[4]);

    cui_begin_box(ui, 0, (cui_box){.width = width, .fixed_width = true, .gap = 8});
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = height,
                            .fixed_width = true,
                            .fixed_height = true,
                            .background = theme->surface});
    cui_str name = cui_string(stacked ? "Deployments by environment" : "Deployments by weekday");
    cui_interact(ui, id, CUI_ROLE_IMAGE, name, false, false, 0);
    cui_set_semantic_details(
        ui, id, (cui_semantic_details){.description = cui_string(description), .no_focus = true});

    cui_color staging_fill = theme->chart_1;
    cui_color production_fill = theme->chart_2;
    if (!staging_fill.a || !production_fill.a ||
        (staging_fill.r == production_fill.r && staging_fill.g == production_fill.g &&
         staging_fill.b == production_fill.b)) {
        staging_fill =
            theme->dark ? (cui_color){104, 167, 240, 255} : (cui_color){36, 100, 184, 255};
        production_fill =
            theme->dark ? (cui_color){66, 204, 174, 255} : (cui_color){7, 122, 105, 255};
    }

    cui_plot_bar_options bar = cui_plot_bar_defaults();
    bar.band_width = bands.band_width;
    if (stacked) {
        bar.use_theme_fill = false;
        bar.fill = staging_fill;
        status = cui_plot_bars(ui, cui_id_from(ui, "weekly-staging-bars"), theme,
                               (cui_size){width, height}, lower, days, &bar);
        bar.fill = production_fill;
    }
    if (status == CUI_PLOT_OK) {
        bar.corners = (cui_corner_radii){.top_left = 4, .top_right = 4};
        cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){0, 0, width, height});
        status = cui_plot_bars_with_labels(
            ui, cui_id_from(ui, "weekly-deployment-bars"), theme, (cui_size){width, height}, upper,
            days, &bar, (cui_plot_bar_label_handler){weekly_deployment_value, &labels});
        cui_end_box(ui);
    }
    if (status == CUI_PLOT_OK) {
        /* Share an origin with the marks while keeping the labels and axes above them. */
        cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){0, 0, width, height});
        status = cui_plot_axis(ui, cui_id_from(ui, "weekly-deployment-axes"), theme, &axis);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (stacked && status == CUI_PLOT_OK) {
        cui_begin_box(ui, 0, (cui_box){.row = width >= 220, .gap = 12});
        weekly_deployment_legend_item(ui, theme, staging_fill, cui_string("Staging"));
        weekly_deployment_legend_item(ui, theme, production_fill, cui_string("Production"));
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return status;
}

#endif
