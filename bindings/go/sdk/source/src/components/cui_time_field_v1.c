/* SPDX-License-Identifier: MIT */
#include "../base/cui_time_field_v1_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_text_defaults_internal.h"
#include "cui_time_field_presentation_internal.h"
#include <float.h>
#include <math.h>
#include <string.h>

enum { CUI_TFW_GAP = 4, CUI_TFW_CELL_PADDING = 2 };

typedef struct {
    float number, period;
} cui_tfw_cell_widths;

static cui_control_label_type cui_tfw_typography(cui_context *ui, const cui_theme *theme,
                                                 cui_text_defaults_v2 defaults,
                                                 const cui_design_metrics *design) {
    cui_control_label_type type = {.size = design ? design->font_size : theme->font_size};
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        type = cui_control_label_typography(ui, defaults, type.size, 0, !design);
        type.line_height = fmaxf(1, cui_control_label_line_extent(ui, type));
    }
    return type;
}

static cui_tfw_cell_widths cui_tfw_measure_cells(cui_context *ui, const cui_time_locale_v1 *locale,
                                                 cui_control_label_type type, bool period) {
    cui_tfw_cell_widths widths = {0};
    for (unsigned n = 0; n < 100; n++) {
        char buffer[32];
        const cui_str a = locale->digits[n / 10], b = locale->digits[n % 10];
        memcpy(buffer, a.data, a.length);
        memcpy(buffer + a.length, b.data, b.length);
        const cui_size size =
            cui_measure_text_ex(ui, (cui_str){buffer, a.length + b.length}, type.size, type.style);
        widths.number = fmaxf(widths.number, size.width);
    }
    if (period)
        widths.period = fmaxf(cui_measure_text_ex(ui, locale->am, type.size, type.style).width,
                              cui_measure_text_ex(ui, locale->pm, type.size, type.style).width);
    return widths;
}

static bool cui_tfw_separator_width(cui_context *ui, cui_str separator, cui_control_label_type type,
                                    float *out) {
    if (type.style.letter_spacing != 0)
        return cui_core_preferred_paragraph_width(ui, separator, type.size, type.line_height,
                                                  type.style, false, out);
    return cui_core_preferred_text_width(ui, separator, type.size, type.line_height, type.style,
                                         out);
}

bool cui_time_field_preferred_width(cui_context *ui, const cui_theme *theme,
                                    const cui_time_field_options_v1 *options,
                                    cui_text_defaults_v2 defaults, float *out) {
    cui_time_locale_v1 ascii;
    cui_time_locale_init_v1(&ascii);
    const cui_time_locale_v1 *locale = options->text.locale ? options->text.locale : &ascii;
    const cui_control_label_type type = cui_tfw_typography(ui, theme, defaults, NULL);
    const bool period = options->text.cycle == CUI_TIME_TEXT_H12;
    const unsigned separators = options->text.precision == CUI_TIME_TEXT_SECOND ? 2 : 1;
    float separator, period_separator = 0;
    if (!cui_tfw_separator_width(ui, locale->separator, type, &separator) ||
        (period && !cui_tfw_separator_width(ui, locale->period_separator, type, &period_separator)))
        return false;

    const cui_tfw_cell_widths cells = cui_tfw_measure_cells(ui, locale, type, period);
    *out = 2 * truncf(theme->padding) +
           (separators + 1) * (cells.number + 2 * CUI_TFW_CELL_PADDING) + separators * separator +
           2 * separators * CUI_TFW_GAP;
    if (period)
        *out += cells.period + 2 * CUI_TFW_CELL_PADDING + period_separator + 2 * CUI_TFW_GAP;
    return isfinite(*out);
}

