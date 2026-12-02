/* SPDX-License-Identifier: MIT */
#include "cui/cui_text_overflow.h"
#include "cui_chart_focus_internal.h"
#include "cui_text_defaults_internal.h"
#include "cui_text_overflow_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double chart_appear_duration(const cui_chart_options *o) {
    return o->appear_duration > 0 ? o->appear_duration
           : o->custom_motion     ? o->motion.appear.duration
                                  : 1;
}
static bool chart_motion_valid(const cui_chart_options *o) {
    return !o->custom_motion || cui_plot_motion_valid(&o->motion);
}
static bool chart_motion_transition_equal(cui_plot_motion_transition a,
                                          cui_plot_motion_transition b) {
    return a.duration == b.duration && a.delay == b.delay && a.easing == b.easing &&
           a.bezier.x1 == b.bezier.x1 && a.bezier.y1 == b.bezier.y1 && a.bezier.x2 == b.bezier.x2 &&
           a.bezier.y2 == b.bezier.y2;
}
static bool chart_motion_equal(cui_plot_motion_policy a, cui_plot_motion_policy b) {
    return chart_motion_transition_equal(a.enter, b.enter) &&
           chart_motion_transition_equal(a.exit, b.exit) &&
           chart_motion_transition_equal(a.appear, b.appear) &&
           a.pointer.response == b.pointer.response && a.pointer.damping == b.pointer.damping &&
           a.pointer.epsilon == b.pointer.epsilon && a.pointer.travel == b.pointer.travel;
}
static void chart_motion_reset(cui_chart_state *s) {
    s->motion_tooltip = (cui_plot_transition_clock){0};
    memset(s->motion_line, 0, sizeof s->motion_line);
    s->motion_mark = (cui_plot_spring_clock){0};
    memset(s->motion_pie, 0, sizeof s->motion_pie);
}
static cui_str cui_chart_number(char *buffer, size_t capacity, double value,
                                cui_chart_format_fn formatter, void *user) {
    size_t length;
    if (formatter)
        length = formatter(value, buffer, capacity, user);
    else {
        length = 0;
        for (int precision = 0; precision <= DBL_DECIMAL_DIG; precision++) {
            int written = snprintf(buffer, capacity, "%.*f", precision, value);
            if (written <= 0 || (size_t)written >= capacity)
                break;
            char *end = NULL;
            if (strtod(buffer, &end) == value && end && !*end) {
                length = (size_t)written;
                break;
            }
        }
        if (!length) {
            int written = snprintf(buffer, capacity, "%.*g", DBL_DECIMAL_DIG, value);
            length = written > 0 ? (size_t)written : 0;
        }
    }
    if (length >= capacity)
        length = capacity ? capacity - 1 : 0;
    return (cui_str){buffer, length};
}
static cui_str cui_chart_tick_number(char *buffer, size_t capacity, double value,
                                     cui_chart_format_fn formatter, void *user) {
    if (formatter)
        return cui_chart_number(buffer, capacity, value, formatter, user);
    int written =
        snprintf(buffer, capacity, fabs(value - round(value)) < .001 ? "%.0f" : "%.1f", value);
    size_t length = written > 0 ? (size_t)written : 0;
    if (length >= capacity)
        length = capacity ? capacity - 1 : 0;
    return (cui_str){buffer, length};
}
static void cui_chart_hover_spring(float *position, float *velocity, float target, float dt,
                                   float response) {
    float omega = 6.28318530718f / response;
    float displacement = *position - target;
    float movement = *velocity + omega * displacement;
    float decay = expf(-omega * dt);
    *position = target + (displacement + movement * dt) * decay;
    *velocity = (*velocity - omega * movement * dt) * decay;
    if (fabsf(*position - target) < .1f && fabsf(*velocity) < .1f) {
        *position = target;
        *velocity = 0;
    }
}
static float cui_chart_hover_ease(float progress, bool entering) {
    progress = fmaxf(0, fminf(1, progress));
    if (progress == 0 || progress == 1)
        return progress;
    float x1 = entering ? .16f : .4f, y1 = entering ? 1.f : 0.f;
    float x2 = entering ? .3f : 1.f, y2 = 1.f;
    float lo = 0, hi = 1;
    for (unsigned i = 0; i < 20; i++) {
        float t = (lo + hi) / 2, inv = 1 - t;
        float x = 3 * inv * inv * t * x1 + 3 * inv * t * t * x2 + t * t * t;
        if (x < progress)
            lo = t;
        else
            hi = t;
    }
    float t = (lo + hi) / 2, inv = 1 - t;
    return 3 * inv * inv * t * y1 + 3 * inv * t * t * y2 + t * t * t;
}
static void cui_chart_hover_dot(cui_context *ui, cui_id id, float x, float y, cui_color fill,
                                cui_color background, float progress) {
    float halo_size = 20 * progress;
    cui_color halo = fill;
    halo.a = (unsigned char)lroundf(halo.a * .2f * progress);
    if (halo_size > 0 && halo.a) {
        cui_begin_absolute_box(
            ui, id ^ UINT64_C(0x6b9a27a71d001011),
            (cui_box){.width = halo_size,
                      .height = halo_size,
                      .radius = halo_size / 2,
                      .fixed_width = true,
                      .fixed_height = true,
                      .background = halo},
            (cui_rect){x - halo_size / 2, y - halo_size / 2, halo_size, halo_size});
        cui_end_box(ui);
    }
    fill.a = (unsigned char)lroundf(fill.a * progress);
    background.a = (unsigned char)lroundf(background.a * progress);
    cui_begin_absolute_box(ui, id ^ UINT64_C(0x36b0f2a18e001011),
                           (cui_box){.width = 8,
                                     .height = 8,
                                     .radius = 4,
                                     .fixed_width = true,
                                     .fixed_height = true,
                                     .background = fill,
                                     .border = background,
                                     .border_width = 1},
                           (cui_rect){x - 4, y - 4, 8, 8});
    cui_end_box(ui);
}
static void cui_chart_horizontal_bar_extent(const cui_chart_options *o, float *left, float *right) {
    float category_gap = o->hide_x_axis                     ? 0
                         : o->custom_horizontal_bar_gutters ? o->bar_category_gutter
                                                            : 24;
    float value_end = o->custom_horizontal_bar_gutters ? o->bar_value_end_gutter : 12;
    *left = o->bar_alignment == CUI_CHART_BAR_LEFT ? category_gap : value_end;
    *right = o->width - (o->bar_alignment == CUI_CHART_BAR_RIGHT ? category_gap : value_end);
}
static cui_rect chart_banded_emphasis(const cui_chart_options *o, const cui_chart_state *state,
                                      float w, float h, cui_chart_plot_insets insets) {
    const cui_chart_band_layout plot = cui_chart_band_layout_internal(o, insets);
    const float center = state->emphasis_center;
    const size_t index = state->emphasis_visual_index;
    if (o->kind == CUI_CHART_CANDLESTICK) {
        cui_chart_candle_geometry candle;
        if (cui_chart_candle_bounds_internal(o, index, &candle, insets.category) != CUI_PLOT_OK)
            return (cui_rect){0};
        const float ratio = o->candle_body_ratio > 0 ? o->candle_body_ratio : .8f;
        const float width = (float)((candle.body.x_max - candle.body.x_min) / ratio * w / o->width);
        return (cui_rect){center * w / o->width - width / 2, 0, width,
                          (float)(plot.bottom * h / o->height)};
    }
    cui_plot_rect bar;
    if (cui_chart_bar_bounds_internal(o, index, &bar, insets) != CUI_PLOT_OK)
        return (cui_rect){0};
    if (o->bar_alignment == CUI_CHART_BAR_LEFT || o->bar_alignment == CUI_CHART_BAR_RIGHT) {
        float left, right;
        cui_chart_horizontal_bar_extent(o, &left, &right);
        const float height = (float)((bar.y_max - bar.y_min) * h / o->height);
        return (cui_rect){left * w / o->width, center * h / o->height - height / 2,
                          (right - left) * w / o->width, height};
    }
    const float width = (float)((bar.x_max - bar.x_min) * w / o->width);
    const bool top_aligned = o->bar_alignment == CUI_CHART_BAR_TOP;
    const bool value_lanes = insets.bar_near > 0 || insets.bar_far > 0;
    const float top = top_aligned || value_lanes ? (float)(plot.top * h / o->height) : 0;
    const float bottom = !top_aligned || value_lanes ? (float)(plot.bottom * h / o->height) : h;
    return (cui_rect){center * w / o->width - width / 2, top, width, bottom - top};
}
static bool cui_chart_sankey_label_lines(const cui_chart_options *o,
                                         const cui_chart_sankey_node *node, size_t index,
                                         cui_chart_sankey_label out[16], size_t *count,
                                         char value_buffer[48]) {
    size_t n = 0;
    if (o->sankey_labels)
        n = o->sankey_labels(&o->data[index], index, node->throughput, out, 16,
                             o->sankey_labels_user);
    else {
        float font = o->sankey_font_size > 0 ? o->sankey_font_size : 10;
        if (o->sankey_show_values) {
            cui_str value = cui_chart_number(value_buffer, 48, node->throughput,
                                             o->sankey_value_format, o->format_user);
            out[n++] = (cui_chart_sankey_label){.text = value, .font_size = font};
        }
        if (o->sankey_show_labels && o->data[index].label.length)
            out[n++] = (cui_chart_sankey_label){.text = o->data[index].label, .font_size = font};
    }
    if (n > 16)
        return false;
    for (size_t i = 0; i < n; i++)
        if ((out[i].text.length && !out[i].text.data) || !isfinite(out[i].font_size) ||
            out[i].font_size < 0)
            return false;
    *count = n;
    return true;
}
static bool chart_radar_title_valid(const cui_chart_options *o) {
    return o && o->radar_tooltip_title_mode >= CUI_CHART_RADAR_TOOLTIP_TITLE_LEGACY &&
           o->radar_tooltip_title_mode <= CUI_CHART_RADAR_TOOLTIP_TITLE_SOURCE_LABEL &&
           (o->radar_tooltip_title_mode == CUI_CHART_RADAR_TOOLTIP_TITLE_LEGACY ||
            o->kind == CUI_CHART_RADAR);
}
static cui_str chart_tooltip_fallback_title(const cui_chart_options *o,
                                            const cui_chart_datum *datum) {
    if (o->kind == CUI_CHART_PIE || (o->kind == CUI_CHART_SANKEY && !o->sankey_show_labels) ||
        (o->kind == CUI_CHART_RADAR &&
         o->radar_tooltip_title_mode == CUI_CHART_RADAR_TOOLTIP_TITLE_SOURCE_LABEL &&
         o->radar_label_measure && o->radar_label_paint))
        return (cui_str){0};
    return datum->label;
}
static size_t chart_point_slots(const cui_chart_options *o) {
    size_t slots;
    float gutter;
    return cui_chart_point_axis_layout(o, &slots, &gutter) == CUI_PLOT_OK
               ? slots
               : (o->point_count ? o->point_count : o->count);
}
static cui_control_label_type chart_caption_typography(cui_context *ui) {
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (!(defaults.fields & ~CUI_TEXT_DEFAULT_COLOR))
        return (cui_control_label_type){0};
    return cui_control_label_typography(ui, defaults, 10, 0, true);
}
static cui_size chart_caption_measure(cui_context *ui, cui_str label, cui_control_label_type type) {
    cui_size size = cui_measure_text_ex(ui, label, type.size > 0 ? type.size : 10, type.style);
    size.height = fmaxf(size.height, type.line_height);
    return size;
}
static bool cui_chart_x_label_visible(const cui_chart_options *o, size_t index) {
    size_t slots = o->point_count > o->count ? o->point_count : o->count;
    if (!o->x_tick_count && !o->custom_x_tick_count) {
        size_t margin = o->x_tick_margin ? o->x_tick_margin : 1;
        return (index + 1) % margin == 0;
    }
    if (!o->x_tick_count)
        return false;
    if (o->x_tick_count >= slots)
        return true;
    if (o->x_tick_count == 1)
        return index == 0;
    for (unsigned tick = 0; tick < o->x_tick_count; tick++) {
        size_t selected = (size_t)lround((double)tick * (slots - 1) / (o->x_tick_count - 1));
        if (selected == index)
            return true;
    }
    return false;
}
static bool chart_has_category_captions(const cui_chart_options *o, float w, float h) {
    if (o->hide_axes || o->hide_x_axis || !isfinite(w) || !isfinite(h) || w < 60 || h < 40 ||
        !o->data || o->count > 4096)
        return false;
    for (size_t i = 0; i < o->count; ++i) {
        const cui_str label = o->data[i].label;
        if (label.data && label.length && cui_chart_x_label_visible(o, i))
            return true;
    }
    return false;
}
static float chart_category_inset(cui_context *ui, const cui_chart_options *o,
                                  cui_control_label_type type) {
    const float w = o->logical_width > 0 ? o->logical_width : (float)o->width;
    const float h = o->logical_height > 0 ? o->logical_height : (float)o->height;
    const bool point_chart = o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA;
    const bool vertical_bar =
        o->kind == CUI_CHART_BAR &&
        (o->bar_alignment == CUI_CHART_BAR_TOP || o->bar_alignment == CUI_CHART_BAR_BOTTOM);
    if (type.size <= 0 || (!point_chart && !vertical_bar && o->kind != CUI_CHART_CANDLESTICK) ||
        !chart_has_category_captions(o, w, h))
        return 0;
    const float line = fmaxf(12, chart_caption_measure(ui, cui_string("Mg"), type).height);
    const double needed = ceil((line + 8.0) * o->height / h);
    const cui_chart_point_layout point =
        point_chart ? cui_chart_point_layout_internal(o, 0) : (cui_chart_point_layout){0};
    const cui_chart_band_layout band =
        cui_chart_band_layout_internal(o, (cui_chart_plot_insets){0});
    const double nominal_gutter = point_chart ? o->height - point.category_baseline
                                  : vertical_bar && o->bar_alignment == CUI_CHART_BAR_TOP
                                      ? band.top
                                      : o->height - band.bottom;
    const double plot_height = point_chart ? point.bottom - point.top : band.bottom - band.top;
    const double extra = needed - nominal_gutter;
    /* Leave the nominal plot intact when the scoped lane would crowd it. */
    const double budget = plot_height - o->height * .25;
    return extra > 0 && extra <= budget ? (float)extra : 0;
}
static cui_control_label_type chart_sankey_typography(cui_context *ui, const cui_chart_options *o) {
    if (o->sankey_labels || o->sankey_label_measure)
        return (cui_control_label_type){0};
    if (o->sankey_font_size == 0) {
        const cui_control_label_type scope = chart_caption_typography(ui);
        if (scope.size > 0)
            return scope;
    }
    const float font = o->sankey_font_size > 0 ? o->sankey_font_size : 10;
    return (cui_control_label_type){.size = font, .line_height = font + 2};
}
static cui_size chart_sankey_block(cui_context *ui, const cui_chart_sankey_label *lines,
                                   size_t count, cui_control_label_type type, float *heights) {
    cui_size block = {0};
    for (size_t i = 0; i < count; ++i) {
        const float font = lines[i].font_size > 0 ? lines[i].font_size : 10;
        const cui_size size = type.size > 0 ? chart_caption_measure(ui, lines[i].text, type)
                                            : cui_measure_text(ui, lines[i].text, font);
        const float height = type.size > 0 ? fmaxf(12, size.height) : font + 2;
        block.width = fmaxf(block.width, size.width);
        block.height += height;
        if (heights)
            heights[i] = height;
    }
    return block;
}
static float chart_caption_raster_scale(const cui_chart_options *o, cui_control_label_type type) {
    return type.size > 0 && o->logical_width > 0 && isfinite(o->logical_width)
               ? o->width / o->logical_width
               : 1;
}
float cui_chart_measure_value_axis_gutter(cui_context *ui, const cui_chart_options *o) {
    if (!ui || !o || !o->show_y_axis || o->y_axis_inside || !o->data || !o->count ||
        (o->kind == CUI_CHART_BAR &&
         (o->bar_alignment == CUI_CHART_BAR_LEFT || o->bar_alignment == CUI_CHART_BAR_RIGHT)) ||
        o->kind == CUI_CHART_PIE || o->kind == CUI_CHART_RADAR || o->kind == CUI_CHART_SANKEY ||
        o->kind == CUI_CHART_CANDLESTICK)
        return 0;
    double lo, hi;
    if (!cui_chart_value_domain(o, &lo, &hi))
        return 0;
    unsigned count = o->tick_count ? o->tick_count : 5;
    if (count < 2)
        count = 2;
    if (count > 1000)
        return 0;
    unsigned visible = count;
    float gutter = 32;
    bool point_chart = o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA;
    const cui_control_label_type type = chart_caption_typography(ui);
    const cui_chart_point_layout point =
        point_chart ? cui_chart_point_layout_internal(o, chart_category_inset(ui, o, type))
                    : (cui_chart_point_layout){0};
    cui_plot_scale scale = {CUI_PLOT_LINEAR, lo, hi, point.bottom, point.top, true};
    const float raster_scale = chart_caption_raster_scale(o, type);
    for (unsigned i = 0; i < visible; i++) {
        unsigned tick = i;
        double value = 0;
        cui_plot_scale tick_scale = {CUI_PLOT_LINEAR, lo, hi, 1, 0, true};
        if (cui_plot_inverse(&tick_scale, (double)tick / (count - 1), &value) != CUI_PLOT_OK)
            return 0;
        if (point_chart) {
            double pixel_y = point.category_baseline * tick / (count - 1);
            if (cui_plot_inverse(&scale, pixel_y, &value) != CUI_PLOT_OK)
                return 0;
        }
        char buffer[48];
        cui_str label =
            cui_chart_tick_number(buffer, sizeof buffer, value, o->y_tick_format, o->format_user);
        cui_size measured = chart_caption_measure(ui, label, type);
        if (isfinite(measured.width))
            gutter = fmaxf(gutter, (measured.width + 4) * raster_scale);
    }
    /* Keep a usable data viewport when a large label cannot fit. */
    return type.size > 0 ? fminf(gutter, o->width * .5f) : gutter;
}
cui_plot_result cui_chart_measure_horizontal_bar_gutters(cui_context *ui,
                                                         const cui_chart_options *o,
                                                         float *category, float *value_end) {
    if (!ui || !o || !category || !value_end || o->kind != CUI_CHART_BAR ||
        (o->bar_alignment != CUI_CHART_BAR_LEFT && o->bar_alignment != CUI_CHART_BAR_RIGHT) ||
        !o->data || !o->count || o->count > 4096 || !o->width || !o->height)
        return CUI_PLOT_INVALID;
    const cui_control_label_type type = chart_caption_typography(ui);
    float measured_category = 0, measured_end = o->show_bar_values ? 0 : 8;
    for (size_t i = 0; i < o->count; i++) {
        cui_str label = o->data[i].label;
        if ((label.length && !label.data) || !isfinite(o->data[i].value))
            return CUI_PLOT_INVALID;
        if (!o->hide_x_axis) {
            cui_size size = chart_caption_measure(ui, label, type);
            if (!isfinite(size.width) || size.width < 0)
                return CUI_PLOT_INVALID;
            measured_category = fmaxf(measured_category, size.width);
        }
        if (o->show_bar_values) {
            char buffer[48];
            cui_str value = cui_chart_number(buffer, sizeof buffer, o->data[i].value,
                                             o->bar_label_format, o->format_user);
            cui_size size = chart_caption_measure(ui, value, type);
            if (!isfinite(size.width) || size.width < 0)
                return CUI_PLOT_INVALID;
            measured_end = fmaxf(measured_end, size.width);
        }
    }
    if (!o->hide_x_axis)
        measured_category += 4;
    if (o->show_bar_values)
        measured_end += 4;
    const float scale = chart_caption_raster_scale(o, type);
    measured_category *= scale;
    measured_end *= scale;
    if (type.size > 0 && isfinite(measured_category + measured_end)) {
        const float total = measured_category + measured_end;
        if (total > o->width * .75f) {
            const float fit = o->width * .75f / total;
            measured_category *= fit;
            measured_end *= fit;
        }
    }
    if (!isfinite(measured_category) || !isfinite(measured_end) ||
        measured_category + measured_end >= o->width)
        return CUI_PLOT_EMPTY;
    *category = measured_category;
    *value_end = measured_end;
    return CUI_PLOT_OK;
}
cui_plot_result cui_chart_measure_sankey_margins(cui_context *ui, const cui_chart_options *o,
                                                 cui_chart_sankey_margins *out) {
    if (!ui || !o || !out || o->kind != CUI_CHART_SANKEY || !o->width || !o->height ||
        !isfinite(o->sankey_font_size) || o->sankey_font_size < 0 ||
        !isfinite(o->sankey_label_gap) || o->sankey_label_gap < 0 ||
        (!!o->sankey_label_measure != !!o->sankey_label_paint))
        return CUI_PLOT_INVALID;
    cui_chart_options plain = *o;
    plain.sankey_margins = (cui_chart_sankey_margins){0};
    cui_chart_sankey_node nodes[256];
    cui_plot_result status = cui_chart_sankey_layout(&plain, nodes, 256);
    if (status != CUI_PLOT_OK)
        return status;
    cui_chart_sankey_margins measured = {0};
    if (!o->sankey_show_labels && !o->sankey_show_values && !o->sankey_labels &&
        !o->sankey_label_measure) {
        *out = measured;
        return CUI_PLOT_OK;
    }
    size_t last_layer = 0;
    for (size_t i = 0; i < o->count; i++)
        if (nodes[i].layer > last_layer)
            last_layer = nodes[i].layer;
    float gap = o->sankey_label_gap > 0 ? o->sankey_label_gap : 6;
    const cui_control_label_type type = chart_sankey_typography(ui, o);
    const double sx = o->logical_width > 0 && isfinite(o->logical_width)
                          ? o->width / (double)o->logical_width
                          : 1;
    const double sy = o->logical_height > 0 && isfinite(o->logical_height)
                          ? o->height / (double)o->logical_height
                          : 1;
    bool has_content = false;
    for (size_t i = 0; i < o->count; i++) {
        float width = 0, block_height = 0;
        if (o->sankey_label_measure) {
            cui_size size = o->sankey_label_measure(ui, &o->data[i], i, nodes[i].throughput,
                                                    o->sankey_label_user);
            if (!isfinite(size.width) || !isfinite(size.height) || size.width < 0 ||
                size.height < 0 || size.width > 16384 || size.height > 16384)
                return CUI_PLOT_INVALID;
            width = size.width;
            block_height = size.height;
        } else {
            cui_chart_sankey_label lines[16] = {0};
            size_t line_count = 0;
            char value_buffer[48];
            if (!cui_chart_sankey_label_lines(o, &nodes[i], i, lines, &line_count, value_buffer))
                return CUI_PLOT_INVALID;
            const cui_size block = chart_sankey_block(ui, lines, line_count, type, NULL);
            width = block.width;
            block_height = block.height;
        }
        if (width == 0 && block_height == 0)
            continue;
        has_content = true;
        if (!isfinite(width) || width < 0)
            return CUI_PLOT_INVALID;
        if (nodes[i].layer == 0)
            measured.left = fmaxf(measured.left, width + gap);
        else if (nodes[i].layer == last_layer)
            measured.right = fmaxf(measured.right, width + gap);
        else
            measured.top = fmaxf(measured.top, block_height + 2);
    }
    if (!has_content) {
        *out = (cui_chart_sankey_margins){0};
        return CUI_PLOT_OK;
    }
    measured.left = (float)fmin(measured.left * sx, o->width * .2f);
    measured.right = (float)fmin(measured.right * sx, o->width * .2f);
    measured.bottom = 2;
    /* Keep enough room for the node width and the base layout's link
     * clearance, even when a label reaches the margin cap. */
    const float node_width = o->node_width > 0 ? o->node_width : 10;
    const float horizontal = measured.left + measured.right;
    const float limit = fmaxf(0, (float)o->width - node_width - 17);
    if (horizontal > limit) {
        const float scale = limit / horizontal;
        measured.left *= scale;
        measured.right *= scale;
    }
    const float vertical_limit = fminf(o->height * .6f, fmaxf(0, (float)o->height - 17));
    const float vertical = measured.top + measured.bottom;
    const float scale = (float)fmin(sy, vertical_limit / (double)vertical);
    measured.top *= scale;
    measured.bottom *= scale;
    plain.sankey_margins = measured;
    if (cui_chart_sankey_layout(&plain, nodes, 256) != CUI_PLOT_OK)
        return CUI_PLOT_INVALID;
    *out = measured;
    return CUI_PLOT_OK;
}
cui_chart_options cui_chart_theme(cui_chart_options o, const cui_theme *theme) {
    if (!theme)
        return o;
    if (!o.background.a)
        o.background = theme->background;
    if (!o.foreground.a)
        o.foreground = theme->text;
    if (!o.grid.a)
        o.grid = theme->chart_grid;
    cui_color palette[5] = {theme->chart_1, theme->chart_2, theme->chart_3, theme->chart_4,
                            theme->chart_5};
    for (size_t i = 0; i < 8; i++)
        if (!o.series[i].a)
            o.series[i] = o.kind == CUI_CHART_RADAR || o.kind == CUI_CHART_SANKEY ? palette[i % 5]
                                                                                  : theme->chart_2;
    if (!o.bullish.a)
        o.bullish = theme->chart_bullish;
    if (!o.bearish.a)
        o.bearish = theme->chart_bearish;
    return o;
}
static void chart_bar_value_insets(cui_context *ui, const cui_chart_options *o,
                                   cui_control_label_type type, cui_chart_plot_insets *insets) {
    if (!o->show_bar_values || !o->data || o->count > 128)
        return;
    const double h = o->logical_height > 0 ? o->logical_height : o->height;
    if (!isfinite(h) || h <= 0)
        return;
    bool near = false, far = false;
    for (size_t i = 0; i < o->count; ++i) {
        const double value = o->data[i].value;
        near |= value < 0;
        far |= value > 0 || (value == 0 && o->min_bar_length > 0);
    }
    if (!near && !far)
        return;
    const cui_chart_band_layout band = cui_chart_band_layout_internal(o, *insets);
    const bool top_aligned = o->bar_alignment == CUI_CHART_BAR_TOP;
    const float w = o->logical_width > 0 ? o->logical_width : o->width;
    const double line = fmaxf(12, chart_caption_measure(ui, cui_string("Mg"), type).height);
    const double lane = ceil((line + 4) * o->height / h);
    const double near_space = top_aligned ? band.top : o->height - band.bottom;
    const double far_space = top_aligned ? o->height - band.bottom : band.top;
    const double free_near = chart_has_category_captions(o, w, (float)h) ? 0 : near_space;
    const double add_near = near ? fmax(0, lane - free_near) : 0;
    const double add_far = far ? fmax(0, lane - far_space) : 0;
    if (add_near + add_far <= band.bottom - band.top - o->height * .25) {
        insets->bar_near = (float)add_near;
        insets->bar_far = (float)add_far;
    }
}
static cui_chart_frame_geometry chart_geometry(cui_context *ui, const cui_chart_options *o,
                                               cui_control_label_type type) {
    cui_chart_frame_geometry result = {.insets.category = chart_category_inset(ui, o, type)};
    if (type.size > 0 && o->kind == CUI_CHART_BAR &&
        (o->bar_alignment == CUI_CHART_BAR_BOTTOM || o->bar_alignment == CUI_CHART_BAR_TOP))
        chart_bar_value_insets(ui, o, type, &result.insets);
    if (o->kind == CUI_CHART_PIE && o->pie_show_labels && type.size > 0) {
        const cui_size ellipsis = chart_caption_measure(ui, cui_string("…"), type);
        result.pie = (cui_chart_pie_typography){.line_height = fmaxf(12, ellipsis.height),
                                                .ellipsis_width = ellipsis.width};
    }
    return result;
}
cui_plot_result cui_chart_render_animated(cui_context *ui, cui_chart_state *state,
                                          const cui_chart_options *options) {
    if (!ui || !state || !chart_radar_title_valid(options) ||
        options->layout_mode < CUI_CHART_LAYOUT_LEGACY ||
        options->layout_mode > CUI_CHART_LAYOUT_SOURCE_POINT ||
        (options->layout_mode == CUI_CHART_LAYOUT_SOURCE_POINT && options->kind != CUI_CHART_LINE &&
         options->kind != CUI_CHART_AREA) ||
        !chart_motion_valid(options) || !isfinite(options->appear_duration) ||
        options->appear_duration < 0 || !isfinite(options->hover_duration) ||
        options->hover_duration < 0)
        return CUI_PLOT_INVALID;
    cui_chart_options frame = *options;
    if (frame.kind == CUI_CHART_SANKEY && !frame.custom_sankey_margins &&
        frame.sankey_margins.left == 0 && frame.sankey_margins.right == 0 &&
        frame.sankey_margins.top == 0 && frame.sankey_margins.bottom == 0) {
        cui_plot_result measured =
            cui_chart_measure_sankey_margins(ui, &frame, &frame.sankey_margins);
        if (measured != CUI_PLOT_OK)
            return measured;
    }
    if (frame.show_y_axis && !frame.y_axis_inside && frame.value_axis_gutter == 0 &&
        (frame.kind == CUI_CHART_LINE || frame.kind == CUI_CHART_AREA ||
         (frame.kind == CUI_CHART_BAR && frame.bar_alignment != CUI_CHART_BAR_LEFT &&
          frame.bar_alignment != CUI_CHART_BAR_RIGHT))) {
        frame.value_axis_gutter = cui_chart_measure_value_axis_gutter(ui, &frame);
        if (frame.value_axis_gutter <= 0)
            return CUI_PLOT_INVALID;
    }
    if (frame.kind == CUI_CHART_BAR &&
        (frame.bar_alignment == CUI_CHART_BAR_LEFT || frame.bar_alignment == CUI_CHART_BAR_RIGHT) &&
        !frame.custom_horizontal_bar_gutters) {
        cui_plot_result measured = cui_chart_measure_horizontal_bar_gutters(
            ui, &frame, &frame.bar_category_gutter, &frame.bar_value_end_gutter);
        if (measured != CUI_PLOT_OK)
            return measured;
        frame.custom_horizontal_bar_gutters = true;
    }
    cui_chart_options request = frame;
    bool restart = !state->appear_started || state->active_appear_key != options->appear_key;
    double now = cui_frame_time(ui);
    double started = restart ? now : state->appear_started_at;
    double duration = chart_appear_duration(options);
    frame.reveal_enabled = true;
    frame.reduced_motion = options->reduced_motion || cui_reduced_motion(ui);
    bool appearance_active = false;
    if (options->disable_appear || frame.reduced_motion)
        frame.reveal_progress = 1;
    else {
        double delay = options->custom_motion ? options->motion.appear.delay : 0;
        double elapsed = fmax(0, now - started - delay);
        double t = duration == 0 ? 1 : fmax(0, fmin(1, elapsed / duration));
        /* Paint may round to1 before the linear hover gate completes. */
        appearance_active = t < 1;
        double sampled = 1 - pow(1 - t, 4);
        if (options->custom_motion &&
            cui_plot_motion_sample(&options->motion.appear, t, &sampled) != CUI_PLOT_OK)
            return CUI_PLOT_INVALID;
        frame.reveal_progress = (float)fmax(0, fmin(1, sampled));
    }
    const cui_chart_frame_geometry geometry =
        chart_geometry(ui, options, chart_caption_typography(ui));
    cui_plot_result result = cui_chart_render_internal(state, &frame, geometry);
    if (result != CUI_PLOT_OK)
        return result;
    state->appear_started = true;
    state->appear_started_at = started;
    state->active_appear_key = options->appear_key;
    state->animated_at_time = now;
    state->animated_at_valid = true;
    state->animated_custom_motion = options->custom_motion;
    if (options->custom_motion)
        state->animated_motion = options->motion;
    state->animated_request_key = cui_chart_frame_key_internal(&request, state, geometry);
    if (appearance_active)
        cui_invalidate(ui);
    return CUI_PLOT_OK;
}
typedef struct {
    double now;
    float delta;
    bool reduced;
    cui_prepaint_writer *writer;
    cui_context *ui;
} chart_paint_clock;
static void chart_request(const chart_paint_clock *clock) {
    if (clock->writer)
        cui_prepaint_request_frame(clock->writer);
    else
        cui_invalidate(clock->ui);
}
static bool chart_pointer_at(const chart_paint_clock *clock, const cui_chart_options *o,
                             cui_plot_spring_clock *spring, float target, bool entering,
                             float *position, float *velocity) {
    cui_plot_spring_policy policy = o->motion.pointer;
    if (o->hover_duration > 0)
        policy.response = o->hover_duration;
    cui_plot_spring_value value;
    if (cui_plot_spring_step(spring, target, clock->now, policy,
                             o->reduced_motion || clock->reduced, entering, &value) != CUI_PLOT_OK)
        return false;
    *position = (float)value.value;
    *velocity = (float)value.velocity;
    if (value.request_frame)
        chart_request(clock);
    return true;
}
static bool chart_paint_update(const chart_paint_clock *clock, cui_chart_state *state,
                               const cui_chart_options *o, float w, float h,
                               bool rendered_for_appearance, cui_chart_frame_geometry geometry) {
    const float category_inset = geometry.insets.category;
    /* Source prepaint supplies no live datum until appearance is complete.
     * Keep the valid cursor separately so a stationary pointer can resume;
     * retained tooltip/emphasis presentation still follows its exit clock. */
    bool appearing = state->rendered_reveal_progress < 1;
    if (!o->reveal_enabled && state->appear_started && !o->disable_appear && !o->reduced_motion &&
        !clock->reduced) {
        double duration = chart_appear_duration(o);
        /* Gate by linear time: quartic float progress may round to1 early. */
        double delay = o->custom_motion ? o->motion.appear.delay : 0;
        appearing =
            duration > 0 && fmax(0, clock->now - state->appear_started_at - delay) < duration;
    }
    state->appear_hover_pending = appearing && !o->noninteractive && state->hovered < o->count;
    if (appearing) {
        state->hovered = SIZE_MAX;
        state->hovered_value = 0;
    }
    {
        bool active = !o->noninteractive && state->hovered < o->count;
        bool instant = o->reduced_motion || clock->reduced;
        if (active) {
            state->tooltip_visual_index = state->hovered;
            state->tooltip_visual_value = state->hovered_value;
        }
        float dt = clock->delta;
        if (!isfinite(dt) || dt < 0)
            dt = 0;
        if (dt == 0 && active && state->tooltip_phase == 0)
            dt = 1.f / 60;
        float duration = o->hover_duration > 0 ? o->hover_duration : .12f;
        if (!state->tooltip_started || state->tooltip_active != active) {
            state->tooltip_from = state->tooltip_focus;
            state->tooltip_phase = 0;
            state->tooltip_active = active;
            state->tooltip_started = true;
        }
        if (o->custom_motion) {
            cui_plot_motion_transition policy = active ? o->motion.enter : o->motion.exit;
            if (o->hover_duration > 0)
                policy.duration = o->hover_duration;
            cui_plot_motion_value value;
            if (cui_plot_transition_step(&state->motion_tooltip, active ? 1 : 0, clock->now,
                                         cui_plot_motion_transition_adapter(&policy), instant,
                                         &value) != CUI_PLOT_OK)
                return false;
            state->tooltip_focus = (float)fmax(0, fmin(1, value.value));
            state->tooltip_phase = value.request_frame ? 0 : 1;
            if (value.request_frame)
                chart_request(clock);
        } else if (instant) {
            state->tooltip_phase = 1;
            state->tooltip_focus = active ? 1 : 0;
        } else {
            state->tooltip_phase = fminf(1, state->tooltip_phase + dt / duration);
            float eased = cui_chart_hover_ease(state->tooltip_phase, active);
            state->tooltip_focus =
                state->tooltip_from + ((active ? 1.f : 0.f) - state->tooltip_from) * eased;
        }
        if (!active && state->tooltip_focus <= 0)
            state->tooltip_visual_index = SIZE_MAX;
        if (!instant && state->tooltip_phase < 1)
            chart_request(clock);
    }
    if (o->kind == CUI_CHART_BAR || o->kind == CUI_CHART_PIE || o->kind == CUI_CHART_SANKEY ||
        o->kind == CUI_CHART_CANDLESTICK) {
        bool active = !o->noninteractive && state->hovered < o->count;
        if (active)
            state->emphasis_visual_index = state->hovered;
        bool instant = o->reduced_motion || clock->reduced;
        float duration = o->hover_duration > 0 ? o->hover_duration : .12f;
        float dt = clock->delta;
        if (!isfinite(dt) || dt < 0)
            dt = 0;
        if (dt == 0 && active && !instant)
            dt = 1.f / 60;
        dt = fminf(dt, .25f);
        state->emphasis_focus = state->tooltip_focus;
        bool moving = state->emphasis_focus > 0 && state->emphasis_focus < 1;
        if (o->kind == CUI_CHART_BAR && active) {
            float target;
            if (cui_chart_bar_band_center(o, state->hovered, &target) == CUI_PLOT_OK) {
                if (o->custom_motion) {
                    if (!chart_pointer_at(clock, o, &state->motion_mark, target,
                                          !state->emphasis_started, &state->emphasis_center,
                                          &state->emphasis_velocity))
                        return false;
                    state->emphasis_started = true;
                } else if (!state->emphasis_started || instant) {
                    state->emphasis_center = target;
                    state->emphasis_velocity = 0;
                    state->emphasis_started = true;
                } else
                    cui_chart_hover_spring(&state->emphasis_center, &state->emphasis_velocity,
                                           target, dt, duration);
                moving |= fabsf(state->emphasis_center - target) > .1f ||
                          fabsf(state->emphasis_velocity) > .1f;
            }
        }
        if (o->kind == CUI_CHART_CANDLESTICK && active) {
            cui_chart_candle_geometry candle;
            if (cui_chart_candle_bounds_internal(o, state->hovered, &candle, category_inset) ==
                CUI_PLOT_OK) {
                float target = (float)candle.wick.x_min;
                if (o->custom_motion) {
                    if (!chart_pointer_at(clock, o, &state->motion_mark, target,
                                          !state->emphasis_started, &state->emphasis_center,
                                          &state->emphasis_velocity))
                        return false;
                    state->emphasis_started = true;
                } else if (!state->emphasis_started || instant) {
                    state->emphasis_center = target;
                    state->emphasis_velocity = 0;
                    state->emphasis_started = true;
                } else
                    cui_chart_hover_spring(&state->emphasis_center, &state->emphasis_velocity,
                                           target, dt, duration);
                moving |= fabsf(state->emphasis_center - target) > .1f ||
                          fabsf(state->emphasis_velocity) > .1f;
            }
        }
        if (o->kind == CUI_CHART_PIE)
            for (size_t i = 0; i < o->count && i < 256; i++) {
                float target = active && state->hovered == i ? 1 : 0;
                if (o->custom_motion) {
                    if (!chart_pointer_at(clock, o, &state->motion_pie[i], target, false,
                                          &state->pie_lift[i], &state->pie_lift_velocity[i]))
                        return false;
                } else if (instant) {
                    state->pie_lift[i] = target;
                    state->pie_lift_velocity[i] = 0;
                } else
                    cui_chart_hover_spring(&state->pie_lift[i], &state->pie_lift_velocity[i],
                                           target, dt, duration);
                moving |= fabsf(state->pie_lift[i] - target) > .001f ||
                          fabsf(state->pie_lift_velocity[i]) > .001f;
            }
        if (!active && state->emphasis_focus == 0)
            state->emphasis_started = false;
        if (!active && state->emphasis_focus == 0)
            state->emphasis_visual_index = SIZE_MAX;
        if (!instant && moving)
            chart_request(clock);
        bool hover_raster =
            (o->kind == CUI_CHART_BAR || o->kind == CUI_CHART_PIE || o->kind == CUI_CHART_SANKEY) &&
            (active || moving || state->emphasis_focus > 0);
        if (!rendered_for_appearance || hover_raster) {
            cui_chart_options frame = *o;
            if (!frame.reveal_enabled && state->appear_started &&
                state->rendered_reveal_progress < 1) {
                frame.reveal_enabled = true;
                frame.reveal_progress = state->rendered_reveal_progress;
            }
            if (cui_chart_render_internal(state, &frame, geometry) != CUI_PLOT_OK)
                return false;
        }
    }
    if (o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA) {
        bool active = !o->noninteractive && state->hovered < o->count;
        float target_x = 0, target_y[8] = {0}, pixel_x, pixel_y;
        if (active && cui_chart_point_coordinates_internal(o, state->hovered, 0, &pixel_x, &pixel_y,
                                                           category_inset) != CUI_PLOT_OK)
            active = false;
        if (active) {
            target_x = pixel_x * w / o->width;
            for (size_t series = 0; series <= o->extra_series_count; series++) {
                if (cui_chart_point_coordinates_internal(o, state->hovered, series, &pixel_x,
                                                         &pixel_y, category_inset) == CUI_PLOT_OK)
                    target_y[series] = pixel_y * h / o->height;
            }
            if (!state->hover_visual_started) {
                state->hover_visual_started = true;
                state->hover_progress = 0;
                state->hover_x = target_x;
                state->hover_vx = 0;
                for (size_t series = 0; series <= o->extra_series_count; series++) {
                    state->hover_y[series] = target_y[series];
                    state->hover_vy[series] = 0;
                }
            }
            state->hover_visual_index = state->hovered;
        }
        if (state->hover_visual_started) {
            bool instant = o->reduced_motion || clock->reduced;
            float duration = o->hover_duration > 0 ? o->hover_duration : .12f;
            float dt = clock->delta;
            if (!isfinite(dt) || dt < 0)
                dt = 0;
            if (dt == 0 && active && state->hover_progress == 0)
                dt = 1.f / 60;
            dt = fminf(dt, .25f);
            state->hover_progress =
                o->custom_motion ? state->tooltip_focus
                : instant
                    ? (active ? 1 : 0)
                    : fmaxf(0, fminf(1, state->hover_progress + (active ? dt : -dt) / duration));
            if (active) {
                if (o->custom_motion) {
                    if (!chart_pointer_at(clock, o, &state->motion_line[0], target_x,
                                          !state->motion_line[0].initialized, &state->hover_x,
                                          &state->hover_vx))
                        return false;
                } else if (instant) {
                    state->hover_x = target_x;
                    state->hover_vx = 0;
                } else
                    cui_chart_hover_spring(&state->hover_x, &state->hover_vx, target_x, dt,
                                           duration);
                for (size_t series = 0; series <= o->extra_series_count; series++)
                    if (o->custom_motion) {
                        if (!chart_pointer_at(clock, o, &state->motion_line[series + 1],
                                              target_y[series],
                                              !state->motion_line[series + 1].initialized,
                                              &state->hover_y[series], &state->hover_vy[series]))
                            return false;
                    } else if (instant) {
                        state->hover_y[series] = target_y[series];
                        state->hover_vy[series] = 0;
                    } else
                        cui_chart_hover_spring(&state->hover_y[series], &state->hover_vy[series],
                                               target_y[series], dt, duration);
            }
            bool unsettled = state->hover_progress < 1;
            if (active) {
                unsettled |= fabsf(state->hover_x - target_x) > .1f || fabsf(state->hover_vx) > .1f;
                for (size_t series = 0; series <= o->extra_series_count; series++)
                    unsettled |= fabsf(state->hover_y[series] - target_y[series]) > .1f ||
                                 fabsf(state->hover_vy[series]) > .1f;
            }
            if (state->hover_progress > 0 && !instant && !o->custom_motion &&
                (clock->ui || unsettled))
                chart_request(clock);
            if (state->hover_progress == 0) {
                state->hover_visual_started = false;
                if (o->custom_motion)
                    memset(state->motion_line, 0, sizeof state->motion_line);
            }
        }
    }
    return true;
}
static cui_color chart_alpha(cui_color c, float opacity) {
    c.a = (unsigned char)lroundf(c.a * fmaxf(0, fminf(1, opacity)));
    return c;
}
static bool chart_emit(cui_prepaint_writer *writer, cui_draw_command command, bool deferred) {
    return cui_prepaint_emit(writer, &command, deferred);
}
bool cui_chart_tooltip_style_valid_internal(const cui_chart_tooltip_style *s) {
    if (!s)
        return true;
    if (s->appearance < CUI_CHART_TOOLTIP_BOXED || s->appearance > CUI_CHART_TOOLTIP_BARE ||
        s->font_size <= 0 || s->line_height <= 0)
        return false;
    if (s->shadow_count > CUI_DROP_SHADOW_MAX)
        return false;
    for (size_t i = 0; i < s->shadow_count; i++) {
        cui_rect ignored;
        if (!cui_drop_shadow_bounds(
                (cui_drop_shadow_paint){.caster = {0, 0, 1, 1}, .layer = s->shadows[i]}, &ignored))
            return false;
    }
    const float dimensions[] = {s->font_size,   s->line_height, s->padding,         s->min_width,
                                s->cursor_gap,  s->row_gap,     s->label_value_gap, s->swatch_gap,
                                s->swatch_size, s->radius,      s->swatch_radius};
    for (size_t i = 0; i < sizeof dimensions / sizeof dimensions[0]; i++)
        if (!isfinite(dimensions[i]) || dimensions[i] < 0 || dimensions[i] > 16384)
            return false;
    return 2 * s->padding + s->line_height <= 16384 &&
           2 * s->padding + s->swatch_size + s->swatch_gap + s->label_value_gap <= 16384;
}
bool cui_chart_tooltip_style_project(const cui_theme *theme, float rem_size,
                                     float inherited_line_height, cui_chart_tooltip_style *out) {
    if (!theme || !out || !isfinite(rem_size) || rem_size <= 0 || rem_size > 16384)
        return false;
    cui_chart_tooltip_style next = {.font_size = .75f * rem_size,
                                    .line_height = inherited_line_height,
                                    .padding = .5f * rem_size,
                                    .min_width = 150,
                                    .cursor_gap = 8,
                                    .row_gap = .25f * rem_size,
                                    .label_value_gap = .75f * rem_size,
                                    .swatch_gap = .375f * rem_size,
                                    .swatch_size = .5f * rem_size,
                                    .radius = theme->radius,
                                    .swatch_radius = theme->radius / 2,
                                    .background = theme->popover,
                                    .foreground = theme->popover_foreground,
                                    .muted_foreground = theme->muted,
                                    .ring_color = theme->text};
    next.ring_color.a = (unsigned char)lroundf(255 * .1f);
    next.shadow_count = 3;
    if (!cui_theme_popover_shadows(theme, 1, next.shadows))
        return false;
    if (!cui_chart_tooltip_style_valid_internal(&next))
        return false;
    *out = next;
    return true;
}
typedef struct {
    float width, height, label_offset, row_height;
    float value_width[CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL];
    float label_height[CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL];
    float value_height[CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL], title_height;
    bool swatched;
} chart_tooltip_layout;
static bool chart_tooltip_string_valid(cui_str s) {
    if ((!s.data && s.length) || s.length > 1024)
        return false;
    for (size_t i = 0; i < s.length;) {
        unsigned char c = (unsigned char)s.data[i++];
        if (c < 0x80)
            continue;
        size_t tail = c >= 0xc2 && c <= 0xdf   ? 1
                      : c >= 0xe0 && c <= 0xef ? 2
                      : c >= 0xf0 && c <= 0xf4 ? 3
                                               : 0;
        if (!tail || tail > s.length - i)
            return false;
        unsigned char next = (unsigned char)s.data[i];
        if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next > 0x9f) ||
            (c == 0xf0 && next < 0x90) || (c == 0xf4 && next > 0x8f))
            return false;
        while (tail--)
            if (((unsigned char)s.data[i++] & 0xc0) != 0x80)
                return false;
    }
    return true;
}
static cui_str chart_tooltip_copy(cui_chart_tooltip_builder *b, cui_str s) {
    cui_str copy = {b->bytes + b->used, s.length};
    if (s.length)
        memcpy(b->bytes + b->used, s.data, s.length);
    b->used += s.length;
    return copy;
}
bool cui_chart_tooltip_set_title(cui_chart_tooltip_builder *b, cui_str title) {
    if (!b)
        return false;
    if (b->failed || !chart_tooltip_string_valid(title) ||
        title.length > sizeof b->bytes - b->used) {
        b->failed = true;
        return false;
    }
    b->title = chart_tooltip_copy(b, title);
    b->has_title = true;
    return true;
}
bool cui_chart_tooltip_add_row(cui_chart_tooltip_builder *b, const cui_chart_tooltip_row *row) {
    if (!b)
        return false;
    if (b->failed || !row || b->count == CUI_CHART_TOOLTIP_MAX_ROWS_INTERNAL ||
        !chart_tooltip_string_valid(row->label) || !chart_tooltip_string_valid(row->value) ||
        row->label.length + row->value.length > sizeof b->bytes - b->used) {
        b->failed = true;
        return false;
    }
    cui_chart_tooltip_row copy = *row;
    copy.label = chart_tooltip_copy(b, row->label);
    copy.value = chart_tooltip_copy(b, row->value);
    b->rows[b->count++] = copy;
    return true;
}
static bool chart_tooltip_build(const cui_chart_state *state, const cui_chart_options *o,
                                cui_str name, cui_chart_tooltip_builder *builder) {
    size_t index = state->tooltip_visual_index;
    const cui_chart_datum *d = &o->data[index];
    cui_chart_tooltip_info info = {
        .kind = o->kind,
        .index = index,
        .datum = d,
        .value_count = o->kind == CUI_CHART_CANDLESTICK ? 4 : o->extra_series_count + 1};
    info.fallback_title = chart_tooltip_fallback_title(o, d);
    info.has_fallback_title = info.fallback_title.data != NULL;
    for (size_t i = 0; i < info.value_count; i++) {
        info.values[i] = o->kind == CUI_CHART_CANDLESTICK ? (i == 0   ? d->open
                                                             : i == 1 ? d->high
                                                             : i == 2 ? d->low
                                                                      : d->close)
                         : o->kind == CUI_CHART_SANKEY    ? state->tooltip_visual_value
                         : i                              ? o->extra_series[i - 1].values[index]
                                                          : d->value;
        if (!isfinite(info.values[i]))
            return false;
        if (o->kind == CUI_CHART_CANDLESTICK) {
            static const cui_str labels[] = {{"Open", 4}, {"High", 4}, {"Low", 3}, {"Close", 5}};
            info.series_labels[i] = labels[i];
            info.series_colors[i] = d->close > d->open ? o->bullish : o->bearish;
        } else if (o->kind == CUI_CHART_PIE || o->kind == CUI_CHART_SANKEY) {
            info.series_labels[i] = o->kind == CUI_CHART_PIE ? name : (cui_str){0};
            info.series_colors[i] = d->color.a ? d->color : o->series[index % 8];
        } else if (o->kind == CUI_CHART_BAR) {
            info.series_labels[i] = name;
            info.series_colors[i] = o->bar_gradient_start.a ? o->bar_gradient_start
                                    : d->color.a            ? d->color
                                                            : o->series[0];
        } else {
            info.series_labels[i] = i ? o->extra_series[i - 1].name : name;
            info.series_colors[i] =
                i && o->extra_series[i - 1].color.a ? o->extra_series[i - 1].color : o->series[i];
        }
        if (!info.series_colors[i].a)
            info.series_colors[i] = o->foreground;
    }
    return o->tooltip_build(&info, builder, o->tooltip_build_user) && !builder->failed;
}
static bool chart_tooltip_collect(const cui_chart_state *state, const cui_chart_options *o,
                                  cui_str name, cui_chart_tooltip_builder *builder) {
    if (o->tooltip_build)
        return chart_tooltip_build(state, o, name, builder);
    size_t tooltip_index = state->tooltip_visual_index;
    const cui_chart_datum *datum = &o->data[tooltip_index];
    cui_str title = o->tooltip_title ? o->tooltip_title(datum, tooltip_index, o->tooltip_user)
                                     : chart_tooltip_fallback_title(o, datum);
    if ((o->tooltip_title || title.data) && !cui_chart_tooltip_set_title(builder, title))
        return false;
    char row_text[8][52] = {{0}};
    size_t row_length[8] = {0}, row_count = 0;
    cui_color row_color[8] = {{0}}, row_swatch[8] = {{0}};
    cui_str row_label[8] = {{0}};
    size_t rows = o->kind == CUI_CHART_CANDLESTICK ? 4 : o->extra_series_count + 1;
    for (size_t series = 0; series < rows; series++) {
        double number = o->kind == CUI_CHART_SANKEY ? state->tooltip_visual_value : datum->value;
        if (o->kind != CUI_CHART_CANDLESTICK && series)
            number = o->extra_series[series - 1].values[tooltip_index];
        if (o->kind == CUI_CHART_CANDLESTICK)
            number = series == 0   ? datum->open
                     : series == 1 ? datum->high
                     : series == 2 ? datum->low
                                   : datum->close;
        char value[48];
        cui_str formatted;
        double pie_share = 0;
        if (o->kind == CUI_CHART_PIE &&
            (o->pie_tooltip_value || (!o->tooltip_value && !o->tooltip_format))) {
            long double total = 0;
            for (size_t part = 0; part < o->count; part++)
                total += fmax(0, o->data[part].value);
            pie_share = total > 0 ? (double)((long double)number / total * 100) : 0;
        }
        if (o->kind == CUI_CHART_PIE && o->pie_tooltip_value) {
            size_t written = o->pie_tooltip_value(datum, tooltip_index, number, pie_share, value,
                                                  sizeof value, o->tooltip_user);
            formatted = (cui_str){value, written < sizeof value ? written : sizeof value - 1};
        } else if (o->tooltip_value) {
            size_t written = o->tooltip_value(datum, tooltip_index, series, number, value,
                                              sizeof value, o->tooltip_user);
            formatted = (cui_str){value, written < sizeof value ? written : sizeof value - 1};
        } else if (o->kind == CUI_CHART_PIE && !o->tooltip_format) {
            char raw_value[32];
            cui_str raw = cui_chart_number(raw_value, sizeof raw_value, number, NULL, NULL);
            int written = snprintf(value, sizeof value, "%.*s (%.1f%%)", (int)raw.length, raw.data,
                                   pie_share);
            formatted = (cui_str){value, written <= 0                     ? 0
                                         : (size_t)written < sizeof value ? (size_t)written
                                                                          : sizeof value - 1};
        } else
            formatted = cui_chart_number(value, sizeof value, number,
                                         o->tooltip_format             ? o->tooltip_format
                                         : o->kind == CUI_CHART_SANKEY ? o->sankey_value_format
                                                                       : NULL,
                                         o->format_user);
        memcpy(row_text[row_count], formatted.data, formatted.length);
        row_length[row_count] = formatted.length;
        if (o->kind == CUI_CHART_CANDLESTICK) {
            static const cui_str candle_labels[] = {
                {"Open", 4}, {"High", 4}, {"Low", 3}, {"Close", 5}};
            row_label[row_count] = candle_labels[series];
            row_swatch[row_count] = datum->close > datum->open ? o->bullish : o->bearish;
        } else if (o->kind == CUI_CHART_PIE) {
            row_label[row_count] = name;
            row_swatch[row_count] = datum->color.a ? datum->color : o->series[tooltip_index % 8];
        } else if (o->kind == CUI_CHART_SANKEY) {
            row_swatch[row_count] = datum->color.a ? datum->color : o->series[tooltip_index % 8];
        } else if (o->kind == CUI_CHART_BAR) {
            row_label[row_count] = name;
            row_swatch[row_count] = o->bar_gradient_start.a ? o->bar_gradient_start
                                    : datum->color.a        ? datum->color
                                                            : o->series[0];
        } else {
            row_label[row_count] = series ? o->extra_series[series - 1].name : name;
            row_swatch[row_count] = series && o->extra_series[series - 1].color.a
                                        ? o->extra_series[series - 1].color
                                        : o->series[series % 8];
        }
        if (o->tooltip_label)
            row_label[row_count] = o->tooltip_label(datum, tooltip_index, series, o->tooltip_user);
        if (row_label[row_count].length && !row_label[row_count].data)
            row_label[row_count] = (cui_str){0};
        row_color[row_count] = o->tooltip_style ? o->tooltip_style->foreground : o->foreground;
        if (o->tooltip_value_color)
            row_color[row_count] =
                o->tooltip_value_color(datum, tooltip_index, series, number, o->tooltip_user);
        if (!row_swatch[row_count].a)
            row_swatch[row_count] = o->foreground;
        cui_chart_tooltip_row row = {.has_swatch = true,
                                     .swatch = row_swatch[row_count],
                                     .has_value_color = true,
                                     .value_color = row_color[row_count],
                                     .label = row_label[row_count],
                                     .value = {row_text[row_count], row_length[row_count]}};
        if (!cui_chart_tooltip_add_row(builder, &row))
            return false;
        row_count++;
    }
    return !builder->failed;
}
typedef cui_size (*chart_tooltip_measure_fn)(void *, cui_str, float, cui_text_style);
static cui_size chart_tooltip_measure_ui(void *user, cui_str text, float font,
                                         cui_text_style style) {
    return cui_measure_text_ex(user, text, font, style);
}
static cui_size chart_tooltip_measure_paint(void *user, cui_str text, float font,
                                            cui_text_style style) {
    return cui_prepaint_measure(user, text, font, style);
}
static bool chart_tooltip_measure(const cui_chart_tooltip_builder *b,
                                  chart_tooltip_measure_fn measure, void *user,
                                  chart_tooltip_layout *layout,
                                  const cui_chart_tooltip_style *style,
                                  const cui_size *bare_extent) {
    if (style) {
        bool bare = style->appearance == CUI_CHART_TOOLTIP_BARE;
        float pad = bare ? 0 : style->padding;
        *layout = (chart_tooltip_layout){.width = bare ? 0 : fmaxf(style->min_width, 2 * pad)};
        for (size_t i = 0; i < b->count; i++)
            layout->swatched |= b->rows[i].has_swatch;
        layout->label_offset =
            pad + (layout->swatched ? style->swatch_size + style->swatch_gap : 0);
        layout->row_height = fmaxf(style->line_height, layout->swatched ? style->swatch_size : 0);
        if (b->has_title) {
            cui_size title = measure(user, b->title, style->font_size,
                                     (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
            if (!isfinite(title.width) || !isfinite(title.height) || title.width < 0 ||
                title.height < 0)
                return false;
            layout->title_height = title.height;
            layout->width = fmaxf(layout->width, title.width + 2 * pad);
        }
        for (size_t i = 0; i < b->count; i++) {
            cui_size label = measure(user, b->rows[i].label, style->font_size, (cui_text_style){0});
            cui_size value = measure(user, b->rows[i].value, style->font_size, (cui_text_style){0});
            if (!isfinite(label.width) || !isfinite(label.height) || label.width < 0 ||
                label.height < 0 || !isfinite(value.width) || !isfinite(value.height) ||
                value.width < 0 || value.height < 0)
                return false;
            layout->value_width[i] = value.width;
            layout->label_height[i] = label.height;
            layout->value_height[i] = value.height;
            layout->width = fmaxf(layout->width, layout->label_offset + label.width +
                                                     style->label_value_gap + value.width + pad);
        }
        size_t entries = b->count + (b->has_title ? 1 : 0);
        layout->height = 2 * pad + (b->has_title ? style->line_height : 0) +
                         (float)b->count * layout->row_height +
                         (entries ? (float)(entries - 1) * style->row_gap : 0);
        if (!isfinite(layout->width) || !isfinite(layout->height) || layout->width > 16384 ||
            layout->height > 16384 || (bare && bare_extent && layout->width > bare_extent->width))
            return false;
        if (bare && bare_extent) {
            layout->width = bare_extent->width;
            layout->height = bare_extent->height;
        }
        return true;
    }
    *layout = (chart_tooltip_layout){.width = 150,
                                     .height = 16 + (b->has_title ? 18 : 0) + 16 * (float)b->count};
    for (size_t i = 0; i < b->count; i++)
        layout->swatched |= b->rows[i].has_swatch;
    layout->label_offset = layout->swatched ? 22 : 8;
    if (b->has_title) {
        cui_size size =
            measure(user, b->title, 11, (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
        if (!isfinite(size.width) || !isfinite(size.height) || size.width < 0 || size.height < 0)
            return false;
        layout->width = fmaxf(layout->width, size.width + 16);
    }
    for (size_t i = 0; i < b->count; i++) {
        cui_size label = measure(user, b->rows[i].label, 11, (cui_text_style){0});
        cui_size value = measure(user, b->rows[i].value, 11, (cui_text_style){0});
        if (!isfinite(label.width) || !isfinite(label.height) || label.width < 0 ||
            label.height < 0 || !isfinite(value.width) || !isfinite(value.height) ||
            value.width < 0 || value.height < 0)
            return false;
        layout->value_width[i] = value.width;
        layout->width =
            fmaxf(layout->width, layout->label_offset + label.width + 12 + value.width + 8);
    }
    return layout->width <= 16384;
}
static cui_rect chart_tooltip_placement(cui_rect bounds, const cui_chart_state *state,
                                        const cui_chart_tooltip_style *style,
                                        const chart_tooltip_layout *layout) {
    if (style->appearance == CUI_CHART_TOOLTIP_BARE)
        return bounds;
    float cx = state->tooltip_cursor_valid ? state->tooltip_cursor_x : 0;
    float cy = state->tooltip_cursor_valid ? state->tooltip_cursor_y : 0;
    return (cui_rect){bounds.x + (cx < bounds.w / 2 ? cx + style->cursor_gap
                                                    : cx - style->cursor_gap - layout->width),
                      bounds.y + (cy < bounds.h / 2 ? cy + style->cursor_gap
                                                    : cy - style->cursor_gap - layout->height),
                      layout->width, layout->height};
}
/* Retain ring_color as the override for the canonical source ring. Custom
 * layers with other geometry use their own colors; count0 uses legacy ring. */
static cui_drop_shadow chart_tooltip_shadow(const cui_chart_tooltip_style *style, size_t index) {
    cui_drop_shadow layer = style->shadow_count
                                ? style->shadows[index]
                                : (cui_drop_shadow){.spread = 1, .color = style->ring_color};
    if (layer.sigma == 0 && layer.spread == 1 && layer.offset_x == 0 && layer.offset_y == 0)
        layer.color = style->ring_color;
    return layer;
}
static bool chart_tooltip_emit_styled(cui_prepaint_writer *writer,
                                      const cui_chart_tooltip_style *style, cui_rect rect,
                                      float alpha, bool deferred,
                                      const cui_chart_tooltip_builder *b,
                                      const chart_tooltip_layout *layout) {
    bool bare = style->appearance == CUI_CHART_TOOLTIP_BARE;
    float pad = bare ? 0 : style->padding;
    if (!bare) {
        size_t count = style->shadow_count ? style->shadow_count : 1;
        for (size_t i = 0; i < count; i++) {
            cui_drop_shadow layer = chart_tooltip_shadow(style, i);
            layer.color = chart_alpha(layer.color, alpha);
            cui_drop_shadow_paint shadow = {
                .caster = rect,
                .radii = {style->radius, style->radius, style->radius, style->radius},
                .layer = layer};
            if (!cui_prepaint_drop_shadow(writer, &shadow, deferred))
                return false;
        }
    }
    if (!bare && !chart_emit(writer,
                             (cui_draw_command){.type = CUI_DRAW_RECT,
                                                .bounds = rect,
                                                .radius = style->radius,
                                                .color = chart_alpha(style->background, alpha)},
                             deferred))
        return false;
    float row_y = rect.y + pad;
    if (b->has_title) {
        if (!chart_emit(writer,
                        (cui_draw_command){
                            .type = CUI_DRAW_TEXT,
                            .bounds = {rect.x + pad,
                                       row_y + (style->line_height - layout->title_height) / 2,
                                       rect.w - 2 * pad, style->line_height},
                            .font_size = style->font_size,
                            .text_style = {.weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                            .text = b->title,
                            .color = chart_alpha(style->foreground, alpha)},
                        deferred))
            return false;
        row_y += style->line_height + style->row_gap;
    }
    for (size_t i = 0; i < b->count; i++) {
        const cui_chart_tooltip_row *row = &b->rows[i];
        float text_y = row_y + (layout->row_height - style->line_height) / 2;
        if (row->has_swatch &&
            !chart_emit(
                writer,
                (cui_draw_command){.type = CUI_DRAW_RECT,
                                   .bounds = {rect.x + pad,
                                              row_y + (layout->row_height - style->swatch_size) / 2,
                                              style->swatch_size, style->swatch_size},
                                   .radius = style->swatch_radius,
                                   .color = chart_alpha(row->swatch, alpha)},
                deferred))
            return false;
        if (!chart_emit(writer,
                        (cui_draw_command){
                            .type = CUI_DRAW_TEXT,
                            .bounds = {rect.x + layout->label_offset,
                                       text_y + (style->line_height - layout->label_height[i]) / 2,
                                       rect.w - layout->label_offset - pad, style->line_height},
                            .font_size = style->font_size,
                            .text = row->label,
                            .color = chart_alpha(style->muted_foreground, alpha)},
                        deferred) ||
            !chart_emit(
                writer,
                (cui_draw_command){
                    .type = CUI_DRAW_TEXT,
                    .bounds = {rect.x + rect.w - pad - layout->value_width[i],
                               text_y + (style->line_height - layout->value_height[i]) / 2,
                               layout->value_width[i], style->line_height},
                    .font_size = style->font_size,
                    .text = row->value,
                    .color = chart_alpha(
                        row->has_value_color ? row->value_color : style->foreground, alpha)},
                deferred))
            return false;
        row_y += layout->row_height + style->row_gap;
    }
    return true;
}
bool cui_chart_tooltip_emit_clamped_internal(cui_prepaint_writer *writer,
                                             const cui_chart_tooltip_builder *builder,
                                             const cui_chart_tooltip_style *style, cui_rect clip,
                                             float x, float y) {
    if (builder->failed)
        return false;
    if (!builder->has_title && !builder->count)
        return true;
    chart_tooltip_layout layout;
    if (!chart_tooltip_measure(builder, chart_tooltip_measure_paint, writer, &layout, style, NULL))
        return false;
    if (layout.width > clip.w || layout.height > clip.h)
        return true;
    float left = fmaxf(clip.x, fminf(x - layout.width / 2, clip.x + clip.w - layout.width));
    float top = y - layout.height - style->cursor_gap;
    if (top < clip.y)
        top = y + style->cursor_gap;
    top = fmaxf(clip.y, fminf(top, clip.y + clip.h - layout.height));
    return chart_tooltip_emit_styled(writer, style,
                                     (cui_rect){left, top, layout.width, layout.height}, 1, false,
                                     builder, &layout);
}
static void chart_tooltip_text_box(cui_context *ui, cui_id id, cui_rect rect, cui_str text,
                                   cui_color color, const cui_chart_tooltip_style *style,
                                   bool title) {
    cui_begin_absolute_box(
        ui, id,
        (cui_box){.width = rect.w, .height = rect.h, .fixed_width = true, .fixed_height = true},
        rect);
    cui_text_ex(
        ui, text, style->font_size, color, style->line_height,
        (cui_text_style){.weight = title ? CUI_TEXT_WEIGHT_SEMIBOLD : CUI_TEXT_WEIGHT_NORMAL});
    cui_end_box(ui);
}
static void chart_tooltip_compose_styled(cui_context *ui, cui_id id, const cui_chart_state *state,
                                         const cui_chart_options *o, float w, float h,
                                         const cui_chart_tooltip_builder *b,
                                         const chart_tooltip_layout *layout) {
    const cui_chart_tooltip_style *style = o->tooltip_style;
    bool bare = style->appearance == CUI_CHART_TOOLTIP_BARE;
    float pad = bare ? 0 : style->padding;
    cui_rect rect = chart_tooltip_placement((cui_rect){state->bounds.x, state->bounds.y, w, h},
                                            state, style, layout);
    cui_begin_portal(ui, id ^ UINT64_C(0xd8a736411cb50000),
                     (cui_box){.width = rect.w,
                               .height = rect.h,
                               .fixed_width = true,
                               .fixed_height = true,
                               .radius = bare ? 0 : style->radius,
                               .background = bare ? (cui_color){0} : style->background,
                               .custom_opacity = true,
                               .opacity = state->tooltip_focus},
                     rect, 120);
    if (!bare) {
        cui_drop_shadow layers[CUI_DROP_SHADOW_MAX];
        size_t count = style->shadow_count ? style->shadow_count : 1;
        for (size_t i = 0; i < count; i++)
            layers[i] = chart_tooltip_shadow(style, i);
        if (!cui_set_drop_shadows(
                ui, layers, count,
                (cui_corner_radii){style->radius, style->radius, style->radius, style->radius})) {
            cui_end_box(ui);
            return;
        }
    }
    if (o->tooltip_content) {
        cui_begin_absolute_box(ui, id ^ UINT64_C(0x6c712ab004e9b669),
                               (cui_box){.width = rect.w - 2 * pad,
                                         .height = rect.h - 2 * pad,
                                         .fixed_width = true,
                                         .fixed_height = true},
                               (cui_rect){pad, pad, rect.w - 2 * pad, rect.h - 2 * pad});
        o->tooltip_content(ui, id, state->tooltip_visual_index,
                           &o->data[state->tooltip_visual_index], o->tooltip_user);
        cui_end_box(ui);
        cui_end_box(ui);
        return;
    }
    float row_y = pad;
    if (b->has_title) {
        chart_tooltip_text_box(ui, id ^ UINT64_C(0x31ded050691f0000),
                               (cui_rect){pad, row_y, rect.w - 2 * pad, style->line_height},
                               b->title, style->foreground, style, true);
        row_y += style->line_height + style->row_gap;
    }
    for (size_t i = 0; i < b->count; i++) {
        const cui_chart_tooltip_row *row = &b->rows[i];
        float text_y = row_y + (layout->row_height - style->line_height) / 2;
        if (row->has_swatch) {
            cui_begin_absolute_box(ui, id ^ (UINT64_C(0x44a55e948c7f0000) + i),
                                   (cui_box){.width = style->swatch_size,
                                             .height = style->swatch_size,
                                             .fixed_width = true,
                                             .fixed_height = true,
                                             .radius = style->swatch_radius,
                                             .background = row->swatch},
                                   (cui_rect){pad,
                                              row_y + (layout->row_height - style->swatch_size) / 2,
                                              style->swatch_size, style->swatch_size});
            cui_end_box(ui);
        }
        chart_tooltip_text_box(ui, id ^ (UINT64_C(0xb48d186a501e6b77) + i),
                               (cui_rect){layout->label_offset, text_y,
                                          rect.w - layout->label_offset - pad, style->line_height},
                               row->label, style->muted_foreground, style, false);
        chart_tooltip_text_box(
            ui, id ^ (UINT64_C(0x23d40cb791a60000) + i),
            (cui_rect){rect.w - pad - layout->value_width[i], text_y, layout->value_width[i],
                       style->line_height},
            row->value, row->has_value_color ? row->value_color : style->foreground, style, false);
        row_y += layout->row_height + style->row_gap;
    }
    cui_end_box(ui);
}
static bool chart_tooltip_emit(const cui_prepaint_info *info, cui_prepaint_writer *writer,
                               const cui_chart_state *state, const cui_chart_options *o,
                               const cui_chart_tooltip_builder *b,
                               const chart_tooltip_layout *layout) {
    if (o->tooltip_style)
        return chart_tooltip_emit_styled(
            writer, o->tooltip_style,
            chart_tooltip_placement(info->bounds, state, o->tooltip_style, layout),
            state->tooltip_focus, true, b, layout);
    float cx = state->tooltip_cursor_valid ? state->tooltip_cursor_x : 0;
    float cy = state->tooltip_cursor_valid ? state->tooltip_cursor_y : 0;
    float x = info->bounds.x + (cx < info->bounds.w / 2 ? cx + 8 : cx - 8 - layout->width);
    float y = info->bounds.y + (cy < info->bounds.h / 2 ? cy + 8 : cy - 8 - layout->height);
    float alpha = state->tooltip_focus;
    if (!chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_RECT,
                                       .bounds = {x, y, layout->width, layout->height},
                                       .radius = 4,
                                       .color = chart_alpha(o->background, alpha)},
                    true) ||
        !chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_BORDER,
                                       .bounds = {x, y, layout->width, layout->height},
                                       .radius = 4,
                                       .stroke = 1,
                                       .color = chart_alpha(o->grid, alpha)},
                    true))
        return false;
    float row_y = y + 8;
    if (b->has_title) {
        if (!chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_TEXT,
                                           .bounds = {x + 8, row_y, layout->width - 16, 14},
                                           .font_size = 11,
                                           .text_style = {.weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                           .text = b->title,
                                           .color = chart_alpha(o->foreground, alpha)},
                        true))
            return false;
        row_y += 18;
    }
    for (size_t i = 0; i < b->count; i++) {
        const cui_chart_tooltip_row *row = &b->rows[i];
        if (row->has_swatch &&
            !chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_RECT,
                                           .bounds = {x + 8, row_y + 3, 8, 8},
                                           .radius = 4,
                                           .color = chart_alpha(row->swatch, alpha)},
                        true))
            return false;
        if (!chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_TEXT,
                                           .bounds = {x + layout->label_offset, row_y,
                                                      layout->width - layout->label_offset - 8, 16},
                                           .font_size = 11,
                                           .text = row->label,
                                           .color = chart_alpha(o->foreground, alpha * .7f)},
                        true) ||
            !chart_emit(writer,
                        (cui_draw_command){
                            .type = CUI_DRAW_TEXT,
                            .bounds = {x + layout->width - 8 - layout->value_width[i], row_y,
                                       layout->value_width[i], 16},
                            .font_size = 11,
                            .text = row->value,
                            .color = chart_alpha(
                                row->has_value_color ? row->value_color : o->foreground, alpha)},
                        true))
            return false;
        row_y += 16;
    }
    return true;
}
static void chart_tooltip_compose(cui_context *ui, cui_id id, const cui_chart_state *state,
                                  const cui_chart_options *o, float w, float h,
                                  const cui_chart_tooltip_builder *b,
                                  const chart_tooltip_layout *layout) {
    if (o->tooltip_style) {
        chart_tooltip_compose_styled(ui, id, state, o, w, h, b, layout);
        return;
    }
    float cx = state->tooltip_cursor_valid ? state->tooltip_cursor_x : 0;
    float cy = state->tooltip_cursor_valid ? state->tooltip_cursor_y : 0;
    float x = cx < w / 2 ? cx + 8 : cx - 8 - layout->width;
    float y = cy < h / 2 ? cy + 8 : cy - 8 - layout->height;
    cui_begin_portal(ui, id ^ UINT64_C(0xd8a736411cb50000),
                     (cui_box){.width = layout->width,
                               .height = layout->height,
                               .fixed_width = true,
                               .fixed_height = true,
                               .radius = 4,
                               .background = o->background,
                               .border = o->grid,
                               .border_width = 1,
                               .custom_opacity = true,
                               .opacity = state->tooltip_focus},
                     (cui_rect){x, y, layout->width, layout->height}, 120);
    float row_y = 8;
    if (b->has_title) {
        cui_begin_absolute_box(ui, id ^ UINT64_C(0x31ded050691f0000),
                               (cui_box){.width = layout->width - 16,
                                         .height = 14,
                                         .fixed_width = true,
                                         .fixed_height = true},
                               (cui_rect){8, row_y, layout->width - 16, 14});
        cui_text_ex(ui, b->title, 11, o->foreground, 0,
                    (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
        cui_end_box(ui);
        row_y += 18;
    }
    for (size_t i = 0; i < b->count; i++) {
        const cui_chart_tooltip_row *row = &b->rows[i];
        if (row->has_swatch) {
            cui_begin_absolute_box(ui, id ^ (UINT64_C(0x44a55e948c7f0000) + i),
                                   (cui_box){.width = 8,
                                             .height = 8,
                                             .fixed_width = true,
                                             .fixed_height = true,
                                             .radius = 4,
                                             .background = row->swatch},
                                   (cui_rect){8, row_y + 3, 8, 8});
            cui_end_box(ui);
        }
        cui_begin_absolute_box(
            ui, id ^ (UINT64_C(0xb48d186a501e6b77) + i),
            (cui_box){.width = layout->width - layout->label_offset - 8,
                      .height = 16,
                      .fixed_width = true,
                      .fixed_height = true},
            (cui_rect){layout->label_offset, row_y, layout->width - layout->label_offset - 8, 16});
        cui_color muted = o->foreground;
        muted.a = (unsigned char)lroundf(muted.a * .7f);
        cui_text(ui, row->label, 11, muted);
        cui_end_box(ui);
        cui_begin_absolute_box(ui, id ^ (UINT64_C(0x23d40cb791a60000) + i),
                               (cui_box){.width = layout->value_width[i],
                                         .height = 16,
                                         .fixed_width = true,
                                         .fixed_height = true},
                               (cui_rect){layout->width - 8 - layout->value_width[i], row_y,
                                          layout->value_width[i], 16});
        cui_text(ui, row->value, 11, row->has_value_color ? row->value_color : o->foreground);
        cui_end_box(ui);
        row_y += 16;
    }
    cui_end_box(ui);
}
static bool chart_paint_tooltip(const cui_prepaint_info *info, cui_prepaint_writer *writer,
                                const cui_chart_state *state, const cui_chart_options *o,
                                cui_str name) {
    if (o->noninteractive || state->tooltip_visual_index >= o->count || state->tooltip_focus <= 0 ||
        !info->modal_allowed || info->inert)
        return true;
    if (o->tooltip_build || o->tooltip_style) {
        cui_chart_tooltip_builder builder = {0};
        chart_tooltip_layout layout;
        return chart_tooltip_collect(state, o, name, &builder) &&
               chart_tooltip_measure(&builder, chart_tooltip_measure_paint, writer, &layout,
                                     o->tooltip_style,
                                     &(cui_size){info->bounds.w, info->bounds.h}) &&
               chart_tooltip_emit(info, writer, state, o, &builder, &layout);
    }
    float w = info->bounds.w, h = info->bounds.h;
    size_t tooltip_index = state->tooltip_visual_index;
    const cui_chart_datum *datum = &o->data[tooltip_index];
    cui_str title = {0};
    char row_text[8][52] = {{0}};
    size_t row_length[8] = {0}, row_count = 0;
    cui_color row_color[8] = {{0}};
    cui_str row_label[8] = {{0}};
    cui_color row_swatch[8] = {{0}};
    float tooltip_width = 150;
    if (!o->tooltip_content) {
        title = o->tooltip_title ? o->tooltip_title(datum, tooltip_index, o->tooltip_user)
                                 : chart_tooltip_fallback_title(o, datum);
        if (title.data && title.length)
            tooltip_width =
                fmaxf(tooltip_width,
                      cui_prepaint_measure(writer, title, 11,
                                           (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD})
                              .width +
                          16);
        size_t rows = o->kind == CUI_CHART_CANDLESTICK ? 4 : o->extra_series_count + 1;
        for (size_t series = 0; series < rows; series++) {
            double number =
                o->kind == CUI_CHART_SANKEY ? state->tooltip_visual_value : datum->value;
            if (o->kind != CUI_CHART_CANDLESTICK && series)
                number = o->extra_series[series - 1].values[tooltip_index];
            if (o->kind == CUI_CHART_CANDLESTICK)
                number = series == 0   ? datum->open
                         : series == 1 ? datum->high
                         : series == 2 ? datum->low
                                       : datum->close;
            char value[48];
            cui_str formatted;
            double pie_share = 0;
            if (o->kind == CUI_CHART_PIE &&
                (o->pie_tooltip_value || (!o->tooltip_value && !o->tooltip_format))) {
                long double total = 0;
                for (size_t part = 0; part < o->count; part++)
                    total += fmax(0, o->data[part].value);
                pie_share = total > 0 ? (double)((long double)number / total * 100) : 0;
            }
            if (o->kind == CUI_CHART_PIE && o->pie_tooltip_value) {
                size_t written = o->pie_tooltip_value(datum, tooltip_index, number, pie_share,
                                                      value, sizeof value, o->tooltip_user);
                formatted = (cui_str){value, written < sizeof value ? written : sizeof value - 1};
            } else if (o->tooltip_value) {
                size_t written = o->tooltip_value(datum, tooltip_index, series, number, value,
                                                  sizeof value, o->tooltip_user);
                formatted = (cui_str){value, written < sizeof value ? written : sizeof value - 1};
            } else if (o->kind == CUI_CHART_PIE && !o->tooltip_format) {
                char raw_value[32];
                cui_str raw = cui_chart_number(raw_value, sizeof raw_value, number, NULL, NULL);
                int written = snprintf(value, sizeof value, "%.*s (%.1f%%)", (int)raw.length,
                                       raw.data, pie_share);
                formatted = (cui_str){value, written <= 0                     ? 0
                                             : (size_t)written < sizeof value ? (size_t)written
                                                                              : sizeof value - 1};
            } else
                formatted = cui_chart_number(value, sizeof value, number,
                                             o->tooltip_format             ? o->tooltip_format
                                             : o->kind == CUI_CHART_SANKEY ? o->sankey_value_format
                                                                           : NULL,
                                             o->format_user);
            memcpy(row_text[row_count], formatted.data, formatted.length);
            row_length[row_count] = formatted.length;
            if (o->kind == CUI_CHART_CANDLESTICK) {
                static const cui_str candle_labels[] = {
                    {"Open", 4}, {"High", 4}, {"Low", 3}, {"Close", 5}};
                row_label[row_count] = candle_labels[series];
                row_swatch[row_count] = datum->close > datum->open ? o->bullish : o->bearish;
            } else if (o->kind == CUI_CHART_PIE) {
                row_label[row_count] = name;
                row_swatch[row_count] =
                    datum->color.a ? datum->color : o->series[tooltip_index % 8];
            } else if (o->kind == CUI_CHART_SANKEY) {
                row_swatch[row_count] =
                    datum->color.a ? datum->color : o->series[tooltip_index % 8];
            } else if (o->kind == CUI_CHART_BAR) {
                row_label[row_count] = name;
                row_swatch[row_count] = o->bar_gradient_start.a ? o->bar_gradient_start
                                        : datum->color.a        ? datum->color
                                                                : o->series[0];
            } else {
                row_label[row_count] = series ? o->extra_series[series - 1].name : name;
                row_swatch[row_count] = series && o->extra_series[series - 1].color.a
                                            ? o->extra_series[series - 1].color
                                            : o->series[series % 8];
            }
            if (o->tooltip_label)
                row_label[row_count] =
                    o->tooltip_label(datum, tooltip_index, series, o->tooltip_user);
            if (row_label[row_count].length && !row_label[row_count].data)
                row_label[row_count] = (cui_str){0};
            row_color[row_count] = o->foreground;
            if (o->tooltip_value_color)
                row_color[row_count] =
                    o->tooltip_value_color(datum, tooltip_index, series, number, o->tooltip_user);
            if (!row_swatch[row_count].a)
                row_swatch[row_count] = o->foreground;
            float label_width =
                cui_prepaint_measure(writer, row_label[row_count], 11, (cui_text_style){0}).width;
            float value_width =
                cui_prepaint_measure(writer, (cui_str){row_text[row_count], row_length[row_count]},
                                     11, (cui_text_style){0})
                    .width;
            tooltip_width = fmaxf(tooltip_width, 16 + 8 + 6 + label_width + 12 + value_width);
            row_count++;
        }
    }
    float tooltip_height = o->tooltip_content
                               ? 64
                               : 16 + (title.length && title.data ? 18 : 0) + 16 * (float)row_count;
    float cx = state->tooltip_cursor_valid ? state->tooltip_cursor_x : 0;
    float cy = state->tooltip_cursor_valid ? state->tooltip_cursor_y : 0;
    float x = info->bounds.x + (cx < w / 2 ? cx + 8 : cx - 8 - tooltip_width);
    float y = info->bounds.y + (cy < h / 2 ? cy + 8 : cy - 8 - tooltip_height);
    float alpha = state->tooltip_focus;
    if (!chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_RECT,
                                       .bounds = {x, y, tooltip_width, tooltip_height},
                                       .radius = 4,
                                       .color = chart_alpha(o->background, alpha)},
                    true) ||
        !chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_BORDER,
                                       .bounds = {x, y, tooltip_width, tooltip_height},
                                       .radius = 4,
                                       .stroke = 1,
                                       .color = chart_alpha(o->grid, alpha)},
                    true))
        return false;
    float row_y = y + 8;
    if (title.length && title.data) {
        if (!chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_TEXT,
                                           .bounds = {x + 8, row_y, tooltip_width - 16, 14},
                                           .font_size = 11,
                                           .text_style = {.weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                           .text = title,
                                           .color = chart_alpha(o->foreground, alpha)},
                        true))
            return false;
        row_y += 18;
    }
    for (size_t i = 0; i < row_count; i++) {
        cui_str text = {row_text[i], row_length[i]};
        float vw = cui_prepaint_measure(writer, text, 11, (cui_text_style){0}).width;
        if (!chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_RECT,
                                           .bounds = {x + 8, row_y + 3, 8, 8},
                                           .radius = 4,
                                           .color = chart_alpha(row_swatch[i], alpha)},
                        true) ||
            !chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_TEXT,
                                           .bounds = {x + 22, row_y, tooltip_width - 30, 16},
                                           .font_size = 11,
                                           .text = row_label[i],
                                           .color = chart_alpha(o->foreground, alpha * .7f)},
                        true) ||
            !chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_TEXT,
                                           .bounds = {x + tooltip_width - 8 - vw, row_y, vw, 16},
                                           .font_size = 11,
                                           .text = text,
                                           .color = chart_alpha(row_color[i], alpha)},
                        true))
            return false;
        row_y += 16;
    }
    return true;
}
static bool chart_paint_dot(cui_prepaint_writer *writer, float x, float y, cui_color dot,
                            cui_color background, float progress) {
    float halo = 20 * progress;
    return chart_emit(writer,
                      (cui_draw_command){.type = CUI_DRAW_RECT,
                                         .bounds = {x - halo / 2, y - halo / 2, halo, halo},
                                         .radius = halo / 2,
                                         .color = chart_alpha(dot, .2f * progress)},
                      false) &&
           chart_emit(writer,
                      (cui_draw_command){.type = CUI_DRAW_RECT,
                                         .bounds = {x - 4, y - 4, 8, 8},
                                         .radius = 4,
                                         .color = chart_alpha(dot, progress)},
                      false) &&
           chart_emit(writer,
                      (cui_draw_command){.type = CUI_DRAW_BORDER,
                                         .bounds = {x - 4, y - 4, 8, 8},
                                         .radius = 4,
                                         .stroke = 1,
                                         .color = chart_alpha(background, progress)},
                      false);
}
typedef struct {
    cui_chart_options options;
    cui_chart_tooltip_style tooltip_style;
    bool has_tooltip_style;
    cui_chart_state *state;
    size_t name_length;
    const cui_chart_focus_readout *readout;
    bool *tooltip_failed;
    cui_chart_frame_geometry geometry;
    cui_control_label_type caption_type;
    bool reduced;
} chart_prepaint_payload;
static bool chart_paint_focus(cui_prepaint_writer *writer, cui_rect bounds,
                              const cui_chart_options *options,
                              const cui_chart_focus_readout *readout) {
    if (!readout || !readout->visible || bounds.w < 2 || bounds.h < 2)
        return true;
    if (!chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_BORDER,
                                       .bounds = bounds,
                                       .stroke = fminf(2, fminf(bounds.w, bounds.h) / 2),
                                       .color = readout->outline},
                    false))
        return false;
    if (bounds.w < 20 || bounds.h < 32)
        return true;
    float font = 12;
    cui_size measured = cui_prepaint_measure(writer, readout->text, font, (cui_text_style){0});
    float width = fminf(bounds.w - 12, measured.width + 12);
    cui_rect badge = {bounds.x + 6, bounds.y + 6, width, 22};
    return chart_emit(writer,
                      (cui_draw_command){.type = CUI_DRAW_RECT,
                                         .bounds = badge,
                                         .radius = 4,
                                         .color = options->background},
                      false) &&
           chart_emit(writer,
                      (cui_draw_command){.type = CUI_DRAW_TEXT,
                                         .bounds = {badge.x + 6, badge.y + 4, width - 6, 14},
                                         .font_size = font,
                                         .text = readout->text,
                                         .color = options->foreground},
                      false);
}
static cui_color chart_pie_caption_color(const cui_chart_options *o, float reveal) {
    const cui_color color = o->pie_label_color.a ? o->pie_label_color
                            : o->foreground.a    ? o->foreground
                                                 : (cui_color){32, 32, 32, 255};
    return chart_alpha(color, fmaxf(0, fminf(1, (reveal - .7f) / .3f)));
}

