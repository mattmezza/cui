/* SPDX-License-Identifier: MIT */
#include "cui/cui_chart.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void geometry(void) {
    cui_chart_datum data[] = {{.label = {"A", 1}, .value = 0},
                              {.label = {"B", 1}, .value = 10},
                              {.label = {"C", 1}, .value = 0}};
    unsigned char pixels[128 * 96 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    cui_chart_options o = {.kind = CUI_CHART_LINE,
                           .data = data,
                           .count = 3,
                           .width = 128,
                           .height = 96,
                           .has_domain = true,
                           .domain_min = 0,
                           .domain_max = 10,
                           .series = {{255, 0, 0, 255}},
                           .background = {255, 255, 255, 255},
                           .data_revision = 1};
    size_t slots = 99;
    float gutter = 99, x = -1, y = -1;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_OK);
    assert(slots == 3 && gutter == 20);
    assert(cui_chart_point_coordinates(&o, 2, 0, &x, &y) == CUI_PLOT_OK);
    assert(x == 128 && y == 76);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    uint64_t legacy_key = state.cache_key;
    o.layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT;
    o.point_count = 1;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_OK);
    assert(slots == 3 && gutter == 18);
    assert(cui_chart_point_coordinates(&o, 2, 0, &x, &y) == CUI_PLOT_OK);
    assert(x == 128 && y == 78);
    assert(cui_chart_hit_test(&o, 127, 77).hovered == 2);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK && state.cache_key != legacy_key);
    uint64_t source_key = state.cache_key, revision = state.revision;
    o.point_count = 2;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(state.cache_key == source_key && state.revision == revision);
    o.point_count = 5;
    assert(cui_chart_point_coordinates(&o, 2, 0, &x, &y) == CUI_PLOT_OK && x == 64);
    assert(cui_chart_hit_test(&o, 64, 78).hovered == 2);
    o.hide_x_axis = true;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_OK && gutter == 0);
    assert(cui_chart_point_coordinates(&o, 2, 0, &x, &y) == CUI_PLOT_OK && y == 96);
    o.layout_mode = CUI_CHART_LAYOUT_LEGACY;
    o.point_count = 1;
    slots = 99;
    gutter = 99;
    x = -1;
    y = -1;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    assert(slots == 99 && gutter == 99);
    assert(cui_chart_point_coordinates(&o, 0, 0, &x, &y) == CUI_PLOT_INVALID && x == -1 && y == -1);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_INVALID);
    /* Raw legacy hit geometry intentionally keeps its historical fallback. */
    assert(cui_chart_hit_test(&o, 64, 50).hovered == 0);
    o.layout_mode = (cui_chart_layout_mode)99;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_INVALID);
    o.layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT;
    o.kind = CUI_CHART_BAR;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_INVALID);
    o.kind = CUI_CHART_AREA;
    o.point_count = 1000001;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    assert(slots == 99 && gutter == 99);
    o.point_count = 0;
    o.count = 0;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    o.count = 4097;
    assert(cui_chart_point_axis_layout(&o, &slots, &gutter) == CUI_PLOT_INVALID);
    o.count = 3;
    o.hide_x_axis = false;
    o.custom_y_padding = true;
    o.y_padding_top = NAN;
    unsigned char before[sizeof pixels];
    memcpy(before, pixels, sizeof pixels);
    revision = state.revision;
    source_key = state.cache_key;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_INVALID);
    assert(!memcmp(before, pixels, sizeof pixels));
    assert(state.revision == revision && state.cache_key == source_key);
    o.y_padding_top = 0;
    o.y_padding_bottom = 78;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_INVALID);
    assert(!memcmp(before, pixels, sizeof pixels));
}
static unsigned marker_pixel(const unsigned char *pixels, unsigned x, unsigned y) {
    return pixels[((size_t)y * 128 + x) * 4];
}
static void line_markers(void) {
    cui_chart_datum data[] = {{.value = 5}, {.value = 5}, {.value = 5}};
    double extra_values[] = {7, 7, 7};
    cui_chart_series extra = {.values = extra_values, .count = 3, .color = {180, 0, 0, 255}};
    unsigned char pixels[128 * 100 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    cui_chart_options o = {.kind = CUI_CHART_LINE,
                           .data = data,
                           .count = 3,
                           .extra_series = &extra,
                           .extra_series_count = 1,
                           .width = 128,
                           .height = 100,
                           .hide_grid = true,
                           .hide_axes = true,
                           .hide_x_axis = true,
                           .has_domain = true,
                           .domain_min = 0,
                           .domain_max = 10,
                           .series = {{255, 0, 0, 255}},
                           .background = {0, 0, 0, 255},
                           .curve = CUI_CHART_CURVE_LINEAR,
                           .layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT,
                           .data_revision = 1};
    float x, y, extra_x, extra_y;
    assert(cui_chart_point_coordinates(&o, 1, 0, &x, &y) == CUI_PLOT_OK && x == 64 && y == 55);
    assert(cui_chart_point_coordinates(&o, 1, 1, &extra_x, &extra_y) == CUI_PLOT_OK &&
           extra_x == x && extra_y == 37);
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    uint64_t revision = state.revision;
    assert(marker_pixel(pixels, 64, 55) == 255 && marker_pixel(pixels, 64, 56) < 30);
    assert(marker_pixel(pixels, 64, 58) == 0 && marker_pixel(pixels, 64, 40) == 0);

    o.show_dots = true;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK && state.revision == revision + 1);
    assert(marker_pixel(pixels, 64, 58) > 225 && marker_pixel(pixels, 64, 59) == 0);
    assert(marker_pixel(pixels, 67, 58) == 0); /* A circle leaves its corner clear. */
    assert(marker_pixel(pixels, 64, 40) > 150);
    assert(marker_pixel(pixels, 0, 58) > 225 && marker_pixel(pixels, 127, 58) > 225);
    revision = state.revision;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK && state.revision == revision);

    o.logical_width = 64;
    o.logical_height = 50;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK && state.revision == revision + 1);
    assert(marker_pixel(pixels, 64, 62) > 225 && marker_pixel(pixels, 64, 63) == 0);
    assert(marker_pixel(pixels, 71, 62) == 0);
    assert(marker_pixel(pixels, 20, 52) == 0); /* A 2× dot leaves the stroke width alone. */
    o.reveal_enabled = true;
    o.reveal_progress = .5f;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(marker_pixel(pixels, 63, 60) == 255 && marker_pixel(pixels, 64, 60) == 0);
    assert(marker_pixel(pixels, 127, 60) == 0);

    o.logical_width = o.logical_height = 0;
    o.reveal_enabled = false;
    o.extra_series_count = 0;
    o.count = 1;
    o.show_dots = false;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(marker_pixel(pixels, 64, 55) == 0); /* No line segment for one datum. */
    o.show_dots = true;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(marker_pixel(pixels, 64, 58) > 225);
    o.show_dots = false;
    o.layout_mode = CUI_CHART_LAYOUT_LEGACY;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(marker_pixel(pixels, 64, 56) == 255 && marker_pixel(pixels, 64, 58) == 0);
    o.show_dots = true;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    assert(marker_pixel(pixels, 64, 58) > 225);
}
static cui_size measure(void *user, cui_str text, float font, cui_text_style style) {
    (void)user;
    (void)style;
    return (cui_size){text.length * font * .5f, font};
}
static void styled(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    unsigned char pixels[128 * 100 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels, .hovered = SIZE_MAX};
    cui_chart_datum data[] = {{.label = {"A", 1}, .value = 0},
                              {.label = {"B", 1}, .value = 10},
                              {.label = {"C", 1}, .value = 0}};
    cui_chart_options o = {.kind = CUI_CHART_LINE,
                           .data = data,
                           .count = 3,
                           .point_count = 1,
                           .width = 128,
                           .height = 100,
                           .disable_appear = true,
                           .reduced_motion = true,
                           .layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT,
                           .interaction_mode = CUI_PLOT_INTERACTION_CURRENT_FRAME};
    for (unsigned mode = 0; mode < 2; mode++) {
        o.layout_mode = mode ? CUI_CHART_LAYOUT_LEGACY : CUI_CHART_LAYOUT_SOURCE_POINT;
        if (mode)
            o.point_count = 3;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 20, .y = 20}));
        assert(cui_begin_frame(ui, 200, 150, .016f));
        assert(cui_chart(ui, 1, &state, &o, cui_string("Chart")));
        cui_draw_list draw = cui_end_frame(ui);
        bool first = false, last = false, crosshair = false;
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *c = &draw.commands[i];
            if (c->type == CUI_DRAW_RECT && c->bounds.w == 1 && c->bounds.y == 78) {
                assert(c->bounds.h == (mode ? 2 : 4));
                crosshair = true;
            }
            if (c->type != CUI_DRAW_TEXT || c->text.length != 1 ||
                c->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD)
                continue;
            if (c->text.data[0] == 'A') {
                assert(c->bounds.x == 0);
                first = true;
            } else if (c->text.data[0] == 'C') {
                assert(c->bounds.x == 123);
                last = true;
            } else
                continue;
            assert(c->bounds.y == (mode ? 86 : 88));
        }
        assert(first && last && crosshair && cui_last_error(ui) == 0);
    }
    assert(cui_begin_frame(ui, 200, 150, .016f));
    uint64_t revision = state.revision;
    o.layout_mode = (cui_chart_layout_mode)99;
    assert(!cui_chart(ui, 1, &state, &o, cui_string("Chart")));
    assert(state.revision == revision);
    assert(cui_end_frame(ui).count == 0);
    cui_destroy(ui);
}
static unsigned fitted_labels(cui_context *ui, cui_chart_state *state,
                              const cui_chart_options *options, bool fit, bool vertical) {
    assert(cui_begin_frame(ui, 520, 200, .016f));
    if (fit)
        assert(cui_chart_with_category_fit_v1(ui, 1, state, options, cui_string("Chart")));
    else
        assert(cui_chart(ui, 1, state, options, cui_string("Chart")));
    cui_draw_list draw = cui_end_frame(ui);
    unsigned mask = 0;
    float previous = -4;
    for (size_t i = 0; i < draw.count; i++) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        for (size_t label = 0; label < options->count; label++) {
            cui_str text = options->data[label].label;
            if (cmd->text.length != text.length || memcmp(cmd->text.data, text.data, text.length))
                continue;
            assert(!(mask & (1u << label)));
            mask |= 1u << label;
            if (fit && !options->x_tick_margin && !options->custom_x_tick_count &&
                !options->x_tick_count) {
                float start = vertical ? cmd->bounds.y : cmd->bounds.x;
                float end = start + (vertical ? cmd->bounds.h : cmd->bounds.w);
                assert(start + .01f >= previous + 4 &&
                       end <= (vertical ? options->logical_height : options->logical_width) + .01f);
                previous = end;
            }
        }
    }
    assert(cui_last_error(ui) == CUI_OK);
    return mask;
}

