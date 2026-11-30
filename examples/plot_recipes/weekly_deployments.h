/* SPDX-License-Identifier: MIT */
#ifndef WEEKLY_DEPLOYMENTS_EXAMPLE_H
#define WEEKLY_DEPLOYMENTS_EXAMPLE_H

#include "cui/cui_plot_view.h"
#include <math.h>
#include <stdio.h>

typedef struct {
    cui_color color;
    char values[5][16];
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

/* Call inside a CUI frame with a stable id and the current content width. */
static inline cui_plot_result plot_weekly_deployments(cui_context *ui, cui_id id,
                                                      const cui_theme *theme, float width) {
    if (!ui || !id || !theme || !isfinite(width) || width < 80 || width > 16384)
        return CUI_PLOT_INVALID;

    enum { days = 5, height = 180, baseline = 148, y_axis = 30 };
    const cui_str weekdays[days] = {{"Mon", 3}, {"Tue", 3}, {"Wed", 3}, {"Thu", 3}, {"Fri", 3}};
    const unsigned deployments[days] = {12, 18, 8, 15, 20};
    const uint64_t keys[days] = {1, 2, 3, 4, 5};
    uint64_t domain[days];
    cui_plot_band_scale x_scale;
    size_t count;
    cui_plot_result status = cui_plot_band_init(&x_scale, domain, days, keys, days,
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

    cui_plot_scale y_scale = {CUI_PLOT_LINEAR, 0, 20, baseline, 14, false};
    cui_plot_bar_sample marks[days];
    weekly_deployment_label_data labels = {.color = theme->text};
    for (size_t i = 0; i < days; ++i) {
        double left, top;
        status = cui_plot_band_at(&x_scale, i, &left);
        if (status != CUI_PLOT_OK)
            return status;
        status = cui_plot_map(&y_scale, deployments[i], &top);
        if (status != CUI_PLOT_OK)
            return status;
        marks[i] = (cui_plot_bar_sample){.cross = left,
                                         .baseline = baseline,
                                         .value = top,
                                         .has_cross = true,
                                         .has_value = true};
        snprintf(labels.values[i], sizeof labels.values[i], "%u", deployments[i]);
    }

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

    cui_plot_bar_options bar = cui_plot_bar_defaults();
    bar.band_width = bands.band_width;
    bar.corners = (cui_corner_radii){.top_left = 4, .top_right = 4};

    char description[128];
    snprintf(description, sizeof description, "Mon %u, Tue %u, Wed %u, Thu %u, Fri %u.",
             deployments[0], deployments[1], deployments[2], deployments[3], deployments[4]);
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = height,
                            .fixed_width = true,
                            .fixed_height = true,
                            .background = theme->surface});
    cui_interact(ui, id, CUI_ROLE_IMAGE, cui_string("Deployments by weekday"), false, false, 0);
    cui_set_semantic_details(
        ui, id, (cui_semantic_details){.description = cui_string(description), .no_focus = true});

    status = cui_plot_bars_with_labels(
        ui, cui_id_from(ui, "weekly-deployment-bars"), theme, (cui_size){width, height}, marks,
        days, &bar, (cui_plot_bar_label_handler){weekly_deployment_value, &labels});
    if (status == CUI_PLOT_OK) {
        /* Share an origin with the marks while keeping the labels and axes above them. */
        cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){0, 0, width, height});
        status = cui_plot_axis(ui, cui_id_from(ui, "weekly-deployment-axes"), theme, &axis);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return status;
}

#endif