static cui_rect chart_pie_caption_bounds(const cui_chart_options *o,
                                         const cui_chart_pie_label *label, cui_rect plot,
                                         float width, float line_height) {
    const float edge = label->text_x * (plot.w / o->width);
    const float available = label->right ? plot.w - edge : edge;
    width = fmaxf(0, fminf(width, available - CUI_CHART_PIE_CAPTION_PADDING));
    return (cui_rect){plot.x + (label->right ? edge : edge - width),
                      plot.y + label->text_y * (plot.h / o->height), width, line_height};
}

typedef struct {
    cui_prepaint_writer *writer;
    cui_control_label_type type;
} chart_caption_ellipsis;

static float chart_caption_prepaint_width(void *user, cui_str text) {
    const chart_caption_ellipsis *m = user;
    return cui_prepaint_measure(m->writer, text, m->type.size, m->type.style).width;
}

static bool chart_emit_pie_captions(cui_prepaint_writer *writer, const cui_chart_options *o,
                                    cui_rect bounds, cui_chart_pie_typography geometry,
                                    cui_control_label_type type, float reveal) {
    const cui_color color = chart_pie_caption_color(o, reveal);
    if (!color.a || geometry.line_height <= 0)
        return true;
    cui_chart_pie_label labels[256];
    if (cui_chart_pie_labels_internal(o, labels, 256, geometry) != CUI_PLOT_OK)
        return true;
    chart_caption_ellipsis measurement = {writer, type};
    const cui_str ellipsis = cui_string("…");
    for (size_t i = 0; i < o->count; ++i) {
        const cui_chart_pie_label *label = &labels[i];
        if (!label->visible)
            continue;
        const float natural = chart_caption_prepaint_width(&measurement, label->text);
        cui_rect box = chart_pie_caption_bounds(o, label, bounds, natural, geometry.line_height);
        const cui_ellipsis_fit fit = cui_text_fit_ellipsis(
            label->text, box.w, natural, ellipsis, chart_caption_prepaint_width, &measurement);
        cui_draw_command command = {.type = CUI_DRAW_TEXT,
                                    .color = color,
                                    .font_size = type.size,
                                    .text_style = type.style,
                                    .bounds = box,
                                    .text = {label->text.data, fit.prefix}};
        command.bounds.w = fit.prefix_width;
        if (!label->right)
            command.bounds.x += box.w - fit.prefix_width - fit.tail_width;
        if (fit.prefix && !chart_emit(writer, command, false))
            return false;
        if (fit.show_tail) {
            command.text = ellipsis;
            command.bounds.x += fit.prefix_width;
            command.bounds.w = fit.tail_width;
            if (!chart_emit(writer, command, false))
                return false;
        }
    }
    return true;
}
static size_t chart_pie_caption_budget(const cui_chart_options *o, float height,
                                       cui_chart_pie_typography geometry) {
    const float fits = 2 * floorf(height / (geometry.line_height + CUI_CHART_PIE_CAPTION_PADDING));
    return 2 * (size_t)fminf(o->count, fits);
}