static void category_fitting(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[440 * 240 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels, .hovered = SIZE_MAX};
    cui_chart_datum data[] = {
        {.label = cui_string("First week"), .value = 4, .open = 3, .high = 5, .low = 1, .close = 4},
        {.label = cui_string("Second week"),
         .value = 5,
         .open = 4,
         .high = 8,
         .low = 2,
         .close = 5},
        {.label = cui_string("Regional launches"),
         .value = 9,
         .open = 5,
         .high = 9,
         .low = 4,
         .close = 9},
        {.label = cui_string("Final week"),
         .value = 7,
         .open = 9,
         .high = 10,
         .low = 6,
         .close = 7},
    };
    cui_chart_options options = {.kind = CUI_CHART_LINE,
                                 .data = data,
                                 .count = 4,
                                 .width = 320,
                                 .height = 200,
                                 .logical_width = 160,
                                 .logical_height = 100,
                                 .data_revision = 1,
                                 .noninteractive = true,
                                 .disable_appear = true,
                                 .layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT};
    assert(fitted_labels(ui, &state, &options, false, false) == 15);
    uint64_t revision = state.revision;
    assert(fitted_labels(ui, &state, &options, true, false) == 9);
    assert(state.revision == revision);
    options.logical_width = 420;
    assert(fitted_labels(ui, &state, &options, true, false) == 15);
    options.logical_width = 75;
    assert(fitted_labels(ui, &state, &options, true, false) == 1);
    options.logical_width = 160;
    options.x_tick_margin = 1;
    assert(fitted_labels(ui, &state, &options, true, false) == 15);
    options.x_tick_margin = 0;
    options.custom_x_tick_count = true;
    assert(fitted_labels(ui, &state, &options, true, false) == 0);
    options.custom_x_tick_count = false;
    options.hide_x_axis = true;
    assert(fitted_labels(ui, &state, &options, true, false) == 0);
    options.hide_x_axis = false;

    options.kind = CUI_CHART_AREA;
    assert(fitted_labels(ui, &state, &options, true, false) == 9);
    options.layout_mode = CUI_CHART_LAYOUT_LEGACY;
    const cui_chart_kind banded[] = {CUI_CHART_BAR, CUI_CHART_CANDLESTICK};
    for (size_t i = 0; i < sizeof banded / sizeof banded[0]; i++) {
        options.kind = banded[i];
        options.logical_width = 420;
        assert(fitted_labels(ui, &state, &options, true, false) == 15);
        options.logical_width = 160;
        unsigned narrow = fitted_labels(ui, &state, &options, true, false);
        assert(narrow > 0 && narrow < 15);
    }
    options.kind = CUI_CHART_BAR;
    options.bar_alignment = CUI_CHART_BAR_LEFT;
    options.logical_width = 320;
    options.logical_height = 120;
    assert(fitted_labels(ui, &state, &options, true, true) == 15);
    options.logical_height = 48;
    unsigned short_axis = fitted_labels(ui, &state, &options, true, true);
    assert(short_axis > 0 && short_axis < 15);
    cui_destroy(ui);
}

