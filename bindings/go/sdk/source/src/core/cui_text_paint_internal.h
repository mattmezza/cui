/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_PAINT_INTERNAL_H
#define CUI_TEXT_PAINT_INTERNAL_H
#include "cui/cui.h"
#include <math.h>

/* Upper bound on bytes visitable during one native text preparation session. */
#define CUI_TEXT_PREPARE_INPUT_LIMIT ((size_t)256 * 1024)

/* Apply the explicit fields of a validated typography scope. */
bool cui_core_text_defaults_valid(const cui_context *, cui_text_defaults_v2);
cui_text_defaults_v2 cui_core_merge_text_defaults(cui_text_defaults_v2 parent,
                                                  cui_text_defaults_v2 local);
/* Validate the whole string and borrow the first visual line and optional
 * first bidi paragraph, without their closing separators. */
bool cui_core_first_visual_line(cui_str text, cui_str *line, cui_str *first_paragraph);
bool cui_core_paragraph_rtl(cui_str paragraph);
/* Find the next hard break and report whether this paragraph contains strong
 * RTL text or explicit bidi controls. The returned end excludes the break. */
size_t cui_core_text_paragraph_end(cui_str, size_t from, size_t *next, bool *directional);
/* Preferred line width and longest unbreakable width for untracked text.
 * Either output may be omitted. */
bool cui_core_fitting_text_widths(cui_context *, cui_str, float size, float line_height,
                                  cui_text_style, float *preferred, float *minimum);
/* Natural width used by ordinary untracked text during layout. Does not
 * submit boxes, text or input. */
bool cui_core_preferred_text_width(cui_context *, cui_str, float size, float line_height,
                                   cui_text_style, float *width);
/* Flow height of ordinary untracked text in a fitting box with this width as
 * its available space. Preserves legacy word minima and hard-line behavior. */
bool cui_core_measure_fitting_text_height(cui_context *, cui_str, float size, float line_height,
                                          cui_text_style, float width, float *height);
/* Widest hard line at the ordinary paragraph painter's natural width. */
bool cui_core_preferred_paragraph_width(cui_context *, cui_str, float size, float line_height,
                                        cui_text_style, bool wrap, float *width);
/* Height at a definite positive width, using the paragraph painter's exact
 * hard breaks, row metrics and wrap decisions. Does not submit elements. */
bool cui_core_measure_paragraph_height(cui_context *, cui_str, float size, float line_height,
                                       cui_text_style, cui_text_wrap_mode, float width,
                                       float *height);

/* The matching definite-width preview height, without submitting a box. */
bool cui_core_measure_clamped_height(cui_context *, cui_str, cui_text_clamp_options, float *);

/* Match the ordinary and letter-spaced paths in cui_text_ex. */
static inline bool cui_core_preferred_wrapped_text_width(cui_context *ui, cui_str text, float size,
                                                         float line_height, cui_text_style style,
                                                         float *width) {
    if (style.letter_spacing != 0)
        return cui_core_preferred_paragraph_width(ui, text, size, line_height, style, true, width);
    return cui_core_preferred_text_width(ui, text, size, line_height, style, width);
}

static inline bool cui_core_measure_wrapped_text_height(cui_context *ui, cui_str text, float size,
                                                        float line_height, cui_text_style style,
                                                        float width, float *height) {
    return style.letter_spacing != 0
               ? cui_core_measure_paragraph_height(ui, text, size, line_height, style,
                                                   CUI_TEXT_WRAP_WORDS, width, height)
               : cui_core_measure_fitting_text_height(ui, text, size, line_height, style, width,
                                                      height);
}

/* use_parent_width constrains the paragraph to its width-bearing box. */
bool cui_core_text_paragraph_painted(cui_context *, cui_str, float, float, cui_text_style,
                                     cui_text_wrap_mode, cui_text_align, cui_text_paint,
                                     bool use_parent_width);

static inline bool cui_text_paint_valid(cui_text_paint p, bool resolved) {
    if (p.kind == CUI_TEXT_PAINT_SOLID)
        return p.stop_count == 0;
    if (p.kind != CUI_TEXT_PAINT_LINEAR || !p.stops || p.stop_count < 2 || p.stop_count > 8 ||
        p.anchor < CUI_TEXT_ANCHOR_BLOCK || p.anchor > CUI_TEXT_ANCHOR_LINE || !isfinite(p.x0) ||
        !isfinite(p.y0) || !isfinite(p.x1) || !isfinite(p.y1))
        return false;
    if (!resolved && (p.x0 < 0 || p.x0 > 1 || p.y0 < 0 || p.y0 > 1 || p.x1 < 0 || p.x1 > 1 ||
                      p.y1 < 0 || p.y1 > 1 || (p.x0 == p.x1 && p.y0 == p.y1)))
        return false;
    float previous = 0;
    for (size_t i = 0; i < p.stop_count; ++i) {
        float at = p.stops[i].position;
        if (!isfinite(at) || at < previous || at > 1)
            return false;
        previous = at;
    }
    return true;
}
static inline cui_text_paint cui_text_paint_resolve_axis(cui_text_paint p, cui_rect bounds) {
    p.x0 = bounds.x + p.x0 * bounds.w;
    p.y0 = bounds.y + p.y0 * bounds.h;
    p.x1 = bounds.x + p.x1 * bounds.w;
    p.y1 = bounds.y + p.y1 * bounds.h;
    return p;
}
static inline cui_color cui_text_paint_sample(cui_text_paint p, double x, double y) {
    if (p.kind == CUI_TEXT_PAINT_SOLID)
        return p.color;
    double dx = (double)p.x1 - p.x0, dy = (double)p.y1 - p.y0;
    double length = dx * dx + dy * dy;
    double t = length > 0 ? ((x - p.x0) * dx + (y - p.y0) * dy) / length : 1;
    size_t right = 0;
    while (right < p.stop_count && p.stops[right].position <= t)
        ++right;
    if (!right)
        return p.stops[0].color;
    if (right == p.stop_count)
        return p.stops[right - 1].color;
    cui_text_gradient_stop a = p.stops[right - 1], b = p.stops[right];
    double f = (t - a.position) / (b.position - a.position);
    double alpha = a.color.a + (b.color.a - a.color.a) * f;
    if (alpha <= 0)
        return (cui_color){0};
    cui_color result;
#define CUI_PAINT_CHANNEL(ch)                                                                      \
    (uint8_t)lround(((1 - f) * a.color.ch * a.color.a + f * b.color.ch * b.color.a) / alpha)
    result.r = CUI_PAINT_CHANNEL(r);
    result.g = CUI_PAINT_CHANNEL(g);
    result.b = CUI_PAINT_CHANNEL(b);
#undef CUI_PAINT_CHANNEL
    result.a = (uint8_t)lround(alpha);
    return result;
}
static inline bool cui_text_tracking_supported(const cui_draw_list *list, bool supported) {
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command *c = &list->commands[i];
        if (c->type == CUI_DRAW_TEXT && (!isfinite(c->text_style.letter_spacing) ||
                                         (c->text_style.letter_spacing != 0 && !supported)))
            return false;
    }
    return true;
}
static inline bool cui_text_paints_supported(const cui_draw_list *list, bool linear) {
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command *c = &list->commands[i];
        if (c->text_paint.kind == CUI_TEXT_PAINT_SOLID) {
            if (c->text_paint.stop_count)
                return false;
            continue;
        }
        if (!linear || c->type != CUI_DRAW_TEXT || c->text_color_count ||
            !cui_text_paint_valid(c->text_paint, true))
            return false;
    }
    return true;
}
#endif