typedef struct {
    cui_chart_options options;
    cui_chart_pie_typography geometry;
    cui_control_label_type type;
    float reveal;
} chart_pie_caption_paint;

static bool chart_pie_caption_prepaint(const cui_prepaint_info *info, const void *data,
                                       cui_prepaint_writer *writer) {
    const chart_pie_caption_paint *p = data;
    return chart_emit_pie_captions(writer, &p->options, info->bounds, p->geometry, p->type,
                                   p->reveal);
}

static bool chart_prepaint(const cui_prepaint_info *info, const void *data,
                           cui_prepaint_writer *writer) {
    const chart_prepaint_payload *p = data;
    cui_str name = {(const char *)(p + 1), p->name_length};
    cui_chart_options o = p->options;
    o.tooltip_style = p->has_tooltip_style ? &p->tooltip_style : NULL;
    cui_chart_state next = *p->state;
    if (next.motion_active != o.custom_motion ||
        (o.custom_motion && (next.motion_data != o.data || next.motion_count != o.count ||
                             next.motion_kind != o.kind))) {
        chart_motion_reset(&next);
        next.motion_active = o.custom_motion;
        next.motion_data = o.data;
        next.motion_count = o.count;
        next.motion_kind = o.kind;
    }
    chart_paint_clock clock = {info->frame_time, info->frame_delta, p->reduced, writer, NULL};
    next.bounds = info->bounds;
    o.logical_width = info->bounds.w;
    o.logical_height = info->bounds.h;
    const float inset = p->geometry.insets.category;
    if (!o.reveal_enabled) {
        bool restart = !next.appear_started || next.active_appear_key != o.appear_key;
        double started = restart ? info->frame_time : next.appear_started_at;
        double delay = o.custom_motion ? o.motion.appear.delay : 0;
        double duration = chart_appear_duration(&o);
        double t =
            duration == 0 ? 1 : fmax(0, fmin(1, (info->frame_time - started - delay) / duration));
        if (o.disable_appear || o.reduced_motion || p->reduced)
            t = 1;
        double sampled = 1 - pow(1 - t, 4);
        if (o.custom_motion && cui_plot_motion_sample(&o.motion.appear, t, &sampled) != CUI_PLOT_OK)
            return false;
        cui_chart_options frame = o;
        frame.reveal_enabled = true;
        frame.reveal_progress = (float)fmax(0, fmin(1, sampled));
        if (cui_chart_render_internal(&next, &frame, p->geometry) != CUI_PLOT_OK)
            return false;
        next.appear_started = true;
        next.appear_started_at = started;
        next.active_appear_key = o.appear_key;
        if (t < 1)
            chart_request(&clock);
    }
    (void)cui_chart_update_hover_internal(
        &next, &o,
        info->pointer_valid && info->pointer_visible ? info->pointer_x - info->bounds.x : NAN,
        info->pointer_valid && info->pointer_visible ? info->pointer_y - info->bounds.y : NAN,
        p->geometry.insets);
    if (!chart_paint_update(&clock, &next, &o, info->bounds.w, info->bounds.h, true, p->geometry))
        return false;
    cui_chart_options frame = o;
    if (!frame.reveal_enabled) {
        frame.reveal_enabled = true;
        frame.reveal_progress = next.rendered_reveal_progress;
    }
    if (cui_chart_render_internal(&next, &frame, p->geometry) != CUI_PLOT_OK)
        return false;
    if (!chart_emit(writer,
                    (cui_draw_command){.type = CUI_DRAW_IMAGE,
                                       .bounds = info->bounds,
                                       .bitmap = {.bitmap = {next.pixels, o.width, o.height,
                                                             (size_t)o.width * 4, next.revision},
                                                  .opacity = 1}},
                    false))
        return false;
    if (!chart_emit_pie_captions(writer, &o, info->bounds, p->geometry.pie, p->caption_type,
                                 next.rendered_reveal_progress))
        return false;
    if ((o.kind == CUI_CHART_LINE || o.kind == CUI_CHART_AREA) && next.hover_visual_started &&
        next.tooltip_focus > 0) {
        const float bottom = cui_chart_point_layout_internal(&o, inset).category_baseline *
                             info->bounds.h / o.height;
        cui_color color =
            chart_alpha(o.grid.a ? o.grid : (cui_color){120, 120, 120, 150}, next.tooltip_focus);
        for (float y = 0; y < bottom; y += 6)
            if (!chart_emit(
                    writer,
                    (cui_draw_command){.type = CUI_DRAW_RECT,
                                       .bounds = {info->bounds.x + next.hover_x, info->bounds.y + y,
                                                  1, fminf(4, bottom - y)},
                                       .color = color},
                    false))
                return false;
        for (size_t i = 0; i <= o.extra_series_count; i++) {
            cui_color dot = i ? o.extra_series[i - 1].color : o.series[0];
            if (!dot.a)
                dot = o.series[i].a ? o.series[i] : o.foreground;
            float x = info->bounds.x + next.hover_x, y = info->bounds.y + next.hover_y[i];
            if (!chart_paint_dot(writer, x, y, dot, o.background, next.tooltip_focus))
                return false;
        }
    }
    if ((o.kind == CUI_CHART_BAR || o.kind == CUI_CHART_CANDLESTICK) && next.emphasis_focus > 0 &&
        next.emphasis_visual_index < o.count) {
        cui_rect band =
            chart_banded_emphasis(&o, &next, info->bounds.w, info->bounds.h, p->geometry.insets);
        band.x += info->bounds.x;
        band.y += info->bounds.y;
        if (band.w > 0 && band.h > 0 &&
            !chart_emit(writer,
                        (cui_draw_command){.type = CUI_DRAW_RECT,
                                           .bounds = band,
                                           .color = chart_alpha(o.foreground.a
                                                                    ? o.foreground
                                                                    : (cui_color){32, 32, 32, 255},
                                                                .08f * next.emphasis_focus)},
                        false))
            return false;
    }
    if (o.kind == CUI_CHART_RADAR && next.tooltip_visual_index < o.count && next.tooltip_focus > 0)
        for (size_t i = 0; i <= o.extra_series_count; i++) {
            float x, y;
            if (cui_chart_radar_vertex(&o, next.tooltip_visual_index, i, &x, &y) != CUI_PLOT_OK)
                continue;
            x = info->bounds.x + x * info->bounds.w / o.width;
            y = info->bounds.y + y * info->bounds.h / o.height;
            cui_color dot = i ? o.extra_series[i - 1].color : o.series[0];
            if (!dot.a)
                dot = o.series[i].a ? o.series[i] : o.foreground;
            if (!chart_paint_dot(writer, x, y, dot, o.background, next.tooltip_focus))
                return false;
        }
    if (!info->inert && info->modal_allowed &&
        !chart_paint_focus(writer, info->bounds, &o, p->readout))
        return false;
    if (!chart_paint_tooltip(info, writer, &next, &o, name)) {
        if (p->tooltip_failed)
            *p->tooltip_failed = true;
        return false;
    }
    *p->state = next;
    return true;
}
static bool chart_caption_inside(cui_rect box, float width, float height) {
    const float epsilon = .001f;
    return box.x >= -epsilon && box.y >= -epsilon && box.x + box.w <= width + epsilon &&
           box.y + box.h <= height + epsilon;
}
static void chart_paint_caption(cui_context *ui, cui_id id, cui_str text, cui_color color,
                                cui_rect box, cui_control_label_type type) {
    cui_begin_absolute_box(ui, id,
                           (cui_box){.width = box.w,
                                     .height = box.h,
                                     .fixed_width = true,
                                     .fixed_height = true,
                                     .align_y = type.size > 0 ? CUI_ALIGN_CENTER : CUI_ALIGN_START},
                           box);
    if (type.size > 0)
        cui_text_line(ui, text, type.size, color, 0, type.style);
    else
        cui_text(ui, text, 10, color);
    cui_end_box(ui);
}
static void chart_paint_fitted_caption(cui_context *ui, cui_id id, cui_str text, cui_color color,
                                       cui_rect box, cui_control_label_type type,
                                       cui_size measured) {
    if (box.w >= measured.width) {
        chart_paint_caption(ui, id, text, color, box, type);
        return;
    }
    cui_begin_absolute_box(ui, id,
                           (cui_box){.width = box.w,
                                     .height = box.h,
                                     .fixed_width = true,
                                     .fixed_height = true,
                                     .align_y = CUI_ALIGN_CENTER,
                                     .clip = true},
                           box);
    (void)cui_text_ellipsis_passive(
        ui, id ^ UINT64_C(0x3091847a65dc0000), text,
        (cui_text_ellipsis_options){
            .width = box.w, .font_size = type.size, .color = color, .text_style = type.style},
        measured.height);
    cui_end_box(ui);
}
static bool chart_radar_caption_box(float w, float h, double raster_radius,
                                    const cui_chart_options *o, double angle, float gap,
                                    cui_size measured, cui_rect *out) {
    const float dx = (float)cos(angle), dy = (float)sin(angle);
    const float x = (float)(w / 2.0 + dx * raster_radius * w / o->width);
    const float y = (float)(h / 2.0 + dy * raster_radius * h / o->height);
    const float height = fmaxf(12, measured.height);
    if (height > h)
        return false;
    if (fabsf(dx) >= fabsf(dy)) {
        const float anchor = x + (dx > 0 ? gap : -gap);
        const float visible = dx > 0 ? w - anchor : anchor;
        const float width = fminf(visible, measured.width);
        if (width < 1)
            return false;
        *out = (cui_rect){dx > 0 ? anchor : anchor - width,
                          fmaxf(0, fminf(h - height, y - height / 2)), width, height};
        return chart_caption_inside(*out, w, h);
    }
    const float space = dy > 0 ? h - y : y;
    const float offset = fminf(gap, space - height);
    if (offset < fminf(2, gap))
        return false;
    const float width = fminf(w, measured.width);
    *out = (cui_rect){fmaxf(0, fminf(w - width, x - width / 2)),
                      dy > 0 ? y + offset : y - offset - height, width, height};
    return width >= 1 && chart_caption_inside(*out, w, h);
}
static bool chart_caption_overlaps(cui_rect box, const cui_rect *placed, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const cui_rect other = placed[i];
        if (box.x < other.x + other.w + 2 && other.x < box.x + box.w + 2 &&
            box.y < other.y + other.h + 2 && other.y < box.y + box.h + 2)
            return true;
    }
    return false;
}
static void chart_radar_captions(cui_context *ui, cui_id id, const cui_chart_options *o, float w,
                                 float h, cui_control_label_type type) {
    if (w < 50 || h < 50)
        return;
    const bool custom = o->radar_label_measure && o->radar_label_paint;
    const double radius = o->radar_outer_radius > 0 ? o->radar_outer_radius : o->height * .4;
    const float gap = o->radar_label_gap > 0 ? o->radar_label_gap : 10;
    const cui_color color = o->radar_label_color.a ? o->radar_label_color : o->foreground;
    cui_rect placed[256];
    size_t placed_count = 0;
    for (size_t i = 0; i < o->count; ++i) {
        const cui_str label = o->data[i].label;
        if (!custom && (!label.length || !label.data))
            continue;
        const cui_size measured =
            custom ? o->radar_label_measure(ui, &o->data[i], i, o->radar_label_user)
                   : chart_caption_measure(ui, label, type);
        if (!isfinite(measured.width) || !isfinite(measured.height) || measured.width <= 0 ||
            measured.height <= 0)
            continue;
        const double angle =
            -3.14159265358979323846 / 2 + 2 * 3.14159265358979323846 * i / o->count;
        const cui_id label_id = id ^ (UINT64_C(0x25a41f7c9d310000) + i);
        if (!custom && type.size > 0) {
            cui_rect box;
            if (!chart_radar_caption_box(w, h, radius, o, angle, gap, measured, &box) ||
                chart_caption_overlaps(box, placed, placed_count))
                continue;
            placed[placed_count++] = box;
            chart_paint_fitted_caption(ui, label_id, label, color, box, type, measured);
            continue;
        }
        const double distance = radius * (double)h / o->height + gap;
        const float x = (float)(w / 2.0 + distance * cos(angle));
        const float y = (float)(h / 2.0 + distance * sin(angle));
        const float width = fmaxf(1, fminf(w, measured.width));
        const float height = custom ? fminf(h, measured.height) : fmaxf(12, measured.height);
        const cui_rect box = {fmaxf(0, fminf(w - width, x - width / 2)),
                              fmaxf(0, fminf(h - height, y - height / 2)), width, height};
        if (!custom) {
            chart_paint_caption(ui, label_id, label, color, box, type);
            continue;
        }
        cui_begin_absolute_box(
            ui, label_id,
            (cui_box){.width = width, .height = height, .fixed_width = true, .fixed_height = true},
            box);
        o->radar_label_paint(ui, id ^ (UINT64_C(0x35a41f7c9d310000) + i), &o->data[i], i,
                             o->radar_label_user);
        cui_end_box(ui);
    }
}
static void chart_series_legend(cui_context *ui, cui_id id, const cui_chart_options *o, float w,
                                float h, cui_control_label_type type, float category_inset) {
    if (o->hide_legend || !o->extra_series_count || w < 100 || h < 40 ||
        (o->kind != CUI_CHART_LINE && o->kind != CUI_CHART_AREA))
        return;
    const float legend_width = w / 2 - 2;
    const float legend_bottom =
        type.size > 0
            ? (float)(cui_chart_point_layout_internal(o, category_inset).category_baseline * h /
                      o->height)
            : 0;
    float y = 2;
    for (size_t i = 0; i < o->extra_series_count; ++i) {
        const cui_str label = o->extra_series[i].name;
        if (!label.length || !label.data)
            continue;
        const cui_color color =
            o->extra_series[i].color.a ? o->extra_series[i].color : o->series[(i + 1) % 8];
        const cui_id label_id = id ^ (UINT64_C(0xe24a05cd17230000) + i);
        if (type.size <= 0) {
            chart_paint_caption(ui, label_id, label, color,
                                (cui_rect){w - 74, 2 + 12 * (float)i, 72, 12}, type);
            continue;
        }
        const cui_size measured = chart_caption_measure(ui, label, type);
        if (!isfinite(measured.width) || !isfinite(measured.height) || measured.width <= 0 ||
            measured.height <= 0)
            continue;
        const float height = fmaxf(12, measured.height),
                    width = fminf(legend_width, measured.width);
        if (y + height > legend_bottom)
            break;
        chart_paint_fitted_caption(ui, label_id, label, color,
                                   (cui_rect){w - width - 2, y, width, height}, type, measured);
        y += height + 2;
    }
}
static bool chart_category_label_rect(cui_context *ui, const cui_chart_options *o, size_t slots,
                                      size_t i, float w, float h, cui_rect *out,
                                      cui_control_label_type type, cui_chart_plot_insets insets) {
    cui_str label = o->data[i].label;
    if (!label.length || !label.data)
        return false;
    bool point_chart = o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA;
    float left = point_chart ? (o->show_y_axis && !o->y_axis_inside
                                    ? (o->value_axis_gutter > 0 ? o->value_axis_gutter : 32)
                                    : 0)
                             : (o->show_y_axis && !o->y_axis_inside
                                    ? (o->value_axis_gutter > 0 ? o->value_axis_gutter : 50)
                                    : 24);
    float right = point_chart ? o->width : o->width - 12;
    float x =
        slots > 1 ? (left + (right - left) * (float)i / (float)(slots - 1)) * w / o->width : w / 2;
    float y = h - 14;
    if (point_chart) {
        const double category_baseline =
            cui_chart_point_layout_internal(o, insets.category).category_baseline;
        if (type.size > 0)
            y = (float)(category_baseline * h / o->height) + 6;
        else if (o->layout_mode == CUI_CHART_LAYOUT_SOURCE_POINT)
            y = (float)((category_baseline + 6) * h / o->height);
    }
    cui_size measured = chart_caption_measure(ui, label, type);
    float box_width = fmaxf(1, measured.width);
    float box_height = fmaxf(12, measured.height);
    if (type.size > 0) {
        if (point_chart && y + box_height > h - 2 + .001f)
            return false;
    }
    float box_x = x - box_width / 2;
    if (point_chart && slots > 1) {
        if (i == 0)
            box_x = x;
        else if (i == slots - 1)
            box_x = x - box_width;
    }
    if (o->kind == CUI_CHART_CANDLESTICK) {
        cui_chart_candle_geometry candle;
        if (cui_chart_candle_bounds_internal(o, i, &candle, insets.category) == CUI_PLOT_OK) {
            x = (float)(candle.wick.x_min * w / o->width);
            box_x = x - box_width / 2;
        }
        if (type.size > 0) {
            const cui_chart_band_layout lane = cui_chart_band_layout_internal(o, insets);
            y = (float)(lane.bottom * h / o->height) + 4;
            if (y + box_height > h - 2 + .001f)
                return false;
        }
    }
    if (o->kind == CUI_CHART_BAR) {
        float band_center;
        if (cui_chart_bar_band_center(o, i, &band_center) == CUI_PLOT_OK) {
            double lo, hi;
            if (!cui_chart_value_domain(o, &lo, &hi))
                return false;
            double zero_fraction;
            cui_plot_scale zero_scale = {CUI_PLOT_LINEAR, lo, hi, 0, 1, true};
            if (cui_plot_map(&zero_scale, 0, &zero_fraction) != CUI_PLOT_OK)
                return false;
            float fraction = (float)zero_fraction;
            if (o->bar_alignment == CUI_CHART_BAR_LEFT || o->bar_alignment == CUI_CHART_BAR_RIGHT) {
                float bar_left, bar_right;
                cui_chart_horizontal_bar_extent(o, &bar_left, &bar_right);
                float baseline = (o->bar_alignment == CUI_CHART_BAR_LEFT
                                      ? bar_left + (bar_right - bar_left) * fraction
                                      : bar_right - (bar_right - bar_left) * fraction) *
                                 w / o->width;
                box_x = o->bar_alignment == CUI_CHART_BAR_LEFT ? baseline - 2 - box_width
                                                               : baseline + 2;
                y = band_center * h / o->height - box_height / 2;
            } else {
                x = band_center * w / o->width;
                box_x = x - box_width / 2;
                const cui_chart_band_layout lane = cui_chart_band_layout_internal(o, insets);
                const float top = (float)(lane.top * h / o->height);
                const float bottom = (float)(lane.bottom * h / o->height);
                const bool top_aligned = o->bar_alignment == CUI_CHART_BAR_TOP;
                if (type.size > 0) {
                    const float value_lane = insets.bar_near * h / o->height;
                    y = top_aligned ? top - value_lane - 4 - box_height : bottom + value_lane + 4;
                    if (y < 2 - .001f || y + box_height > h - 2 + .001f)
                        return false;
                } else {
                    const float baseline = top_aligned ? top + (bottom - top) * fraction
                                                       : bottom - (bottom - top) * fraction;
                    const bool below = (o->data[i].value < 0) == top_aligned;
                    y = baseline + (below ? 2 : -12);
                }
            }
        }
    }
    *out = (cui_rect){box_x, y, box_width, box_height};
    return type.size == 0 || chart_caption_inside(*out, w, h);
}