typedef struct {
    double values[16];
    unsigned count;
} tick_probe;

static size_t format_axis_value(double value, char *out, size_t capacity, void *user) {
    tick_probe *probe = user;
    assert(probe->count < sizeof probe->values / sizeof probe->values[0]);
    unsigned index = probe->count++;
    probe->values[index] = value;
    int length = snprintf(out, capacity, "V%02u units", index);
    assert(length > 0 && (size_t)length < capacity);
    return (size_t)length;
}

static unsigned value_labels(cui_context *ui, cui_chart_state *state,
                             const cui_chart_options *options, uint32_t fit, bool horizontal,
                             bool reversed) {
    tick_probe *probe = options->format_user;
    probe->count = 0;
    assert(cui_begin_frame(ui, 590, 420, .016f));
    assert(cui_chart_with_axis_fit_v1(ui, 1, state, options, cui_string("Values"), fit));
    cui_draw_list draw = cui_end_frame(ui);
    unsigned mask = 0;
    float previous = -4;
    for (size_t i = 0; i < draw.count; i++) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type != CUI_DRAW_TEXT || cmd->text.length < 3 || cmd->text.data[0] != 'V')
            continue;
        unsigned tick =
            (unsigned)(cmd->text.data[1] - '0') * 10 + (unsigned)(cmd->text.data[2] - '0');
        assert(tick < options->tick_count && !(mask & (1u << tick)));
        mask |= 1u << tick;
        if (fit & CUI_CHART_FIT_VALUE_V1) {
            float extent = horizontal ? options->logical_width : options->logical_height;
            float start = horizontal ? cmd->bounds.x : cmd->bounds.y;
            float span = horizontal ? cmd->bounds.w : cmd->bounds.h;
            if (reversed)
                start = extent - (start + span);
            assert(start + .01f >= previous + 4 && start + span <= extent + .01f);
            previous = start + span;
        }
    }
    assert(probe->count == options->tick_count && cui_last_error(ui) == CUI_OK);
    return mask;
}