bool cui_time_field_preferred_height(cui_context *ui, const cui_theme *theme, cui_time value,
                                     const cui_time_field_options_v1 *options,
                                     cui_text_defaults_v2 defaults, float *out) {
    const cui_control_label_type type = cui_tfw_typography(ui, theme, defaults, NULL);
    const float inset = 2 * truncf(fminf(theme->padding, 65535));
    if (type.line_height > 0) {
        *out = inset + type.line_height + 2 * CUI_TFW_CELL_PADDING;
        return isfinite(*out);
    }
    if (!cui_time_valid(value))
        return false;
    cui_time_locale_v1 ascii;
    cui_time_locale_init_v1(&ascii);
    const cui_time_locale_v1 *locale = options->text.locale ? options->text.locale : &ascii;
    const bool period = options->text.cycle == CUI_TIME_TEXT_H12;
    float tallest;
    if (!cui_core_measure_fitting_text_height(ui, locale->separator, type.size, 0, type.style,
                                              FLT_MAX, &tallest))
        return false;
    if (period) {
        float height;
        if (!cui_core_measure_fitting_text_height(ui, locale->period_separator, type.size, 0,
                                                  type.style, FLT_MAX, &height))
            return false;
        tallest = fmaxf(tallest, height);
    }
    cui_tfw_cell_widths cells = {0};
    bool measured_cells = false;
    for (unsigned i = 0; i <= CUI_TIME_FIELD_PERIOD_V1; ++i) {
        if ((i == CUI_TIME_FIELD_SECOND_V1 && !options->text.precision) ||
            (i == CUI_TIME_FIELD_PERIOD_V1 && !period))
            continue;
        char text[32];
        const cui_str label = cui_time_field_v1_value_label(value, options, locale, i, text);
        float width = FLT_MAX;
        /* Only space-delimited labels need a finite width to measure soft
         * wrapping. Hard line breaks are measured at any width. */
        if (memchr(label.data, ' ', label.length)) {
            if (!measured_cells) {
                cells = cui_tfw_measure_cells(ui, locale, type, period);
                measured_cells = true;
            }
            width = fmaxf(1, i == CUI_TIME_FIELD_PERIOD_V1 ? cells.period : cells.number);
        }
        float height;
        if (!cui_core_measure_fitting_text_height(ui, label, type.size, 0, type.style, width,
                                                  &height))
            return false;
        tallest = fmaxf(tallest, height + 2 * CUI_TFW_CELL_PADDING);
    }
    *out = inset + tallest;
    return isfinite(*out);
}