static bool chart_category_interval(cui_rect box, bool vertical, float extent, float *start,
                                    float *end) {
    *start = vertical ? box.y : box.x;
    *end = *start + (vertical ? box.h : box.w);
    return *start >= 0 && *end <= extent;
}

static void chart_category_labels(cui_context *ui, cui_id id, const cui_chart_options *o, float w,
                                  float h, bool fit, cui_control_label_type type,
                                  cui_chart_plot_insets insets) {
    if (o->hide_axes || o->hide_x_axis || w < 60 || h < 40 || o->kind == CUI_CHART_PIE ||
        o->kind == CUI_CHART_RADAR || o->kind == CUI_CHART_SANKEY || !o->count)
        return;
    const bool point_chart = o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA;
    const size_t slots =
        point_chart ? chart_point_slots(o) : (o->point_count ? o->point_count : o->count);
    fit = fit && !o->custom_x_tick_count && !o->x_tick_count && !o->x_tick_margin;
    const bool vertical = o->kind == CUI_CHART_BAR && (o->bar_alignment == CUI_CHART_BAR_LEFT ||
                                                       o->bar_alignment == CUI_CHART_BAR_RIGHT);
    const float extent = vertical ? h : w;
    const float gap = 4;
    float previous = -gap, last_start = 0, last_end;
    const size_t last = o->count - 1;
    cui_rect last_box;
    bool have_last_box =
        fit && last && chart_category_label_rect(ui, o, slots, last, w, h, &last_box, type, insets);
    bool reserve_last = have_last_box &&
                        chart_category_interval(last_box, vertical, extent, &last_start, &last_end);
    for (size_t i = 0; i < o->count; i++) {
        if (!cui_chart_x_label_visible(o, i))
            continue;
        cui_rect box;
        if (i == last && have_last_box)
            box = last_box;
        else if (!chart_category_label_rect(ui, o, slots, i, w, h, &box, type, insets))
            continue;
        if (fit) {
            float start, end;
            if (!chart_category_interval(box, vertical, extent, &start, &end) ||
                start < previous + gap)
                continue;
            if (reserve_last && i < last && end + gap > last_start) {
                if (i != 0)
                    continue;
                /* Give the first label precedence when both endpoints cannot fit. */
                reserve_last = false;
            }
            previous = end;
        }
        chart_paint_caption(ui, id ^ (UINT64_C(0x5db92a387c4e1100) + i), o->data[i].label,
                            o->foreground, box, type);
    }
}