static void value_axis_fitting(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[360 * 260 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels, .hovered = SIZE_MAX};
    const cui_chart_datum data[] = {{.value = -3, .open = 3, .high = 5, .low = 1, .close = 4},
                                    {.value = 5, .open = 4, .high = 8, .low = 2, .close = 5},
                                    {.value = 9, .open = 5, .high = 9, .low = 4, .close = 9}};
    tick_probe probe;
    const unsigned all = (1u << 7) - 1;
    cui_chart_options o = {.kind = CUI_CHART_LINE,
                           .data = data,
                           .count = 3,
                           .width = 320,
                           .height = 200,
                           .logical_width = 180,
                           .logical_height = 80,
                           .data_revision = 1,
                           .noninteractive = true,
                           .disable_appear = true,
                           .hide_x_axis = true,
                           .show_y_axis = true,
                           .value_axis_gutter = 110,
                           .tick_count = 7,
                           .y_tick_format = format_axis_value,
                           .format_user = &probe};
    assert(value_labels(ui, &state, &o, 0, false, false) == all);
    uint64_t revision = state.revision;
    double baseline[7];
    memcpy(baseline, probe.values, sizeof baseline);
    unsigned short_axis = value_labels(
        ui, &state, &o, CUI_CHART_FIT_VALUE_V1 | CUI_CHART_FIT_CATEGORY_V1, false, false);
    assert(short_axis < all && (short_axis & 1u) && (short_axis & (1u << 6)));
    assert(memcmp(baseline, probe.values, sizeof baseline) == 0 && state.revision == revision);
    o.logical_height = 260;
    assert(value_labels(ui, &state, &o, CUI_CHART_FIT_VALUE_V1, false, false) == all);
    o.logical_height = 80;
    o.y_axis_inside = true;
    o.kind = CUI_CHART_AREA;
    short_axis = value_labels(ui, &state, &o, CUI_CHART_FIT_VALUE_V1, false, false);
    assert(short_axis > 1 && short_axis < all);

    o.kind = CUI_CHART_BAR;
    o.logical_height = 130;
    o.y_axis_inside = false;
    const cui_chart_bar_alignment alignments[] = {CUI_CHART_BAR_LEFT, CUI_CHART_BAR_RIGHT};
    for (size_t i = 0; i < sizeof alignments / sizeof alignments[0]; i++) {
        o.bar_alignment = alignments[i];
        assert(value_labels(ui, &state, &o, 0, true, i != 0) == all);
        unsigned narrow = value_labels(ui, &state, &o, CUI_CHART_FIT_VALUE_V1, true, i != 0);
        assert(narrow < all && (narrow & 1u) && (narrow & (1u << 6)));
        o.logical_width = 520;
        assert(value_labels(ui, &state, &o, CUI_CHART_FIT_VALUE_V1, true, i != 0) == all);
        o.logical_width = 180;
    }

    o.kind = CUI_CHART_CANDLESTICK;
    assert(value_labels(ui, &state, &o, CUI_CHART_FIT_VALUE_V1, false, false) != 0);
    assert(cui_begin_frame(ui, 590, 420, .016f));
    revision = state.revision;
    assert(!cui_chart_with_axis_fit_v1(ui, 1, &state, &o, cui_string("Values"), UINT32_MAX));
    assert(state.revision == revision && cui_end_frame(ui).count == 0);
    cui_destroy(ui);
}