static bool cui_tfw_theme(const cui_theme *t) {
    return t && isfinite(t->font_size) && t->font_size > 0 && isfinite(t->padding) &&
           t->padding >= 0 && isfinite(t->radius) && t->radius >= 0;
}
static void cui_tfw_ime_anchor(cui_context *ui, cui_id child, float x, float y, float height) {
    /* A private anchor leaves the public cell available to application bounds tracking. */
    cui_id anchor = child ^ UINT64_C(0xc678858a17bd9932);
    cui_begin_absolute_box(ui, anchor, (cui_box){0}, (cui_rect){x, y, 1, height});
    cui_end_box(ui);
    (void)cui_set_text_input_geometry_rect(ui, child, anchor, height);
}
static void cui_tfw_paint_label(cui_context *ui, cui_str text, cui_color ink,
                                cui_control_label_type type, bool single_line) {
    if (single_line)
        cui_text_line(ui, text, type.size, ink, type.line_height, type.style);
    else
        cui_text(ui, text, type.size, ink);
}
static void cui_tfw_paint(cui_context *ui, cui_id id, const cui_theme *theme,
                          const cui_time_field_state_v1 *s, const cui_time *t,
                          const cui_time_field_options_v1 *o, const cui_design_metrics *design,
                          bool ordered) {
    cui_time_locale_v1 ascii;
    cui_time_locale_init_v1(&ascii);
    const cui_time_locale_v1 *l = o->text.locale ? o->text.locale : &ascii;
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const bool scoped = (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) != 0;
    const cui_control_label_type type = cui_tfw_typography(ui, theme, defaults, design);
    const cui_tfw_cell_widths widths = cui_tfw_measure_cells(ui, l, type, o->text.cycle);
    bool invalid = (o->flags & CUI_TIME_FIELD_OWNER_INVALID_V1) ||
                   s->validation != CUI_TIME_TEXT_OK ||
                   cui_time_validate_v1(*t, &o->text) == CUI_TIME_TEXT_OUT_OF_RANGE;
    bool ime = (o->flags & CUI_TIME_FIELD_IME_V1) != 0;
    cui_id composing = 0;
    cui_str preedit = ime ? cui_time_field_preedit_v1(ui, id, &composing) : (cui_str){0};
    bool disabled = (o->flags & CUI_TIME_FIELD_DISABLED_V1) != 0;
    cui_id focus = cui_focused(ui);
    cui_box field = {.row = true,
                     .gap = CUI_TFW_GAP,
                     .padding = theme->padding,
                     .radius = theme->radius,
                     .background = theme->surface,
                     .border = invalid ? theme->danger : theme->border,
                     .border_width = 1};
    bool active = (!design && !ordered) || (!disabled && cui_pointer_scope_allowed(ui, 0));
    float cell_padding = CUI_TFW_CELL_PADDING;
    const float cell_height = design ? fmaxf(design->line_height, type.line_height)
                                     : type.line_height + 2 * CUI_TFW_CELL_PADDING;
    if (scoped)
        field.align_y = CUI_ALIGN_CENTER;
    if (design) {
        field.height = design->control_height + (cell_height - design->line_height);
        field.fixed_height = true;
        field.align_y = CUI_ALIGN_CENTER;
        field.gap = design->gap * .5f;
        field.custom_padding = true;
        field.padding_edges =
            (cui_border_edges){.left = design->padding_x, .right = design->padding_x};
        field.custom_opacity = disabled;
        field.opacity = .5f;
        field.background = theme->input_background;
        field.border = invalid ? theme->danger : theme->input;
        cell_padding = fminf(6, fmaxf(2, field.gap));
    }
    cui_begin_box(ui, id, field);
    for (unsigned i = 0; i < 4; i++) {
        if ((i == 2 && !o->text.precision) || (i == 3 && !o->text.cycle))
            continue;
        if (i == 3)
            cui_tfw_paint_label(ui, l->period_separator, theme->muted, type, scoped);
        cui_id child = cui_time_segment_id(id, i);
        bool focused = (ordered ? focus == id && s->segment == i : focus == child) && active;
        if (design && focused && !theme->hide_focus_ring) {
            float r = theme->radius;
            (void)cui_set_outline(ui, 2, theme->focus, (cui_corner_radii){r, r, r, r});
        }
        bool show_preedit = child == composing && preedit.length;
        float cell_width = i == 3 ? widths.period : widths.number;
        cui_box cell = {.width = cell_width + 2 * cell_padding,
                        .padding = CUI_TFW_CELL_PADDING,
                        .radius = theme->radius,
                        .clip = show_preedit,
                        .background = focused ? theme->primary : theme->surface};
        if (design || scoped) {
            cell.align_x = CUI_ALIGN_CENTER;
            cell.align_y = CUI_ALIGN_CENTER;
            cell.height = cell_height;
            cell.fixed_height = true;
        }
        if (design) {
            cell.radius *= .5f;
            cell.custom_padding = true;
            cell.padding_edges = (cui_border_edges){.left = cell_padding, .right = cell_padding};
            cell.background = focused ? theme->selection : (cui_color){0};
        }
        cui_begin_box(ui, child, cell);
        char buffer[32];
        cui_str label = show_preedit ? preedit : cui_time_field_v1_value_label(*t, o, l, i, buffer);
        cui_color foreground = disabled             ? theme->muted
                               : focused && !design ? theme->on_primary
                                                    : theme->text;
        const bool publish_ime =
            ime && focused &&
            !(o->flags & (CUI_TIME_FIELD_DISABLED_V1 | CUI_TIME_FIELD_READONLY_V1)) &&
            cui_frame_sequence(ui) && cui_pointer_scope_allowed(ui, 0);
        if (scoped) {
            float text_width =
                fminf(cell_width, cui_measure_text_ex(ui, label, type.size, type.style).width);
            cui_begin_box(ui, 0,
                          (cui_box){.width = text_width,
                                    .height = type.line_height,
                                    .fixed_width = true,
                                    .fixed_height = true});
            cui_tfw_paint_label(ui, label, foreground, type, true);
            if (publish_ime)
                cui_tfw_ime_anchor(ui, child, show_preedit ? text_width : 0, 0, type.line_height);
            cui_end_box(ui);
        } else {
            cui_tfw_paint_label(ui, label, foreground, type, show_preedit);
        }
        if (!scoped && publish_ime) {
            float x = cell_padding, y = 2, measured_width = 0;
            if (design) {
                cui_size measured = cui_measure_text(ui, label, type.size);
                measured_width = measured.width;
                x += fmaxf(0, (cell_width - measured.width) * .5f);
                y = fmaxf(0, (cell.height - measured.height) * .5f);
            } else if (show_preedit)
                measured_width = cui_measure_text(ui, label, type.size).width;
            if (show_preedit)
                x = fminf(x + measured_width, cell_padding + cell_width);
            cui_tfw_ime_anchor(ui, child, x, y, type.size);
        }
        cui_end_box(ui);
        if (i == 0 || (i == 1 && o->text.precision))
            cui_tfw_paint_label(ui, l->separator, theme->muted, type, scoped);
    }
    cui_end_box(ui);
}
cui_time_field_result_v1 cui_time_field_with_size_v1(cui_context *ui, cui_id id,
                                                     const cui_theme *theme, cui_str name,
                                                     cui_time_field_state_v1 *s, cui_time *t,
                                                     const cui_time_field_options_v1 *o,
                                                     cui_design_size size,
                                                     cui_time_handler handler) {
    cui_time_field_result_v1 r = {.status = CUI_TIME_TEXT_INVALID_ARGUMENT};
    bool scaled = size != CUI_DESIGN_INHERIT;
    cui_design_metrics design;
    if (!cui_tfw_theme(theme) ||
        (scaled && !cui_design_measure(size, theme->font_size / 16, &design)))
        return r;
    cui_time before = t ? *t : (cui_time){0};
    r = cui_time_field_v1_compose(ui, id, name, s, t, o);
    if (r.status == CUI_TIME_TEXT_OK) {
        cui_tfw_paint(ui, id, theme, s, t, o, scaled ? &design : NULL, false);
        if (cui_last_error(ui) != CUI_OK)
            r.status = CUI_TIME_TEXT_INVALID_ARGUMENT;
        cui_time_field_v1_observe(ui, id, before, t, o, handler, &r);
    }
    return r;
}
cui_time_field_result_v1 cui_time_field_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                           cui_str name, cui_time_field_state_v1 *s, cui_time *t,
                                           const cui_time_field_options_v1 *o,
                                           cui_time_handler handler) {
    return cui_time_field_with_size_v1(ui, id, theme, name, s, t, o, CUI_DESIGN_INHERIT, handler);
}
cui_time_field_result_v1 cui_time_field_from_frame_v1(cui_context *ui, cui_id id,
                                                      const cui_theme *theme, cui_str name,
                                                      cui_design_size size,
                                                      cui_time_handler handler) {
    cui_time_field_result_v1 r = {.status = CUI_TIME_TEXT_INVALID_ARGUMENT};
    cui_design_metrics design;
    bool scaled = size != CUI_DESIGN_INHERIT;
    if (!cui_tfw_theme(theme) ||
        (scaled && !cui_design_measure(size, theme->font_size / 16, &design)))
        return r;
    cui_tfw_frame_field *field = cui_tfw_frame_start(ui, id, name);
    if (!field || cui_last_error(ui) != CUI_OK)
        return r;
    cui_tfw_paint(ui, id, theme, &field->state, &field->value, field->entry.options,
                  scaled ? &design : NULL, true);
    return cui_tfw_frame_apply(ui, field, handler);
}