typedef struct {
    cui_rect box;
    unsigned tick;
    size_t length;
    char text[48];
} chart_value_caption;

static void chart_draw_value_caption(cui_context *ui, cui_id id, const cui_chart_options *o,
                                     const chart_value_caption *caption,
                                     cui_control_label_type type) {
    chart_paint_caption(ui, id ^ (UINT64_C(0x9120416c66313b00) + caption->tick),
                        (cui_str){caption->text, caption->length}, o->foreground, caption->box,
                        type);
}

static void chart_value_labels(cui_context *ui, cui_id id, const cui_chart_options *o, float w,
                               float h, bool fit, cui_control_label_type type,
                               cui_chart_plot_insets insets) {
    if (o->hide_axes || !o->show_y_axis || o->kind == CUI_CHART_PIE || o->kind == CUI_CHART_RADAR ||
        o->kind == CUI_CHART_SANKEY || w < 60 || h < 40 || o->width < 60 || o->height < 40)
        return;
    double lo, hi;
    if (!cui_chart_value_domain(o, &lo, &hi))
        return;
    unsigned count = o->tick_count ? o->tick_count : 5;
    if (count < 2)
        count = 2;
    bool horizontal_bar = o->kind == CUI_CHART_BAR && (o->bar_alignment == CUI_CHART_BAR_LEFT ||
                                                       o->bar_alignment == CUI_CHART_BAR_RIGHT);
    bool point_chart = o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA;
    const cui_chart_point_layout point = point_chart
                                             ? cui_chart_point_layout_internal(o, insets.category)
                                             : (cui_chart_point_layout){0};
    double top = point_chart ? point.top : 12;
    double bottom = point_chart ? point.bottom : (o->height > 32 ? o->height - 20 : 12);
    if (o->kind == CUI_CHART_BAR || (o->kind == CUI_CHART_CANDLESTICK && type.size > 0)) {
        const cui_chart_band_layout lane = cui_chart_band_layout_internal(o, insets);
        top = lane.top;
        bottom = lane.bottom;
    }
    bool top_bar = o->kind == CUI_CHART_BAR && o->bar_alignment == CUI_CHART_BAR_TOP;
    cui_plot_scale scale = {CUI_PLOT_LINEAR,        lo,  hi, top_bar ? top : bottom,
                            top_bar ? bottom : top, true};
    /* Keep one accepted label pending so the last tick can take its place
     * when it fits alongside the labels already emitted. */
    chart_value_caption pending;
    const bool reversed = horizontal_bar && o->bar_alignment == CUI_CHART_BAR_RIGHT;
    const float extent = horizontal_bar ? w : h;
    const float gap = 4;
    float painted_end = -gap, pending_end = -gap;
    bool has_pending = false, painted = false;
    for (unsigned tick = 0; tick < count; tick++) {
        chart_value_caption caption = {.tick = tick};
        double pixel_y = point_chart ? point.category_baseline * (double)tick / (count - 1)
                                     : top + (bottom - top) * (double)tick / (count - 1);
        double value = lo;
        if (horizontal_bar) {
            cui_plot_scale tick_scale = {CUI_PLOT_LINEAR, lo, hi, 0, 1, true};
            if (cui_plot_inverse(&tick_scale, (double)tick / (count - 1), &value) != CUI_PLOT_OK)
                continue;
        } else
            (void)cui_plot_inverse(&scale, pixel_y, &value);
        cui_str label = cui_chart_tick_number(caption.text, sizeof caption.text, value,
                                              o->y_tick_format, o->format_user);
        float y = (float)(pixel_y * h / o->height);
        float gutter = o->value_axis_gutter > 0 ? o->value_axis_gutter : 32;
        cui_size measured = chart_caption_measure(ui, label, type);
        float label_width = fmaxf(1, measured.width);
        const float label_height = fmaxf(12, measured.height);
        const float position_height = type.size > 0 ? label_height : 10;
        float x = o->y_axis_inside ? 2 : gutter * w / o->width - 4 - label_width;
        const float inside_height = type.size > 0 ? label_height : 12;
        float label_y = o->y_axis_inside ? (y < inside_height ? y + 2 : y - inside_height)
                                         : y - position_height / 2;
        if (point_chart && !o->y_axis_inside)
            label_y = fmaxf(0, fminf(label_y, (float)(point.category_baseline * h / o->height) -
                                                  position_height));
        if (horizontal_bar) {
            float bar_left, bar_right;
            cui_chart_horizontal_bar_extent(o, &bar_left, &bar_right);
            float left = bar_left * w / o->width;
            float right = bar_right * w / o->width;
            float fraction = (float)tick / (count - 1);
            x = (o->bar_alignment == CUI_CHART_BAR_LEFT ? left + (right - left) * fraction
                                                        : right - (right - left) * fraction) -
                label_width / 2;
            label_y = o->y_axis_inside ? h - inside_height : h - 26;
            if (type.size > 0)
                label_y = fminf(label_y, h - label_height - 2);
        }
        caption.length = label.length;
        caption.box = (cui_rect){x, label_y, label_width, type.size > 0 ? label_height : 12};
        if (!fit) {
            if (type.size == 0 || chart_caption_inside(caption.box, w, h))
                chart_draw_value_caption(ui, id, o, &caption, type);
            continue;
        }
        if (!label.length)
            continue;
        caption.box.h = label_height;
        float span = horizontal_bar ? caption.box.w : caption.box.h;
        if (span > extent)
            continue;
        float *origin = horizontal_bar ? &caption.box.x : &caption.box.y;
        *origin = fmaxf(0, fminf(*origin, extent - span));
        if (type.size > 0 && !chart_caption_inside(caption.box, w, h))
            continue;
        float start = reversed ? extent - (*origin + span) : *origin;
        if (start < painted_end + gap)
            continue;
        if (has_pending) {
            if (start >= pending_end + gap) {
                chart_draw_value_caption(ui, id, o, &pending, type);
                painted_end = pending_end;
                painted = true;
            } else if (tick + 1 != count || !painted) {
                continue;
            }
        }
        pending = caption;
        pending_end = start + span;
        has_pending = true;
    }
    if (has_pending)
        chart_draw_value_caption(ui, id, o, &pending, type);
}