static void banded_caption_layout(cui_chart_kind kind, cui_chart_bar_alignment alignment) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[440 * 200 * 4], nominal[sizeof pixels];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels, .hovered = SIZE_MAX};
    const cui_chart_datum data[] = {
        {.label = {"A", 1}, .value = -3, .open = 3, .high = 5, .low = 1, .close = 4},
        {.label = {"B", 1}, .value = 5, .open = 4, .high = 8, .low = 2, .close = 5},
        {.label = {"C", 1}, .value = 9, .open = 5, .high = 9, .low = 4, .close = 9},
    };
    const bool top = kind == CUI_CHART_BAR && alignment == CUI_CHART_BAR_TOP;
    cui_chart_options o = {.kind = kind,
                           .bar_alignment = alignment,
                           .data = data,
                           .count = 3,
                           .width = 440,
                           .height = 200,
                           .logical_width = 220,
                           .logical_height = 100,
                           .data_revision = 1,
                           .background = {0, 0, 0, 255},
                           .series = {{255, 0, 0, 255}},
                           .bullish = {255, 0, 0, 255},
                           .noninteractive = true,
                           .disable_appear = true};
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .font_size = 18,
                                       .line_height = 26};
    /* At 2x, the scoped lane is (26 + 8) * 2 = 68 raster pixels. */
    const unsigned boundary = top ? 68 : 132;
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    memcpy(nominal, pixels, sizeof pixels);
    for (unsigned pass = 0; pass < 3; ++pass) {
        assert(cui_begin_frame(ui, 240, 150, .016f));
        cui_begin_box(ui, 20, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, type));
        o.custom_x_tick_count = pass == 1;
        if (pass == 2)
            o.logical_height = 40;
        assert(cui_chart_render_animated(ui, &state, &o) == CUI_PLOT_OK);
        assert(cui_chart(ui, 21, &state, &o, cui_string("Band chart")));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        unsigned captions = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert(cmd->font_size == 18 && cmd->text.length == 1);
            if (top)
                assert(cmd->bounds.y >= 2 &&
                       cmd->bounds.y + cmd->bounds.h <= boundary / 2.f - 3.9f);
            else
                assert(cmd->bounds.y >= boundary / 2.f + 3.9f &&
                       cmd->bounds.y + cmd->bounds.h <= 98);
            ++captions;
        }
        assert(captions == (pass == 0 ? 3u : 0u));
        unsigned marks = 0;
        if (pass == 0)
            for (unsigned y = 0; y < o.height; ++y)
                for (unsigned x = 0; x < o.width; ++x) {
                    unsigned char *p = pixels + (y * o.width + x) * 4;
                    if ((top && y < boundary) || (!top && y > boundary + 1))
                        assert(!p[0] && !p[1] && !p[2]);
                    marks += p[0] == 255;
                }
        if (pass == 0)
            assert(memcmp(pixels, nominal, sizeof pixels) && marks > 50);
        else
            assert(!memcmp(pixels, nominal, sizeof pixels));
    }
    cui_destroy(ui);
}

static const cui_text_defaults_v2 fitted_caption_type = {
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_FAMILY |
              CUI_TEXT_DEFAULT_WEIGHT,
    .font_size = 14,
    .line_height = 24,
    .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
};

static bool caption_matches(cui_str text, const char *expected) {
    return text.length == strlen(expected) && !memcmp(text.data, expected, text.length);
}

