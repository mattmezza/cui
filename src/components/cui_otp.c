/* SPDX-License-Identifier: MIT */
#include "cui/cui_otp.h"
#include "cui/cui_otp_events.h"
#include "cui_control_width_internal.h"
#include <math.h>

static bool cui_otp_resolve_design(const cui_theme *theme, cui_otp_options *options) {
    if (!theme)
        return false;
    if (options->design_size == CUI_DESIGN_INHERIT)
        return true;
    cui_design_metrics design;
    if (!cui_design_measure(options->design_size, theme->font_size / 16, &design))
        return false;
    if (options->cell_size == 0)
        options->cell_size = design.control_height;
    if (options->font_size == 0)
        options->font_size = design.font_size;
    if (options->gap == 0)
        options->gap = design.gap;
    if (options->group_gap == 0)
        options->group_gap = design.gap * 3;
    return true;
}

typedef struct {
    float size, gap, group_gap;
    size_t groups, per_group;
} cui_otp_geometry;

static cui_otp_geometry cui_otp_resolve_geometry(size_t length, cui_otp_options options) {
    float size = options.cell_size > 0           ? options.cell_size
                 : options.size == CUI_OTP_LARGE ? 44
                 : options.size == CUI_OTP_SMALL || options.size == CUI_OTP_XSMALL ? 24
                                                                                   : 32;
    size_t groups = cui_otp_groups(length, options.groups);
    float gap = options.gap > 0 ? options.gap : 4;
    float group_gap = options.group_gap > 0 ? options.group_gap : 20;
    size_t per_group = length ? (length + groups - 1) / groups : 1;
    return (cui_otp_geometry){size, gap, group_gap, groups, per_group};
}

bool cui_otp_measure(const cui_theme *theme, size_t length, size_t groups,
                     cui_design_size design_size, float *width, float *height) {
    cui_otp_options options = {.groups = groups, .design_size = design_size};
    if (length > 256 || !cui_otp_resolve_design(theme, &options))
        return false;
    const cui_otp_geometry geometry = cui_otp_resolve_geometry(length, options);
    if (width) {
        size_t occupied = length ? (length + geometry.per_group - 1) / geometry.per_group : 0;
        /* Core stores box gaps in whole logical units. Stock design gaps fit its range. */
        *width = length * geometry.size + (length - occupied) * truncf(geometry.gap) +
                 (geometry.groups - 1) * truncf(geometry.group_gap);
        if (!isfinite(*width))
            return false;
    }
    if (height)
        *height = length ? geometry.size : 0;
    return true;
}