static void chart_bar_value_captions(cui_context *ui, cui_id id, const cui_chart_options *o,
                                     float w, float h, cui_control_label_type type,
                                     cui_chart_plot_insets insets) {
    if (o->kind != CUI_CHART_BAR || !o->show_bar_values || o->count > 128)
        return;
    const bool horizontal =
        o->bar_alignment == CUI_CHART_BAR_LEFT || o->bar_alignment == CUI_CHART_BAR_RIGHT;
    const bool scoped_vertical = type.size > 0 && !horizontal;
    float caption_top = 2, caption_bottom = h - 2;
    if (scoped_vertical && chart_has_category_captions(o, w, h)) {
        const cui_chart_band_layout band = cui_chart_band_layout_internal(o, insets);
        if (o->bar_alignment == CUI_CHART_BAR_TOP)
            caption_top = fmaxf(caption_top, (float)((band.top - insets.bar_near) * h / o->height));
        else
            caption_bottom =
                fminf(caption_bottom, (float)((band.bottom + insets.bar_near) * h / o->height));
    }
    cui_rect placed[128];
    size_t placed_count = 0;
    for (size_t i = 0; i < o->count; i++) {
        cui_plot_rect bar;
        if (cui_chart_bar_bounds_internal(o, i, &bar, insets) != CUI_PLOT_OK)
            continue;
        char value[48];
        cui_str label = cui_chart_number(value, sizeof value, o->data[i].value, o->bar_label_format,
                                         o->format_user);
        if (!label.length)
            continue;
        cui_size measured = chart_caption_measure(ui, label, type);
        float label_width = fmaxf(1, measured.width);
        float label_height = fmaxf(12, measured.height);
        float x, y;
        bool negative = o->data[i].value < 0;
        if (horizontal) {
            bool right = (o->bar_alignment == CUI_CHART_BAR_LEFT) != negative;
            x = (float)((right ? bar.x_max + 2 : bar.x_min - 2) * w / o->width);
            if (!right)
                x -= label_width;
            y = (float)((bar.y_min + bar.y_max) / 2 * h / o->height) - label_height / 2;
        } else {
            bool above = (o->bar_alignment == CUI_CHART_BAR_BOTTOM) != negative;
            x = (float)((bar.x_min + bar.x_max) / 2 * w / o->width) - label_width / 2;
            if (scoped_vertical) {
                y = (float)((above ? bar.y_min : bar.y_max) * h / o->height) +
                    (above ? -label_height - 2 : 2);
            } else {
                y = (float)((above ? bar.y_min : bar.y_max + 2) * h / o->height);
                if (above)
                    y -= label_height;
            }
        }
        const cui_rect box = {x, y, label_width, label_height};
        if (type.size > 0 && !chart_caption_inside(box, w, h))
            continue;
        if (scoped_vertical) {
            if (box.y < caption_top - .001f || box.y + box.h > caption_bottom + .001f ||
                chart_caption_overlaps(box, placed, placed_count))
                continue;
            placed[placed_count++] = box;
        }
        cui_color color = o->bar_label_color_fn
                              ? o->bar_label_color_fn(&o->data[i], i, o->bar_label_color_user)
                              : (o->bar_label_color.a ? o->bar_label_color : o->foreground);
        chart_paint_caption(ui, id ^ (UINT64_C(0x81ce703914b50000) + i), label, color, box, type);
    }
}
bool cui_chart_with_focus_internal(cui_context *ui, cui_id id, cui_chart_state *state,
                                   const cui_chart_options *o, cui_str name,
                                   uint32_t axis_fit_flags, const cui_chart_focus_readout *readout,
                                   bool *tooltip_failed, cui_chart_plot_insets *out_insets) {
    cui_chart_options resolved;
    cui_chart_tooltip_style resolved_style;
    if (o && o->tooltip_build && o->interaction_mode == CUI_PLOT_INTERACTION_AUTO) {
        resolved = *o;
        resolved.interaction_mode = CUI_PLOT_INTERACTION_CURRENT_FRAME;
        o = &resolved;
    }
    if (!ui || !id || !state || !chart_radar_title_valid(o) ||
        !cui_chart_tooltip_style_valid_internal(o ? o->tooltip_style : NULL) ||
        (o->tooltip_build && (o->tooltip_content || o->tooltip_measure)) ||
        o->layout_mode < CUI_CHART_LAYOUT_LEGACY ||
        o->layout_mode > CUI_CHART_LAYOUT_SOURCE_POINT ||
        (o->layout_mode == CUI_CHART_LAYOUT_SOURCE_POINT && o->kind != CUI_CHART_LINE &&
         o->kind != CUI_CHART_AREA) ||
        o->interaction_mode < CUI_PLOT_INTERACTION_AUTO ||
        o->interaction_mode > CUI_PLOT_INTERACTION_LEGACY ||
        (o->interaction_mode == CUI_PLOT_INTERACTION_CURRENT_FRAME &&
         (o->tooltip_content || o->tooltip_measure || o->logical_width > 16384 ||
          o->logical_height > 16384 || name.length > 4096)) ||
        !chart_motion_valid(o) || !isfinite(o->appear_duration) || o->appear_duration < 0 ||
        !isfinite(o->hover_duration) || o->hover_duration < 0 || !name.data || !name.length ||
        !state->pixels || !o->data || !o->count || o->count > 4096 || o->extra_series_count > 7 ||
        (o->extra_series_count && !o->extra_series) || !isfinite(o->logical_width) ||
        (!!o->sankey_label_measure != !!o->sankey_label_paint) || !isfinite(o->logical_height) ||
        o->width > 4096 || o->height > 4096 || !o->width || !o->height ||
        o->point_count > 1000000 || state->byte_capacity < (size_t)o->width * o->height * 4)
        return false;
    if (o->tooltip_style) {
        resolved_style = *o->tooltip_style;
        resolved = *o;
        resolved.tooltip_style = &resolved_style;
        o = &resolved;
    }
    cui_chart_state *published_state = state;
    cui_chart_state next_state;
    bool staged = (o->tooltip_build || o->tooltip_style) &&
                  o->interaction_mode != CUI_PLOT_INTERACTION_CURRENT_FRAME;
    if (staged) {
        next_state = *state;
        state = &next_state;
    }
    cui_chart_tooltip_builder staged_builder = {0};
    chart_tooltip_layout staged_layout;
    bool typed_active = false;
    if (o->interaction_mode != CUI_PLOT_INTERACTION_CURRENT_FRAME &&
        (state->motion_active != o->custom_motion ||
         (o->custom_motion && (state->motion_data != o->data || state->motion_count != o->count ||
                               state->motion_kind != o->kind)))) {
        chart_motion_reset(state);
        state->motion_active = o->custom_motion;
        state->motion_data = o->data;
        state->motion_count = o->count;
        state->motion_kind = o->kind;
    }
    cui_chart_options measured_options = *o;
    if (o->kind == CUI_CHART_SANKEY && !o->custom_sankey_margins && o->sankey_margins.left == 0 &&
        o->sankey_margins.right == 0 && o->sankey_margins.top == 0 &&
        o->sankey_margins.bottom == 0) {
        if (cui_chart_measure_sankey_margins(ui, o, &measured_options.sankey_margins) !=
            CUI_PLOT_OK)
            return false;
        o = &measured_options;
    }
    bool measure_outside_axis =
        o->show_y_axis && !o->y_axis_inside && o->value_axis_gutter == 0 &&
        (o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA ||
         (o->kind == CUI_CHART_BAR && o->bar_alignment != CUI_CHART_BAR_LEFT &&
          o->bar_alignment != CUI_CHART_BAR_RIGHT));
    if (measure_outside_axis) {
        measured_options.value_axis_gutter =
            cui_chart_measure_value_axis_gutter(ui, &measured_options);
        if (measured_options.value_axis_gutter <= 0)
            return false;
        o = &measured_options;
    }
    if (o->kind == CUI_CHART_BAR &&
        (o->bar_alignment == CUI_CHART_BAR_LEFT || o->bar_alignment == CUI_CHART_BAR_RIGHT) &&
        !o->custom_horizontal_bar_gutters) {
        if (cui_chart_measure_horizontal_bar_gutters(ui, o, &measured_options.bar_category_gutter,
                                                     &measured_options.bar_value_end_gutter) !=
            CUI_PLOT_OK)
            return false;
        measured_options.custom_horizontal_bar_gutters = true;
        o = &measured_options;
    }
    const cui_control_label_type caption_type = chart_caption_typography(ui);
    const cui_chart_frame_geometry geometry = chart_geometry(ui, o, caption_type);
    const float category_inset = geometry.insets.category;
    bool current = o->interaction_mode == CUI_PLOT_INTERACTION_CURRENT_FRAME;
    chart_prepaint_payload payload = {.options = *o,
                                      .state = state,
                                      .name_length = name.length,
                                      .readout = readout,
                                      .tooltip_failed = tooltip_failed,
                                      .geometry = geometry,
                                      .caption_type = caption_type,
                                      .reduced = cui_reduced_motion(ui)};
    payload.has_tooltip_style = o->tooltip_style != NULL;
    if (o->tooltip_style)
        payload.tooltip_style = *o->tooltip_style;
    /* Core copies payload bytes; callback rebinds to its copied value. */
    payload.options.tooltip_style = NULL;
    cui_chart_state layout_state;
    cui_chart_options layout_options;
    if (current) {
        /* Reuse Base's complete atomic validation before any UI is submitted.
         * Prepared pixels remain borrowed until final current-frame paint. */
        cui_chart_state checked = *state;
        if (cui_chart_render_internal(&checked, o, geometry) != CUI_PLOT_OK)
            return false;
        layout_state = *state;
        layout_options = *o;
        layout_options.noninteractive = true;
        layout_options.disable_appear = true;
        layout_options.reveal_enabled = true;
        layout_options.reveal_progress = 1;
        layout_state.hovered = layout_state.tooltip_visual_index = SIZE_MAX;
        layout_state.tooltip_focus = layout_state.emphasis_focus = layout_state.hover_progress = 0;
        state = &layout_state;
        o = &layout_options;
    }
    bool animation_current =
        state->animated_at_valid && state->animated_at_time == cui_frame_time(ui) &&
        state->animated_custom_motion == o->custom_motion &&
        (!o->custom_motion || chart_motion_equal(state->animated_motion, o->motion)) &&
        state->active_appear_key == o->appear_key && state->animated_request_key != 0 &&
        state->animated_request_key == cui_chart_frame_key_internal(o, state, geometry) &&
        (!(o->disable_appear || o->reduced_motion || cui_reduced_motion(ui)) ||
         state->rendered_reveal_progress == 1);
    bool rendered_for_appearance = animation_current && !o->reveal_enabled;
    if (!o->reveal_enabled && (state->appear_started || state->revision == 0) &&
        !animation_current) {
        if (cui_chart_render_animated(ui, state, o) != CUI_PLOT_OK)
            return false;
        rendered_for_appearance = true;
    }
    float w = o->logical_width > 0 ? o->logical_width : (float)o->width;
    float h = o->logical_height > 0 ? o->logical_height : (float)o->height;
    if (!staged) {
        cui_interact(ui, id, CUI_ROLE_IMAGE, name, false, false, 0);
        cui_set_semantic_details(
            ui, id,
            (cui_semantic_details){.pointer_activatable = !(current ? payload.options.noninteractive
                                                                    : o->noninteractive),
                                   .no_focus = true});
    }
    if (o->noninteractive) {
        state->appear_hover_pending = false;
        (void)cui_chart_update_hover_internal(state, o, NAN, NAN, geometry.insets);
    } else {
        if ((state->hovered < o->count || state->appear_hover_pending) &&
            state->tooltip_cursor_valid)
            (void)cui_chart_update_hover_internal(state, o, state->tooltip_cursor_x,
                                                  state->tooltip_cursor_y, geometry.insets);
        size_t count = 0;
        const cui_event *events = cui_frame_events(ui, &count);
        for (size_t i = 0; i < count; i++) {
            if (events[i].type == CUI_EVENT_POINTER_MOVE) {
                if (cui_event_target(ui, i) != id && !cui_hovered(ui, id)) {
                    (void)cui_chart_update_hover_internal(state, o, NAN, NAN, geometry.insets);
                    continue;
                }
                (void)cui_chart_update_hover_internal(state, o, events[i].x - state->bounds.x,
                                                      events[i].y - state->bounds.y,
                                                      geometry.insets);
            }
        }
    }
    chart_paint_clock clock = {cui_frame_time(ui), cui_frame_delta(ui), cui_reduced_motion(ui),
                               NULL, ui};
    if (!current && !chart_paint_update(&clock, state, o, w, h, rendered_for_appearance, geometry))
        return false;
    if (staged) {
        typed_active = !o->noninteractive && state->tooltip_visual_index < o->count &&
                       state->tooltip_focus > 0;
        if (typed_active && !o->tooltip_content &&
            (!chart_tooltip_collect(state, o, name, &staged_builder) ||
             !chart_tooltip_measure(&staged_builder, chart_tooltip_measure_ui, ui, &staged_layout,
                                    o->tooltip_style, &(cui_size){w, h})))
            return false;
        if (typed_active && o->tooltip_content && o->tooltip_style) {
            const cui_chart_tooltip_style *style = o->tooltip_style;
            bool bare = style->appearance == CUI_CHART_TOOLTIP_BARE;
            cui_size size = {style->min_width, 48};
            if (o->tooltip_measure)
                size = o->tooltip_measure(ui, state->tooltip_visual_index,
                                          &o->data[state->tooltip_visual_index], o->tooltip_user);
            if (!isfinite(size.width) || !isfinite(size.height) || size.width < 0 ||
                size.height < 0 || size.width + 2 * style->padding > 16384 ||
                size.height + 2 * style->padding > 16384)
                return false;
            staged_layout.width =
                bare ? w : fmaxf(style->min_width, size.width + 2 * style->padding);
            staged_layout.height = bare ? h : size.height + 2 * style->padding;
        }
        if (cui_last_error(ui) != CUI_OK)
            return false;
        cui_interact(ui, id, CUI_ROLE_IMAGE, name, false, false, 0);
        cui_set_semantic_details(
            ui, id,
            (cui_semantic_details){.pointer_activatable = !(current ? payload.options.noninteractive
                                                                    : o->noninteractive),
                                   .no_focus = true});
    }
    cui_begin_box(
        ui, id,
        (cui_box){
            .width = w, .height = h, .fixed_width = true, .fixed_height = true, .clip = true});
    if (!current)
        (void)cui_track_bounds(ui, id, staged ? &published_state->bounds : &state->bounds);
    cui_bitmap_paint paint = {
        .bitmap = {state->pixels, o->width, o->height, (size_t)o->width * 4, state->revision},
        .opacity = 1};
    bool ok;
    if (current) {
        size_t budget = 80 + (size_t)ceilf(h / 6) + (payload.options.tooltip_build ? 96 : 0) +
                        (payload.has_tooltip_style ? CUI_DROP_SHADOW_MAX : 0) + (readout ? 3 : 0);
        if (geometry.pie.line_height > 0)
            budget += chart_pie_caption_budget(o, h, geometry.pie);
        ok = cui_set_prepaint_parts(
            ui,
            (cui_prepaint_options){.callback = chart_prepaint,
                                   .payload = &payload,
                                   .payload_bytes = sizeof payload,
                                   .command_budget = budget,
                                   .hover_hitbox = !payload.options.noninteractive},
            name.data, name.length);
    } else {
        ok = cui_paint_bitmap(
            ui, id ^ UINT64_C(0x381c6b293497e8a1), paint,
            (cui_box){.width = w, .height = h, .fixed_width = true, .fixed_height = true});
    }
    if ((o->kind == CUI_CHART_BAR || o->kind == CUI_CHART_CANDLESTICK) && !o->noninteractive &&
        state->emphasis_focus > 0 && state->emphasis_visual_index < o->count) {
        cui_rect bounds = chart_banded_emphasis(o, state, w, h, geometry.insets);
        cui_color band = o->foreground.a ? o->foreground : (cui_color){32, 32, 32, 255};
        band.a = (unsigned char)lroundf(band.a * .08f * state->emphasis_focus);
        if (band.a && bounds.w > 0 && bounds.h > 0) {
            const cui_id band_id = o->kind == CUI_CHART_BAR ? UINT64_C(0x9c97c1765a400001)
                                                            : UINT64_C(0x0d239bcd14a60001);
            cui_begin_absolute_box(ui, id ^ band_id,
                                   (cui_box){.width = bounds.w,
                                             .height = bounds.h,
                                             .fixed_width = true,
                                             .fixed_height = true,
                                             .background = band},
                                   bounds);
            cui_end_box(ui);
        }
    }
    if (o->kind == CUI_CHART_LINE || o->kind == CUI_CHART_AREA) {
        if (state->hover_visual_started && state->hover_progress > 0) {
            float opacity = state->tooltip_focus;
            float x = state->hover_x;
            float top = 0;
            const float bottom =
                cui_chart_point_layout_internal(o, category_inset).category_baseline * h /
                o->height;
            cui_color crosshair = o->grid.a ? o->grid : (cui_color){120, 120, 120, 150};
            crosshair.a = (unsigned char)lroundf(crosshair.a * opacity);
            unsigned char *guide_pixels = state->hover_guide_pixels;
            if (bottom > 0 && bottom <= 4096 &&
                (!guide_pixels || state->hover_guide_capacity < (size_t)ceilf(bottom) * 4))
                guide_pixels =
                    cui_resource_get(ui, id, UINT64_C(0xc168179b47d043a2), 4096 * 4, NULL, NULL);
            if (bottom > 0 && bottom <= 16384 && guide_pixels &&
                (guide_pixels != state->hover_guide_pixels ||
                 state->hover_guide_capacity >= (size_t)ceilf(bottom) * 4)) {
                unsigned rows = (unsigned)ceilf(bottom);
                for (unsigned row = 0; row < rows; row++) {
                    unsigned char *pixel = guide_pixels + (size_t)row * 4;
                    pixel[0] = crosshair.r;
                    pixel[1] = crosshair.g;
                    pixel[2] = crosshair.b;
                    pixel[3] = row % 6 < 4 ? crosshair.a : 0;
                }
                state->hover_guide_revision++;
                if (!state->hover_guide_revision)
                    state->hover_guide_revision = 1;
                cui_begin_absolute_box(
                    ui, id ^ UINT64_C(0x9f39c738cd235001),
                    (cui_box){
                        .width = 1, .height = bottom, .fixed_width = true, .fixed_height = true},
                    (cui_rect){x, top, 1, bottom});
                ok &= cui_paint_bitmap(
                    ui, id ^ UINT64_C(0x9f39c738cd235002),
                    (cui_bitmap_paint){
                        .bitmap = {guide_pixels, 1, rows, 4, state->hover_guide_revision},
                        .opacity = 1},
                    (cui_box){
                        .width = 1, .height = bottom, .fixed_width = true, .fixed_height = true});
                cui_end_box(ui);
            } else {
                cui_begin_absolute_box(ui, id ^ UINT64_C(0x9f39c738cd235001),
                                       (cui_box){.width = 1,
                                                 .height = bottom - top,
                                                 .fixed_width = true,
                                                 .fixed_height = true,
                                                 .background = crosshair},
                                       (cui_rect){x, top, 1, bottom - top});
                cui_end_box(ui);
            }
            for (size_t series = 0; series <= o->extra_series_count; series++) {
                float dot_x = state->hover_x;
                float dot_y = state->hover_y[series];
                cui_color dot = series ? o->extra_series[series - 1].color : o->series[0];
                if (!dot.a)
                    dot = o->series[series].a ? o->series[series] : o->foreground;
                cui_chart_hover_dot(ui, id ^ (UINT64_C(0x8e4ad6f381012000) + series), dot_x, dot_y,
                                    dot, o->background, opacity);
            }
        }
    }
    if (o->kind == CUI_CHART_RADAR && !o->noninteractive &&
        state->tooltip_visual_index < o->count && state->tooltip_focus > 0)
        for (size_t series = 0; series <= o->extra_series_count; series++) {
            float pixel_x, pixel_y;
            if (cui_chart_radar_vertex(o, state->tooltip_visual_index, series, &pixel_x,
                                       &pixel_y) != CUI_PLOT_OK)
                continue;
            float dot_x = pixel_x * w / o->width;
            float dot_y = pixel_y * h / o->height;
            cui_color dot = series ? o->extra_series[series - 1].color : o->series[0];
            if (!dot.a)
                dot = o->series[series].a ? o->series[series] : o->foreground;
            cui_chart_hover_dot(ui, id ^ (UINT64_C(0x46a5c19a4f310000) + series), dot_x, dot_y, dot,
                                o->background, state->tooltip_focus);
        }
    chart_category_labels(ui, id, o, w, h, (axis_fit_flags & CUI_CHART_FIT_CATEGORY_V1) != 0,
                          caption_type, geometry.insets);
    chart_value_labels(ui, id, o, w, h, (axis_fit_flags & CUI_CHART_FIT_VALUE_V1) != 0,
                       caption_type, geometry.insets);
    if (o->kind == CUI_CHART_RADAR)
        chart_radar_captions(ui, id, o, w, h, caption_type);
    if (o->kind == CUI_CHART_SANKEY && (o->sankey_show_labels || o->sankey_show_values ||
                                        o->sankey_labels || o->sankey_label_measure)) {
        cui_chart_sankey_node nodes[256];
        const cui_control_label_type type = chart_sankey_typography(ui, o);
        if (cui_chart_sankey_layout(o, nodes, 256) == CUI_PLOT_OK)
            for (size_t i = 0; i < o->count; i++) {
                cui_chart_sankey_label lines[16] = {0};
                size_t line_count = 0;
                char value_buffer[48];
                bool custom = o->sankey_label_measure != NULL;
                if (!custom && (!cui_chart_sankey_label_lines(o, &nodes[i], i, lines, &line_count,
                                                              value_buffer) ||
                                !line_count))
                    continue;
                float gap = o->sankey_label_gap > 0 ? o->sankey_label_gap : 6;
                bool first = nodes[i].layer == 0;
                bool last = true;
                for (size_t j = 0; j < o->count; j++)
                    if (nodes[j].layer > nodes[i].layer)
                        last = false;
                float block_height = 0, text_width = 0;
                float line_heights[16];
                if (custom) {
                    cui_size size = o->sankey_label_measure(ui, &o->data[i], i, nodes[i].throughput,
                                                            o->sankey_label_user);
                    if (!isfinite(size.width) || !isfinite(size.height) || size.width < 0 ||
                        size.height < 0 || size.width > 16384 || size.height > 16384)
                        continue;
                    text_width = size.width;
                    block_height = size.height;
                } else {
                    const cui_size block = chart_sankey_block(ui, lines, line_count, type,
                                                                line_heights);
                    text_width = block.width;
                    block_height = block.height;
                }
                if (text_width <= 0 || block_height <= 0)
                    continue;
                text_width = fmaxf(1, fminf(w * .2f, text_width));
                float center_y = (nodes[i].y0 + nodes[i].y1) * h / (2 * o->height);
                float y = first || last
                              ? fmaxf(0, fminf(h - block_height, center_y - block_height / 2))
                              : nodes[i].y0 * h / o->height - block_height - 2;
                float node_left = nodes[i].x0 * w / o->width;
                float node_right = nodes[i].x1 * w / o->width;
                if (type.size > 0) {
                    if (first)
                        text_width = fminf(text_width, node_left - gap);
                    else if (last)
                        text_width = fminf(text_width, w - node_right - gap);
                    if (text_width < 1 || y < -.001f || y + block_height > h + .001f)
                        continue;
                    y = fmaxf(0, y);
                }
                float x = first  ? fmaxf(0, node_left - gap - text_width)
                          : last ? fminf(w - text_width, node_right + gap)
                                 : fmaxf(0, fminf(w - text_width,
                                                  (node_left + node_right - text_width) / 2));
                if (custom) {
                    cui_id label_id = id ^ (UINT64_C(0xdcb59171b0060000) + i);
                    cui_begin_absolute_box(ui, label_id,
                                           (cui_box){.width = text_width,
                                                     .height = block_height,
                                                     .fixed_width = true,
                                                     .fixed_height = true},
                                           (cui_rect){x, y, text_width, block_height});
                    o->sankey_label_paint(ui, label_id, &o->data[i], i, nodes[i].throughput,
                                          o->sankey_label_user);
                    cui_end_box(ui);
                    continue;
                }
                for (size_t line = 0; line < line_count; line++) {
                    float font = lines[line].font_size > 0 ? lines[line].font_size : 10;
                    float line_height = line_heights[line];
                    cui_id line_id = id ^ (UINT64_C(0xe5374a8b09ef0000) + i * 16 + line);
                    cui_begin_absolute_box(ui, line_id,
                                           (cui_box){.width = text_width,
                                                     .height = line_height,
                                                     .fixed_width = true,
                                                     .fixed_height = true,
                                                     .align_y = type.size > 0 ? CUI_ALIGN_CENTER
                                                                              : CUI_ALIGN_START,
                                                     .clip = type.size > 0},
                                           (cui_rect){x, y, text_width, line_height});
                    const cui_str label = lines[line].text;
                    const cui_color color = lines[line].color.a ? lines[line].color : o->foreground;
                    if (type.size == 0)
                        cui_text(ui, label, font, color);
                    else if (chart_caption_measure(ui, label, type).width <= text_width + .001f ||
                             (label.length && (memchr(label.data, '\n', label.length) ||
                                               memchr(label.data, '\r', label.length))))
                        cui_text_line(ui, label, type.size, color, 0, type.style);
                    else
                        (void)cui_text_ellipsis(ui, line_id ^ UINT64_C(0x3091847a65dc0000), label,
                                                (cui_text_ellipsis_options){.width = text_width,
                                                                            .font_size = type.size,
                                                                            .color = color,
                                                                            .text_style = type.style});
                    cui_end_box(ui);
                    y += line_height;
                }
            }
    }
    chart_bar_value_captions(ui, id, o, w, h, caption_type, geometry.insets);
    if (!current && geometry.pie.line_height > 0 && state->rendered_reveal_progress > .7f) {
        const size_t budget = chart_pie_caption_budget(o, h, geometry.pie);
        if (budget) {
            const chart_pie_caption_paint caption = {*o, geometry.pie, caption_type,
                                                     state->rendered_reveal_progress};
            cui_begin_absolute_box(
                ui, id ^ UINT64_C(0xa6a9f030b2543ffe),
                (cui_box){.width = w, .height = h, .fixed_width = true, .fixed_height = true},
                (cui_rect){0, 0, w, h});
            ok &=
                cui_set_prepaint(ui, (cui_prepaint_options){.callback = chart_pie_caption_prepaint,
                                                            .payload = &caption,
                                                            .payload_bytes = sizeof caption,
                                                            .command_budget = budget + 2});
            cui_end_box(ui);
        }
    }
    if (o->kind == CUI_CHART_PIE && o->pie_show_labels && o->count <= 256 &&
        geometry.pie.line_height <= 0) {
        const cui_color color = chart_pie_caption_color(o, state->rendered_reveal_progress);
        cui_chart_pie_label labels[256];
        if (cui_chart_pie_labels(o, labels, 256) == CUI_PLOT_OK) {
            for (size_t i = 0; i < o->count; i++) {
                if (!labels[i].visible || !color.a)
                    continue;
                const cui_id label_id = id ^ (UINT64_C(0xa6a9f030b2543000) + i);
                const cui_size measured = cui_measure_text(ui, labels[i].text, 10);
                const float label_width = fmaxf(1, fminf(w, measured.width));
                const float label_height = fmaxf(12, measured.height);
                const float anchor_x = labels[i].anchor_x * w / o->width;
                const float anchor_y = labels[i].anchor_y * h / o->height;
                const float label_x = labels[i].right ? anchor_x + 4 : anchor_x - 4 - label_width;
                const float label_y = anchor_y - label_height / 2;
                const cui_rect box = {fmaxf(0, fminf(w - label_width, label_x)),
                                      fmaxf(0, fminf(h - label_height, label_y)), label_width,
                                      label_height};
                chart_paint_caption(ui, label_id, labels[i].text, color, box, caption_type);
            }
        }
    }
    chart_series_legend(ui, id, o, w, h, caption_type, category_inset);
    if (staged && typed_active) {
        chart_tooltip_compose(ui, id, state, o, w, h, &staged_builder, &staged_layout);
    } else if (!staged && !o->noninteractive && state->tooltip_visual_index < o->count &&
               state->tooltip_focus > 0) {
        size_t tooltip_index = state->tooltip_visual_index;
        const cui_chart_datum *datum = &o->data[tooltip_index];
        cui_str title = {0};
        char row_text[8][52] = {{0}};
        size_t row_length[8] = {0}, row_count = 0;
        cui_color row_color[8] = {{0}};
        cui_str row_label[8] = {{0}};
        cui_color row_swatch[8] = {{0}};
        float tooltip_width = 150;
        if (!o->tooltip_content) {
            title = o->tooltip_title ? o->tooltip_title(datum, tooltip_index, o->tooltip_user)
                                     : chart_tooltip_fallback_title(o, datum);
            if (title.data && title.length)
                tooltip_width =
                    fmaxf(tooltip_width,
                          cui_measure_text_ex(ui, title, 11,
                                              (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD})
                                  .width +
                              16);
            size_t rows = o->kind == CUI_CHART_CANDLESTICK ? 4 : o->extra_series_count + 1;
            for (size_t series = 0; series < rows; series++) {
                double number =
                    o->kind == CUI_CHART_SANKEY ? state->tooltip_visual_value : datum->value;
                if (o->kind != CUI_CHART_CANDLESTICK && series)
                    number = o->extra_series[series - 1].values[tooltip_index];
                if (o->kind == CUI_CHART_CANDLESTICK)
                    number = series == 0   ? datum->open
                             : series == 1 ? datum->high
                             : series == 2 ? datum->low
                                           : datum->close;
                char value[48];
                cui_str formatted;
                double pie_share = 0;
                if (o->kind == CUI_CHART_PIE &&
                    (o->pie_tooltip_value || (!o->tooltip_value && !o->tooltip_format))) {
                    long double total = 0;
                    for (size_t part = 0; part < o->count; part++)
                        total += fmax(0, o->data[part].value);
                    pie_share = total > 0 ? (double)((long double)number / total * 100) : 0;
                }
                if (o->kind == CUI_CHART_PIE && o->pie_tooltip_value) {
                    size_t written = o->pie_tooltip_value(datum, tooltip_index, number, pie_share,
                                                          value, sizeof value, o->tooltip_user);
                    formatted =
                        (cui_str){value, written < sizeof value ? written : sizeof value - 1};
                } else if (o->tooltip_value) {
                    size_t written = o->tooltip_value(datum, tooltip_index, series, number, value,
                                                      sizeof value, o->tooltip_user);
                    formatted =
                        (cui_str){value, written < sizeof value ? written : sizeof value - 1};
                } else if (o->kind == CUI_CHART_PIE && !o->tooltip_format) {
                    char raw_value[32];
                    cui_str raw = cui_chart_number(raw_value, sizeof raw_value, number, NULL, NULL);
                    int written = snprintf(value, sizeof value, "%.*s (%.1f%%)", (int)raw.length,
                                           raw.data, pie_share);
                    formatted =
                        (cui_str){value, written <= 0                     ? 0
                                         : (size_t)written < sizeof value ? (size_t)written
                                                                          : sizeof value - 1};
                } else
                    formatted =
                        cui_chart_number(value, sizeof value, number,
                                         o->tooltip_format             ? o->tooltip_format
                                         : o->kind == CUI_CHART_SANKEY ? o->sankey_value_format
                                                                       : NULL,
                                         o->format_user);
                memcpy(row_text[row_count], formatted.data, formatted.length);
                row_length[row_count] = formatted.length;
                if (o->kind == CUI_CHART_CANDLESTICK) {
                    static const cui_str candle_labels[] = {
                        {"Open", 4}, {"High", 4}, {"Low", 3}, {"Close", 5}};
                    row_label[row_count] = candle_labels[series];
                    row_swatch[row_count] = datum->close > datum->open ? o->bullish : o->bearish;
                } else if (o->kind == CUI_CHART_PIE) {
                    row_label[row_count] = name;
                    row_swatch[row_count] =
                        datum->color.a ? datum->color : o->series[tooltip_index % 8];
                } else if (o->kind == CUI_CHART_SANKEY) {
                    row_swatch[row_count] =
                        datum->color.a ? datum->color : o->series[tooltip_index % 8];
                } else if (o->kind == CUI_CHART_BAR) {
                    row_label[row_count] = name;
                    row_swatch[row_count] = o->bar_gradient_start.a ? o->bar_gradient_start
                                            : datum->color.a        ? datum->color
                                                                    : o->series[0];
                } else {
                    row_label[row_count] = series ? o->extra_series[series - 1].name : name;
                    row_swatch[row_count] = series && o->extra_series[series - 1].color.a
                                                ? o->extra_series[series - 1].color
                                                : o->series[series % 8];
                }
                if (o->tooltip_label)
                    row_label[row_count] =
                        o->tooltip_label(datum, tooltip_index, series, o->tooltip_user);
                if (row_label[row_count].length && !row_label[row_count].data)
                    row_label[row_count] = (cui_str){0};
                row_color[row_count] = o->foreground;
                if (o->tooltip_value_color)
                    row_color[row_count] = o->tooltip_value_color(datum, tooltip_index, series,
                                                                  number, o->tooltip_user);
                if (!row_swatch[row_count].a)
                    row_swatch[row_count] = o->foreground;
                float label_width = cui_measure_text(ui, row_label[row_count], 11).width;
                float value_width =
                    cui_measure_text(ui, (cui_str){row_text[row_count], row_length[row_count]}, 11)
                        .width;
                tooltip_width = fmaxf(tooltip_width, 16 + 8 + 6 + label_width + 12 + value_width);
                row_count++;
            }
        }
        float tooltip_height =
            o->tooltip_content ? 64
                               : 16 + (title.length && title.data ? 18 : 0) + 16 * (float)row_count;
        if (o->tooltip_content && o->tooltip_measure) {
            cui_size content = o->tooltip_measure(ui, tooltip_index, datum, o->tooltip_user);
            if (isfinite(content.width) && isfinite(content.height) && content.width >= 0 &&
                content.height >= 0 && content.width <= 16368 && content.height <= 16368) {
                tooltip_width = fmaxf(150, content.width + 16);
                tooltip_height = content.height + 16;
            }
        }
        float cursor_x = state->tooltip_cursor_valid ? state->tooltip_cursor_x : 0;
        float cursor_y = state->tooltip_cursor_valid ? state->tooltip_cursor_y : 0;
        float tooltip_x = cursor_x < w / 2 ? cursor_x + 8 : cursor_x - 8 - tooltip_width;
        float tooltip_y = cursor_y < h / 2 ? cursor_y + 8 : cursor_y - 8 - tooltip_height;
        cui_begin_portal(ui, id ^ UINT64_C(0xd8a736411cb50000),
                         (cui_box){.width = tooltip_width,
                                   .height = tooltip_height,
                                   .fixed_width = true,
                                   .fixed_height = true,
                                   .radius = 4,
                                   .background = o->background,
                                   .border = o->grid,
                                   .border_width = 1,
                                   .opacity = state->tooltip_focus,
                                   .custom_opacity = true},
                         (cui_rect){state->bounds.x + tooltip_x, state->bounds.y + tooltip_y,
                                    tooltip_width, tooltip_height},
                         120);
        if (o->tooltip_content) {
            cui_begin_absolute_box(ui, id ^ UINT64_C(0x6c712ab004e9b669),
                                   (cui_box){.width = tooltip_width - 16,
                                             .height = tooltip_height - 16,
                                             .fixed_width = true,
                                             .fixed_height = true},
                                   (cui_rect){8, 8, tooltip_width - 16, tooltip_height - 16});
            o->tooltip_content(ui, id, tooltip_index, datum, o->tooltip_user);
            cui_end_box(ui);
        } else {
            float row_y = 8;
            if (title.length && title.data) {
                cui_begin_absolute_box(ui, id ^ UINT64_C(0x6c712ab004e9b668),
                                       (cui_box){.width = tooltip_width - 16,
                                                 .height = 14,
                                                 .fixed_width = true,
                                                 .fixed_height = true},
                                       (cui_rect){8, row_y, tooltip_width - 16, 14});
                cui_text_ex(ui, title, 11, o->foreground, 0,
                            (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
                cui_end_box(ui);
                row_y += 18;
            }
            for (size_t series = 0; series < row_count; series++) {
                cui_begin_absolute_box(ui, id ^ (UINT64_C(0x44a55e948c7f0000) + series),
                                       (cui_box){.width = 8,
                                                 .height = 8,
                                                 .fixed_width = true,
                                                 .fixed_height = true,
                                                 .radius = 4,
                                                 .background = row_swatch[series]},
                                       (cui_rect){8, row_y + 3, 8, 8});
                cui_end_box(ui);
                cui_begin_absolute_box(ui, id ^ (UINT64_C(0xb48d186a501e6b77) + series),
                                       (cui_box){.width = tooltip_width - 24,
                                                 .height = 16,
                                                 .fixed_width = true,
                                                 .fixed_height = true},
                                       (cui_rect){22, row_y, tooltip_width - 30, 16});
                cui_color muted = o->foreground;
                muted.a = (unsigned char)(muted.a * .7f);
                cui_text(ui, row_label[series], 11, muted);
                cui_end_box(ui);
                float value_width =
                    cui_measure_text(ui, (cui_str){row_text[series], row_length[series]}, 11).width;
                cui_begin_absolute_box(
                    ui, id ^ (UINT64_C(0x23d40cb791a60000) + series),
                    (cui_box){.width = value_width,
                              .height = 16,
                              .fixed_width = true,
                              .fixed_height = true},
                    (cui_rect){tooltip_width - 8 - value_width, row_y, value_width, 16});
                cui_text(ui, (cui_str){row_text[series], row_length[series]}, 11,
                         row_color[series]);
                cui_end_box(ui);
                row_y += 16;
            }
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (staged) {
        if (!ok || cui_last_error(ui) != CUI_OK)
            return false;
        *published_state = *state;
    }
    if (ok && out_insets)
        *out_insets = geometry.insets;
    return ok;
}
bool cui_chart(cui_context *ui, cui_id id, cui_chart_state *state, const cui_chart_options *o,
               cui_str name) {
    return cui_chart_with_focus_internal(ui, id, state, o, name, 0, NULL, NULL, NULL);
}
bool cui_chart_with_category_fit_v1(cui_context *ui, cui_id id, cui_chart_state *state,
                                    const cui_chart_options *o, cui_str name) {
    return cui_chart_with_focus_internal(ui, id, state, o, name, CUI_CHART_FIT_CATEGORY_V1, NULL,
                                         NULL, NULL);
}
bool cui_chart_with_axis_fit_v1(cui_context *ui, cui_id id, cui_chart_state *state,
                                const cui_chart_options *o, cui_str name, uint32_t flags) {
    if (flags & ~(CUI_CHART_FIT_CATEGORY_V1 | CUI_CHART_FIT_VALUE_V1))
        return false;
    return cui_chart_with_focus_internal(ui, id, state, o, name, flags, NULL, NULL, NULL);
}