static void assert_caption_type_and_bounds(const cui_draw_command *cmd, float width, float height,
                                           float leading) {
    assert(cmd->font_size == 14 && cmd->text_style.family == 7 &&
           cmd->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
    assert(cmd->bounds.x >= -.01f && cmd->bounds.x + cmd->bounds.w <= width + .01f);
    const float top = cmd->bounds.y - leading * .5f;
    assert(top >= -.01f && top + cmd->bounds.h <= height + .01f);
}

static void scoped_radar_captions(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[640 * 360 * 4], nominal[sizeof pixels];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    const cui_chart_datum data[] = {{.label = {"North", 5}, .value = 4},
                                    {.label = {"Release readiness", 17}, .value = 5},
                                    {.label = {"South", 5}, .value = 7},
                                    {.label = {"West", 4}, .value = 6}};
    cui_chart_options o = {.kind = CUI_CHART_RADAR,
                           .data = data,
                           .count = 4,
                           .width = 640,
                           .height = 360,
                           .logical_width = 360,
                           .logical_height = 180,
                           .data_revision = 1,
                           .radar_outer_radius = 50,
                           .radar_label_color = {255, 40, 50, 255},
                           .series = {{80, 120, 200, 255}},
                           .noninteractive = true,
                           .disable_appear = true};
    assert(cui_chart_render(&state, &o) == CUI_PLOT_OK);
    memcpy(nominal, pixels, sizeof pixels);
    float east_y = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1)
            o.logical_width = 110;
        if (pass == 2)
            o.logical_height = 50;
        assert(cui_begin_frame(ui, 390, 200, .016f));
        cui_begin_box(ui, 20, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, fitted_caption_type));
        assert(cui_chart(ui, 21, &state, &o, cui_string("Readiness")));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        bool north = false, south = false, full = false, shortened = false;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert_caption_type_and_bounds(cmd, o.logical_width, o.logical_height,
                                           cmd->bounds.h - cmd->font_size);
            assert(cmd->color.r == 255 && cmd->color.g == 40);
            north |= caption_matches(cmd->text, "North");
            south |= caption_matches(cmd->text, "South");
            full |= caption_matches(cmd->text, "Release readiness");
            if (caption_matches(cmd->text, "Release readiness"))
                east_y = cmd->bounds.y;
            if (caption_matches(cmd->text, "…")) {
                assert(cmd->bounds.x >= o.logical_width / 2 + 10);
                assert(cmd->bounds.h == fitted_caption_type.line_height);
                if (pass == 1)
                    assert(fabsf(cmd->bounds.y - east_y) < .01f);
                shortened = true;
            }
        }
        assert(north == (pass < 2) && south == (pass < 2));
        assert(full == (pass == 0) && shortened == (pass > 0));
        assert(!memcmp(pixels, nominal, sizeof pixels));
    }
    cui_destroy(ui);
}

static void scoped_passive_legend(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[400 * 100 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    const cui_chart_datum data[] = {{.value = 2}, {.value = 4}};
    const double values[] = {3, 5};
    const cui_chart_series extra[] = {
        {.name = {"Plan", 4}, .values = values, .count = 2, .color = {255, 40, 50, 255}},
        {.name = {"Planned service capacity", 24},
         .values = values,
         .count = 2,
         .color = {150, 70, 200, 255}},
        {.name = {"Later", 5}, .values = values, .count = 2, .color = {150, 200, 50, 255}},
    };
    cui_chart_options o = {.kind = CUI_CHART_LINE,
                           .data = data,
                           .count = 2,
                           .extra_series = extra,
                           .extra_series_count = 3,
                           .width = 400,
                           .height = 100,
                           .logical_width = 200,
                           .logical_height = 54,
                           .data_revision = 1,
                           .hide_x_axis = true,
                           .noninteractive = true,
                           .disable_appear = true};
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1)
            o.kind = CUI_CHART_AREA;
        if (pass == 2)
            o.hide_legend = true;
        assert(cui_begin_frame(ui, 220, 100, .016f));
        cui_begin_box(ui, 30, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, fitted_caption_type));
        assert(cui_chart(ui, 31, &state, &o, cui_string("Usage")));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        bool first = false, shortened = false;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert(pass < 2 && cmd->bounds.x >= o.logical_width / 2);
            assert_caption_type_and_bounds(cmd, o.logical_width - 2, o.logical_height,
                                           cmd->bounds.h - cmd->font_size);
            if (cmd->color.r == 255) {
                assert(caption_matches(cmd->text, "Plan") && cmd->bounds.y < 14);
                first = true;
            } else {
                assert(cmd->color.b == 200 && cmd->bounds.y >= 28);
                assert(!caption_matches(cmd->text, "Planned service capacity"));
                shortened |= caption_matches(cmd->text, "…");
            }
        }
        assert(first == (pass < 2) && shortened == (pass < 2));
    }
    cui_destroy(ui);
}

typedef struct {
    float center, left, right;
    bool right_side, ellipsis;
} pie_test_caption;

static void assert_pie_caption_leader(const cui_chart_options *o, const unsigned char *pixels,
                                      pie_test_caption caption) {
    const float x = caption.right_side ? caption.left - 4 : caption.right + 4;
    const unsigned column = (unsigned)lroundf(x * o->width / o->logical_width);
    const unsigned row = (unsigned)lroundf(caption.center * o->height / o->logical_height);
    assert(column > 0 && column + 1 < o->width && row > 0 && row + 1 < o->height);
    bool leader = false;
    for (unsigned y = row - 1; y <= row + 1; ++y)
        for (unsigned x = column - 1; x <= column + 1; ++x)
            leader |= pixels[(y * o->width + x) * 4 + 1] > 0;
    assert(leader);
}