static cui_otp_result cui_otp_common(cui_context *ui, cui_id id, const cui_theme *t,
                                     cui_otp_state *s, cui_otp_options o,
                                     const cui_otp_event_handler *handler, size_t *change_count) {
    if (!cui_otp_resolve_design(t, &o))
        return (cui_otp_result){.error = CUI_EDIT_INVALID_ARGUMENT};
    cui_otp_result out;
    if (handler) {
        cui_otp_event_result result = cui_base_otp_events(ui, id, s, o, *handler);
        out = result.control;
        *change_count = result.change_count;
    } else
        out = cui_base_otp(ui, id, s, o);
    if (out.error == CUI_EDIT_INVALID_ARGUMENT)
        return out;
    const cui_otp_geometry geometry = cui_otp_resolve_geometry(s->length, o);
    float size = geometry.size;
    float font = o.font_size > 0 ? o.font_size : o.cell_size > 0 ? size * .5f : t->font_size;
    cui_str value = cui_otp_value(s);
    size_t offset = 0, cell = 0, filled = cui_otp_count(s);
    cui_otp_composition *composition = s->composition;
    bool composing = composition && composition->active;
    size_t preedit_length = 0, preedit_offset = 0;
    if (composing && composition->length) {
        unsigned char first = (unsigned char)composition->buffer[0];
        bool digit = first >= '0' && first <= '9';
        bool fullwidth = composition->length >= 3 && first == 0xef &&
                         (unsigned char)composition->buffer[1] == 0xbc &&
                         (unsigned char)composition->buffer[2] >= 0x90 &&
                         (unsigned char)composition->buffer[2] <= 0x99;
        preedit_length = digit ? 1 : fullwidth ? 3 : 0;
    }
    size_t cursor_count = preedit_length && composition->cursor ? 1 : 0;
    size_t cursor = filled + cursor_count;
    cursor = s->length ? (cursor < s->length ? cursor : s->length - 1) : 0;
    cui_begin_box(ui, id,
                  (cui_box){.row = true, .gap = geometry.group_gap, .align_y = CUI_ALIGN_CENTER});
    for (size_t group = 0; group < geometry.groups; group++) {
        cui_begin_box(ui, id ^ (UINT64_C(0x2351ad67c85ae802) + group),
                      (cui_box){.row = true, .gap = geometry.gap, .align_y = CUI_ALIGN_CENTER});
        for (size_t j = 0; j < geometry.per_group && cell < s->length; j++, cell++) {
            bool focus = s->focused && cell == cursor && !o.hide_focus_ring;
            cui_begin_box(ui, cui_otp_cell_id(id, cell),
                          (cui_box){.width = size,
                                    .height = size,
                                    .row = true,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .radius = t->radius,
                                    .border_width = focus ? 2 : 1,
                                    .border = focus ? t->focus : t->border,
                                    .background = o.disabled ? t->background : t->surface});
            if (offset < value.length) {
                size_t end = offset + 1;
                while (end < value.length && ((unsigned char)value.data[end] & 0xc0) == 0x80)
                    end++;
                cui_text(ui,
                         s->masked ? cui_string("*") : (cui_str){value.data + offset, end - offset},
                         font, o.disabled ? t->muted : t->text);
                offset = end;
            } else if (composing && preedit_offset < preedit_length) {
                size_t end = preedit_offset + 1;
                while (end < preedit_length &&
                       ((unsigned char)composition->buffer[end] & 0xc0) == 0x80)
                    end++;
                cui_text(ui,
                         s->masked ? cui_string("*")
                                   : (cui_str){composition->buffer + preedit_offset,
                                               end - preedit_offset},
                         font, t->text);
                size_t first = composition->anchor < composition->cursor ? composition->anchor
                                                                         : composition->cursor;
                size_t last = composition->anchor > composition->cursor ? composition->anchor
                                                                        : composition->cursor;
                cui_set_underlay(ui, (cui_rect){2, size - 3, size - 4, 1}, t->caret,
                                 (cui_corner_radii){0});
                if (preedit_offset < last && end > first)
                    cui_set_underlay(ui, (cui_rect){2, 2, size - 4, size - 4}, t->selection,
                                     (cui_corner_radii){0});
                preedit_offset = end;
            } else if (s->focused && cell == cursor && s->cursor_visible) {
                cui_begin_box(
                    ui, 0,
                    (cui_box){.width = 3,
                              .height = fminf(o.design_size == CUI_DESIGN_INHERIT ? 16 : font,
                                              size * .5f),
                              .background = t->text});
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (s->focused && !o.disabled && s->length) {
        cui_rect cell_bounds = cui_bounds(ui, cui_otp_cell_id(id, cursor));
        cui_set_text_input_rect(ui, id,
                                (cui_rect){cell_bounds.x + cell_bounds.w * .5f,
                                           cell_bounds.y + cell_bounds.h * .25f, 1,
                                           cell_bounds.h * .5f});
    }
    return out;
}
cui_otp_result cui_otp(cui_context *ui, cui_id id, const cui_theme *theme, cui_otp_state *state,
                       cui_otp_options options) {
    return cui_otp_common(ui, id, theme, state, options, NULL, NULL);
}
cui_otp_event_result cui_otp_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_otp_state *state, cui_otp_options options,
                                    cui_otp_event_handler handler) {
    cui_otp_event_result result = {0};
    result.control = cui_otp_common(ui, id, theme, state, options, &handler, &result.change_count);
    return result;
}