static cui_color pie_test_leader_color(const cui_chart_datum *datum, size_t index, void *user) {
    (void)datum;
    (void)user;
    return (cui_color){0, 255, (unsigned char)(index + 1), 255};
}

static void scoped_pie_captions(cui_plot_interaction_mode interaction, unsigned density) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[340 * 160 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    cui_chart_datum data[12];
    for (size_t i = 0; i < 12; ++i)
        data[i] = (cui_chart_datum){.label = cui_string("Readiness report\nSecond line"),
                                    .value = 10,
                                    .color = {180, 0, 0, 255}};
    cui_chart_options o = {.kind = CUI_CHART_PIE,
                           .interaction_mode = interaction,
                           .data = data,
                           .count = 12,
                           .width = 170 * density,
                           .height = 80 * density,
                           .logical_width = 170,
                           .logical_height = 80,
                           .data_revision = 1,
                           .pie_show_labels = true,
                           .pie_outer_radius = 36 * density,
                           .pie_label_gap = 10 * density,
                           .pie_label_color = {255, 40, 50, 255},
                           .pie_label_line_color_fn = pie_test_leader_color,
                           .background = {0, 0, 0, 255},
                           .reveal_enabled = true,
                           .reveal_progress = 1};
    const cui_chart_hit nominal = cui_chart_hit_test(&o, 104, 35);
    assert(nominal.valid && nominal.hovered < o.count);
    uint64_t previous_revision = 0;
    for (unsigned pass = 0; pass < 6; ++pass) {
        cui_text_defaults_v2 type = fitted_caption_type;
        if (pass == 1)
            o.logical_height = 205;
        if (pass == 2)
            type.line_height = 46;
        if (pass == 3)
            o.reveal_progress = .7f;
        if (pass == 4)
            o.reveal_progress = .85f;
        if (pass == 5) {
            type.line_height = 230;
            o.reveal_progress = 1;
        }
        assert(cui_begin_frame(ui, 185, 225, .016f));
        cui_begin_box(ui, 40, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, type));
        assert(cui_chart(ui, 41, &state, &o, cui_string("Project distribution")));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(state.revision > previous_revision);
        previous_revision = state.revision;
        const cui_chart_hit same_sector = cui_chart_hit_test(&o, 104, 35 * o.logical_height / 80);
        assert(same_sector.valid && same_sector.hovered == nominal.hovered &&
               same_sector.value == nominal.value);

        pie_test_caption captions[12];
        size_t count = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert_caption_type_and_bounds(cmd, o.logical_width, o.logical_height, 0);
            assert(cmd->bounds.h == type.line_height && cmd->color.r == 255);
            assert(pass == 4 ? (cmd->color.a >= 126 && cmd->color.a <= 129) : cmd->color.a == 255);
            assert(!memchr(cmd->text.data, '\n', cmd->text.length));
            const float center = cmd->bounds.y + cmd->bounds.h / 2;
            const bool right_side = cmd->bounds.x > o.logical_width / 2;
            size_t row = 0;
            while (row < count && (captions[row].right_side != right_side ||
                                   fabsf(captions[row].center - center) > .01f))
                ++row;
            if (row == count) {
                assert(count < 12);
                captions[count++] = (pie_test_caption){.center = center,
                                                       .left = cmd->bounds.x,
                                                       .right = cmd->bounds.x + cmd->bounds.w,
                                                       .right_side = right_side};
            }
            pie_test_caption *caption = &captions[row];
            caption->left = fminf(caption->left, cmd->bounds.x);
            caption->right = fmaxf(caption->right, cmd->bounds.x + cmd->bounds.w);
            caption->ellipsis |= caption_matches(cmd->text, "…");
        }
        const unsigned expected[] = {6, 12, 8, 0, 12, 0};
        assert(count == expected[pass]);
        for (size_t i = 0; i < count; ++i) {
            assert(captions[i].ellipsis);
            assert_pie_caption_leader(&o, pixels, captions[i]);
            for (size_t j = 0; j < i; ++j)
                if (captions[j].right_side == captions[i].right_side)
                    assert(fabsf(captions[i].center - captions[j].center) >=
                           type.line_height + 1.9f);
        }
        if (pass != 4) {
            size_t leaders = 0;
            bool seen[12] = {0};
            for (size_t i = 0; i < (size_t)o.width * o.height; ++i) {
                unsigned char *pixel = pixels + i * 4;
                if (!pixel[1])
                    continue;
                assert(pixel[1] == 255 && pixel[2] >= 1 && pixel[2] <= 12);
                leaders += !seen[pixel[2] - 1];
                seen[pixel[2] - 1] = true;
            }
            assert(leaders == count);
        }
    }
    cui_destroy(ui);
}

static void scoped_bar_value_captions(cui_chart_bar_alignment alignment) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128,
                                              .max_commands = 1024,
                                              .frame_bytes = 65536,
                                              .measure_styled = measure});
    assert(ui);
    static unsigned char pixels[480 * 320 * 4];
    cui_chart_state state = {.pixels = pixels, .byte_capacity = sizeof pixels};
    const cui_chart_datum data[] = {
        {.label = {"Lost", 4}, .value = -9, .color = {210, 0, 0, 255}},
        {.label = {"Gained", 6}, .value = 9, .color = {210, 0, 0, 255}}};
    cui_chart_options o = {.kind = CUI_CHART_BAR,
                           .bar_alignment = alignment,
                           .data = data,
                           .count = 2,
                           .width = 480,
                           .height = 320,
                           .logical_width = 240,
                           .logical_height = 160,
                           .data_revision = 1,
                           .show_bar_values = true,
                           .bar_label_color = {255, 40, 50, 255},
                           .foreground = {255, 255, 255, 255},
                           .background = {0, 0, 0, 255},
                           .noninteractive = true,
                           .hide_grid = true,
                           .disable_appear = true};
    const bool top = alignment == CUI_CHART_BAR_TOP;
    cui_plot_rect raw;
    assert(cui_chart_bar_bounds(&o, 1, &raw) == CUI_PLOT_OK);
    assert(top ? raw.y_max == 308 : raw.y_min == 12);
    uint64_t previous_revision = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        if (pass == 1)
            o.logical_height = 44;
        if (pass == 2) {
            o.logical_height = 160;
            o.hide_x_axis = true;
        }
        assert(cui_begin_frame(ui, 260, 185, .016f));
        cui_begin_box(ui, 50, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, fitted_caption_type));
        assert(cui_chart_render_animated(ui, &state, &o) == CUI_PLOT_OK);
        assert(cui_chart(ui, 51, &state, &o, cui_string("Signed totals")));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && state.revision > previous_revision);
        previous_revision = state.revision;
        const float category = pass == 2 ? 0 : 32;
        const float near = top ? category + 28 : o.logical_height - category - 28;
        const float far = top ? o.logical_height - 28 : 28;
        unsigned categories = 0, values = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert_caption_type_and_bounds(cmd, o.logical_width, o.logical_height, 0);
            if (cmd->color.g == 40) {
                const bool negative = caption_matches(cmd->text, "-9");
                assert(negative || caption_matches(cmd->text, "9"));
                assert(pass != 1);
                const bool above = top == negative;
                const float tip = negative ? near : far;
                assert(above ? cmd->bounds.y + cmd->bounds.h <= tip - 1.99f
                             : cmd->bounds.y >= tip + 1.99f);
                ++values;
            } else {
                assert(pass == 0);
                assert(top ? cmd->bounds.y + cmd->bounds.h <= category - 3.99f
                           : cmd->bounds.y >= o.logical_height - category + 3.99f);
                ++categories;
            }
        }
        assert(categories == (pass == 0 ? 2u : 0u));
        assert(values == (pass == 1 ? 0u : 2u));
        if (pass != 1) {
            for (size_t i = 0; i < 2; ++i) {
                const float y = i ? far : near;
                const bool above = top == (i == 0);
                const unsigned outside = (unsigned)(y * 2 + (above ? -2 : 2));
                const unsigned inside = (unsigned)(y * 2 + (above ? 2 : -2));
                float center;
                assert(cui_chart_bar_band_center(&o, i, &center) == CUI_PLOT_OK);
                const unsigned column = (unsigned)center;
                assert(!pixels[(outside * o.width + column) * 4]);
                assert(pixels[(inside * o.width + column) * 4] == 210);
            }
        }
    }
    cui_destroy(ui);
}

int main(void) {
    geometry();
    line_markers();
    styled();
    category_fitting();
    value_axis_fitting();
    banded_caption_layout(CUI_CHART_BAR, CUI_CHART_BAR_BOTTOM);
    banded_caption_layout(CUI_CHART_BAR, CUI_CHART_BAR_TOP);
    banded_caption_layout(CUI_CHART_CANDLESTICK, CUI_CHART_BAR_BOTTOM);
    scoped_radar_captions();
    scoped_passive_legend();
    scoped_pie_captions(CUI_PLOT_INTERACTION_LEGACY, 1);
    scoped_pie_captions(CUI_PLOT_INTERACTION_CURRENT_FRAME, 2);
    scoped_bar_value_captions(CUI_CHART_BAR_BOTTOM);
    scoped_bar_value_captions(CUI_CHART_BAR_TOP);
    return 0;
}
