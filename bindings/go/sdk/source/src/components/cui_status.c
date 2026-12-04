/* SPDX-License-Identifier: MIT */
#include "cui/cui_status.h"
#include "../base/cui_design_metrics.h"
#include "../base/cui_status_observer_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_icon.h"
#include "cui_status_internal.h"
#include "cui_text_defaults_internal.h"
#include <float.h>
#include <math.h>
static cui_color cui_status_alpha(cui_color c, float opacity) {
    c.a = (uint8_t)(c.a * opacity);
    return c;
}
bool cui_tag_resolve(const cui_theme *t, cui_tag_options o, bool hovered, cui_tag_style *out) {
    if (!t || !out || !cui_design_valid(o.design_size) || o.variant > CUI_TAG_PALETTE ||
        o.variant < CUI_TAG_SECONDARY || o.size > CUI_STATUS_LARGE || o.size < CUI_STATUS_MEDIUM ||
        !isfinite(o.radius) || o.radius < 0 || !isfinite(t->radius) || t->radius < 0 ||
        !isfinite(t->font_size) || t->font_size <= 0)
        return false;
    cui_color bg = t->secondary, fg = o.outline ? t->muted : t->secondary_foreground,
              border = t->border;
    switch (o.variant) {
    case CUI_TAG_PRIMARY:
        bg = border = t->primary;
        fg = o.outline ? bg : t->on_primary;
        break;
    case CUI_TAG_DANGER:
        bg = border = t->danger;
        fg = o.outline ? bg : t->on_danger;
        break;
    case CUI_TAG_SUCCESS:
        bg = border = t->success;
        fg = o.outline ? bg : t->on_success;
        break;
    case CUI_TAG_WARNING:
        bg = border = t->warning;
        fg = o.outline ? bg : t->on_warning;
        break;
    case CUI_TAG_INFO:
        bg = border = t->info;
        fg = o.outline ? bg : t->on_info;
        break;
    case CUI_TAG_CUSTOM:
        bg = o.background;
        fg = o.foreground;
        border = o.border;
        break;
    case CUI_TAG_PALETTE:
        bg = o.palette.dark ? cui_status_alpha(o.palette.scale950, .5f) : o.palette.scale50;
        border = o.palette.dark ? cui_status_alpha(o.palette.scale800, .5f) : o.palette.scale200;
        fg = o.palette.dark ? o.palette.scale300 : o.palette.scale600;
        break;
    default:
        break;
    }
    bool small = o.size == CUI_STATUS_SMALL || o.size == CUI_STATUS_XSMALL;
    /* Reference rem typography: 10/12/14px at the standard 16px root. */
    float root = t->font_size / 0.875f;
    cui_tag_style s = {.background = o.outline ? (cui_color){0} : bg,
                       .foreground = fg,
                       .border = border,
                       .font_size = root * (small                        ? .625f
                                            : o.size == CUI_STATUS_LARGE ? .875f
                                                                         : .75f),
                       .padding_x = small ? 6 : 10,
                       .padding_y = small ? 2 : 4,
                       .radius = o.pill            ? 100000
                                 : o.custom_radius ? o.radius
                                 : small           ? t->radius / 2
                                                   : t->radius};
    if (o.design_size) {
        cui_design_metrics d;
        if (!cui_design_resolve(o.design_size, t->font_size / 16, &d))
            return false;
        s.font_size = d.font_size;
        s.padding_y = d.padding_y;
        s.padding_x = fmaxf(d.padding_x, d.padding_y);
    }
    if (!isfinite(s.font_size) || !isfinite(s.radius))
        return false;
    if (hovered) {
        s.background = cui_status_alpha(s.background, .9f);
        s.foreground = cui_status_alpha(s.foreground, .9f);
        s.border = cui_status_alpha(s.border, .9f);
    }
    *out = s;
    return true;
}

/* Six required scales from frozen component/theme/default-colors.json. */
bool cui_tag_named_palette(cui_status_color name, bool dark, cui_tag_palette *out) {
    static const cui_color colors[21][6] = {{{255, 255, 255, 255},
                                             {255, 255, 255, 255},
                                             {255, 255, 255, 255},
                                             {255, 255, 255, 255},
                                             {255, 255, 255, 255},
                                             {255, 255, 255, 255}},
                                            {{0, 0, 0, 255},
                                             {0, 0, 0, 255},
                                             {0, 0, 0, 255},
                                             {0, 0, 0, 255},
                                             {0, 0, 0, 255},
                                             {0, 0, 0, 255}},
                                            {{250, 250, 250, 255},
                                             {229, 229, 229, 255},
                                             {212, 212, 212, 255},
                                             {82, 82, 82, 255},
                                             {38, 38, 38, 255},
                                             {10, 10, 10, 255}},
                                            {{249, 250, 251, 255},
                                             {229, 231, 235, 255},
                                             {209, 213, 219, 255},
                                             {75, 85, 99, 255},
                                             {31, 41, 55, 255},
                                             {3, 7, 18, 255}},
                                            {{254, 242, 242, 255},
                                             {254, 202, 202, 255},
                                             {252, 165, 165, 255},
                                             {220, 38, 38, 255},
                                             {153, 27, 27, 255},
                                             {69, 10, 10, 255}},
                                            {{255, 247, 237, 255},
                                             {254, 215, 170, 255},
                                             {253, 186, 116, 255},
                                             {234, 88, 12, 255},
                                             {154, 52, 18, 255},
                                             {67, 20, 7, 255}},
                                            {{255, 251, 235, 255},
                                             {253, 230, 138, 255},
                                             {252, 211, 77, 255},
                                             {217, 119, 6, 255},
                                             {146, 64, 14, 255},
                                             {69, 26, 3, 255}},
                                            {{254, 252, 232, 255},
                                             {254, 240, 138, 255},
                                             {253, 224, 71, 255},
                                             {202, 138, 4, 255},
                                             {133, 77, 14, 255},
                                             {66, 32, 6, 255}},
                                            {{247, 254, 231, 255},
                                             {217, 249, 157, 255},
                                             {190, 242, 100, 255},
                                             {101, 163, 13, 255},
                                             {63, 98, 18, 255},
                                             {26, 46, 5, 255}},
                                            {{240, 253, 244, 255},
                                             {187, 247, 208, 255},
                                             {134, 239, 172, 255},
                                             {22, 163, 74, 255},
                                             {22, 101, 52, 255},
                                             {5, 46, 22, 255}},
                                            {{236, 253, 245, 255},
                                             {167, 243, 208, 255},
                                             {110, 231, 183, 255},
                                             {5, 150, 105, 255},
                                             {6, 95, 70, 255},
                                             {2, 44, 34, 255}},
                                            {{240, 253, 250, 255},
                                             {153, 246, 228, 255},
                                             {94, 234, 212, 255},
                                             {13, 148, 136, 255},
                                             {17, 94, 89, 255},
                                             {4, 47, 46, 255}},
                                            {{236, 254, 255, 255},
                                             {165, 243, 252, 255},
                                             {103, 232, 249, 255},
                                             {8, 145, 178, 255},
                                             {21, 94, 117, 255},
                                             {8, 51, 68, 255}},
                                            {{240, 249, 255, 255},
                                             {186, 230, 253, 255},
                                             {125, 211, 252, 255},
                                             {2, 132, 199, 255},
                                             {7, 89, 133, 255},
                                             {8, 47, 73, 255}},
                                            {{239, 246, 255, 255},
                                             {191, 219, 254, 255},
                                             {147, 197, 253, 255},
                                             {37, 99, 235, 255},
                                             {30, 64, 175, 255},
                                             {23, 37, 84, 255}},
                                            {{238, 242, 255, 255},
                                             {199, 210, 254, 255},
                                             {165, 180, 252, 255},
                                             {79, 70, 229, 255},
                                             {55, 48, 163, 255},
                                             {30, 27, 75, 255}},
                                            {{245, 243, 255, 255},
                                             {221, 214, 254, 255},
                                             {196, 181, 253, 255},
                                             {124, 58, 237, 255},
                                             {91, 33, 182, 255},
                                             {30, 27, 75, 255}},
                                            {{250, 245, 255, 255},
                                             {233, 213, 255, 255},
                                             {216, 180, 254, 255},
                                             {147, 51, 234, 255},
                                             {107, 33, 168, 255},
                                             {59, 7, 100, 255}},
                                            {{253, 244, 255, 255},
                                             {245, 208, 254, 255},
                                             {240, 171, 252, 255},
                                             {192, 38, 211, 255},
                                             {134, 25, 143, 255},
                                             {74, 4, 78, 255}},
                                            {{253, 242, 248, 255},
                                             {251, 207, 232, 255},
                                             {249, 168, 212, 255},
                                             {219, 39, 119, 255},
                                             {157, 23, 77, 255},
                                             {80, 7, 36, 255}},
                                            {{255, 241, 242, 255},
                                             {254, 205, 211, 255},
                                             {253, 164, 175, 255},
                                             {225, 29, 72, 255},
                                             {159, 18, 57, 255},
                                             {76, 5, 25, 255}}};
    if (!out || name < CUI_STATUS_COLOR_WHITE || name > CUI_STATUS_COLOR_ROSE)
        return false;
    *out = (cui_tag_palette){colors[name][0],
                             colors[name][1],
                             colors[name][2],
                             colors[name][3],
                             colors[name][4],
                             colors[name][5],
                             dark};
    return true;
}

bool cui_begin_tag(cui_context *ui, cui_id id, const cui_theme *t, cui_tag_options o,
                   cui_tag_style *out) {
    cui_tag_style s;
    if (ui && !id) {
        cui_diagnostic diagnostic = {.error = CUI_ERROR_INVALID_ACTION,
                                     .detail = CUI_DIAGNOSTIC_ZERO_ID,
                                     .operation = "cui_begin_tag",
                                     .id = id};
        cui_report_diagnostic(ui, &diagnostic);
        return false;
    }
    if (!ui || !cui_tag_resolve(t, o, cui_hovered(ui, id), &s))
        return false;
    /* Separate horizontal/vertical padding using inner composition, since the
     * core box exposes uniform padding. */
    cui_begin_box(ui, id,
                  (cui_box){.row = true,
                            .padding = s.padding_y,
                            .radius = s.radius,
                            .background = s.background,
                            .border = s.border,
                            .border_width = 1,
                            .align_y = CUI_ALIGN_CENTER});
    cui_begin_box(ui, id ^ UINT64_C(0xe937dbc482156a30),
                  (cui_box){.width = s.padding_x - s.padding_y, .height = 1});
    cui_end_box(ui);
    cui_begin_box(ui, id ^ UINT64_C(0xa037dbc482156a30),
                  (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER});
    if (out)
        *out = s;
    return true;
}
void cui_end_tag(cui_context *ui, cui_id id, const cui_tag_style *s) {
    if (ui && s) {
        cui_end_box(ui);
        cui_begin_box(ui, id ^ UINT64_C(0xb037dbc482156a30),
                      (cui_box){.width = s->padding_x - s->padding_y, .height = 1});
        cui_end_box(ui);
        cui_end_box(ui);
    }
}
static cui_control_label_type cui_tag_label_type(cui_context *ui, cui_tag_style style,
                                                 cui_tag_options options,
                                                 cui_text_defaults_v2 defaults) {
    return cui_control_label_typography(ui, defaults, style.font_size, 0,
                                        options.design_size == CUI_DESIGN_INHERIT &&
                                            options.size == CUI_STATUS_MEDIUM);
}
bool cui_tag_measure_label(cui_context *ui, const cui_theme *theme, cui_str text,
                           cui_tag_options options, cui_text_defaults_v2 defaults, float available,
                           float *preferred, float *height) {
    cui_tag_style style;
    if (!cui_tag_resolve(theme, options, false, &style))
        return false;
    const cui_control_label_type type = cui_tag_label_type(ui, style, options, defaults);
    /* Core rounds box padding down. The two spacers keep their fractional widths. */
    const float inset = truncf(style.padding_y);
    const float padding_x = 2 * (inset + (style.padding_x - style.padding_y));
    if (preferred) {
        float text_width;
        if (!cui_core_preferred_wrapped_text_width(ui, text, type.size, type.line_height,
                                                   type.style, &text_width))
            return false;
        *preferred = text_width + padding_x;
    }
    if (height) {
        const float width = fmaxf(FLT_MIN, available - padding_x);
        if (!cui_core_measure_wrapped_text_height(ui, text, type.size, type.line_height, type.style,
                                                  width, height))
            return false;
        *height = fmaxf(1, *height) + 2 * inset;
    }
    return (!preferred || isfinite(*preferred)) && (!height || isfinite(*height));
}
bool cui_tag(cui_context *ui, cui_id id, const cui_theme *t, cui_str text, cui_tag_options o) {
    cui_tag_style s;
    if (!cui_begin_tag(ui, id, t, o, &s))
        return false;
    cui_interact(ui, id, CUI_ROLE_LABEL, text, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    const cui_control_label_type type = cui_tag_label_type(ui, s, o, cui_get_text_defaults_v2(ui));
    cui_text_ex(ui, text, type.size, s.foreground, type.line_height, type.style);
    cui_end_tag(ui, id, &s);
    return true;
}
static cui_id cui_status_child_id(cui_id id, size_t i) {
    return id ^ (UINT64_C(0x95d7e38a461bc203) + UINT64_C(0x9e3779b97f4a7c15) * (i + 1));
}
static void cui_status_spacer(cui_context *ui, cui_id id, float width) {
    cui_begin_box(ui, id, (cui_box){.width = width, .height = 1, .fixed_width = true});
    cui_end_box(ui);
}
static void cui_status_line(cui_context *ui, cui_str text, float font, cui_color color,
                            float line_height, const cui_text_style *style) {
    if (style)
        cui_text_line(ui, text, font, color, line_height, *style);
    else
        cui_text(ui, text, font, color);
}
static void cui_status_shimmer(cui_context *ui, cui_id id, float width, cui_str text, float font,
                               cui_color color, float phase, float spread, bool absolute, bool dark,
                               float line_height, const cui_text_style *style) {
    if (width <= 0 || !text.length)
        return;
    float half = absolute ? fmaxf(1, spread) : width * fmaxf(.05f, fminf(spread, 1)),
          padding = half / width + .05f, center = (phase * (1 + 2 * padding) - padding) * width;
    color.a = (uint8_t)(color.a * (1 - powf(1 - (dark ? .6f : .75f), 1.0f / 12)));
    for (size_t layer = 0; layer < 12; layer++) {
        float radius = half * (1 - (float)layer / 12), left = fmaxf(0, center - radius),
              right = fminf(width, center + radius);
        if (right <= left)
            continue;
        cui_begin_absolute_box(ui, cui_status_child_id(id, layer),
                               (cui_box){.clip = true, .offset_x = -left, .inert = true},
                               (cui_rect){left, 0, right - left, -1});
        cui_begin_box(ui, cui_status_child_id(id, layer + 20),
                      (cui_box){.width = width, .height = -1, .fixed_width = true});
        cui_status_line(ui, text, font, color, line_height, style);
        cui_end_box(ui);
        cui_end_box(ui);
    }
}
static float cui_status_lightness(cui_color c) {
    float lo = fminf(c.r, fminf(c.g, c.b)), hi = fmaxf(c.r, fmaxf(c.g, c.b));
    return (lo + hi) / 510;
}
static cui_color cui_status_highlight(const cui_theme *t, cui_color text, bool dark) {
    cui_color target = dark ? t->text : t->background;
    if (fabsf(cui_status_lightness(target) - cui_status_lightness(text)) < .1f)
        target = dark ? t->background : t->text;
    return cui_color_mix_oklab(text, target, .8f);
}
static cui_control_label_type cui_shimmer_label_type(cui_context *ui, const cui_theme *theme,
                                                     cui_shimmer_options options,
                                                     cui_text_defaults_v2 defaults) {
    return cui_control_label_typography(
        ui, defaults, options.font_size > 0 ? options.font_size : theme->font_size, 0,
        options.font_size == 0);
}
static cui_size cui_shimmer_caption_size(cui_context *ui, cui_str text,
                                         cui_control_label_type type) {
    cui_size size = cui_measure_text_ex(ui, text, type.size, type.style);
    if (type.line_height > 0)
        size.height = type.line_height;
    return size;
}
bool cui_shimmer_measure_caption(cui_context *ui, const cui_theme *theme, cui_str text,
                                 cui_text_defaults_v2 defaults, float *width, float *height) {
    const cui_control_label_type type =
        cui_shimmer_label_type(ui, theme, cui_shimmer_options_default(), defaults);
    if (!isfinite(type.size) || type.size <= 0)
        return false;
    const cui_size size = cui_shimmer_caption_size(ui, text, type);
    if (width)
        *width = size.width;
    if (height)
        *height = size.height;
    return true;
}
bool cui_shimmer_text(cui_context *ui, cui_id id, const cui_theme *t, cui_shimmer_state *state,
                      cui_str text, cui_shimmer_options o) {
    cui_shimmer_plan plan;
    if (!ui || !id || !t || !state || (text.length && !text.data) || !cui_base_shimmer(o, &plan))
        return false;
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_control_label_type type = cui_shimmer_label_type(ui, t, o, defaults);
    const cui_text_style *style = defaults.fields & ~CUI_TEXT_DEFAULT_COLOR ? &type.style : NULL;
    float font = type.size;
    if (!isfinite(font) || font <= 0)
        return false;
    cui_color color = o.custom_color                             ? o.color
                      : defaults.fields & CUI_TEXT_DEFAULT_COLOR ? defaults.color
                                                                 : t->text;
    if (plan.animated && (!state->initialized || state->last_phase != plan.phase))
        cui_invalidate(ui);
    state->initialized = true;
    state->last_phase = plan.phase;
    const cui_size size = cui_shimmer_caption_size(ui, text, type);
    cui_begin_box(ui, id, (cui_box){.max_width = o.max_width, .clip = o.max_width > 0});
    if (o.role != CUI_ROLE_NONE) {
        cui_interact(ui, id, o.role, text, false, false, 0);
        cui_set_tab_stop(ui, id, false);
    }
    cui_id glyphs = cui_status_child_id(id, 500);
    cui_begin_box(
        ui, glyphs,
        (cui_box){
            .width = size.width, .height = size.height, .fixed_width = true, .fixed_height = true});
    cui_status_line(ui, text, font, color, type.line_height, style);
    cui_track_bounds(ui, glyphs, &state->text_bounds);
    if (!o.reduced_motion && text.length) {
        bool dark = t->background.r + t->background.g + t->background.b < 384;
        cui_color highlight =
            o.custom_highlight ? o.highlight : cui_status_highlight(t, color, dark);
        cui_status_shimmer(ui, cui_status_child_id(id, 501), size.width, text, font, highlight,
                           plan.phase, o.spread, o.absolute_spread, dark, type.line_height, style);
    }
    cui_end_box(ui);
    cui_end_box(ui);
    return true;
}
static float cui_marker_caption_width(cui_context *ui, cui_str text, float size,
                                      const cui_text_style *style) {
    return style ? cui_measure_text_ex(ui, text, size, *style).width
                 : cui_measure_text(ui, text, size).width;
}
bool cui_marker_measure_caption(cui_context *ui, const cui_theme *theme, cui_str text,
                                cui_text_defaults_v2 defaults, float *width, float *height) {
    if (width)
        *width = cui_marker_options_default().width;
    if (!height)
        return true;
    const cui_control_label_type type =
        cui_control_label_typography(ui, defaults, theme->font_size, 0, true);
    if (type.style.letter_spacing != 0)
        return cui_core_measure_paragraph_height(ui, text, type.size, type.line_height, type.style,
                                                 CUI_TEXT_WRAP_NONE, 1, height);
    float text_width;
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        /* A styled caption submits nonwrapping text at its natural width. */
        if (!cui_core_preferred_text_width(ui, text, type.size, type.line_height, type.style,
                                           &text_width))
            return false;
    } else {
        text_width = cui_marker_caption_width(ui, text, type.size, NULL);
    }
    return cui_core_measure_fitting_text_height(ui, text, type.size, type.line_height, type.style,
                                                fmaxf(1, text_width), height);
}
bool cui_marker_styled(cui_context *ui, cui_id id, const cui_theme *t, cui_marker_state *state,
                       const cui_marker_child *children, size_t count, cui_marker_options o,
                       float line_height, const cui_text_style *style) {
    cui_marker_plan p;
    if (!ui || !t || !state || !cui_base_marker(o, children, count, &p))
        return false;
    if (p.animated && (!state->initialized || state->last_phase != p.phase))
        cui_invalidate(ui);
    state->initialized = true;
    state->last_phase = p.phase;
    float widths[CUI_MARKER_MAX_CHILDREN], total = p.spinner ? 16 : 0, font = t->font_size;
    size_t slots = count + (p.spinner ? 1 : 0);
    for (size_t i = 0; i < count; i++) {
        if (children[i].kind == CUI_MARKER_TEXT)
            widths[i] = cui_marker_caption_width(ui, children[i].text, font, style);
        else
            widths[i] = children[i].width > 0                 ? children[i].width
                        : children[i].kind == CUI_MARKER_ICON ? 16
                                                              : 0;
        total += widths[i];
    }
    if (slots)
        total += 8 * (slots - 1);
    float remaining = fmaxf(0, o.width - total),
          line = o.variant == CUI_MARKER_SEPARATOR
                     ? remaining / (p.alignment == CUI_MARKER_ALIGN_CENTER ? 2 : 1)
                     : 0;
    cui_begin_box(ui, id,
                  (cui_box){.width = o.width,
                            .border = t->border,
                            .custom_border_edges = o.variant == CUI_MARKER_BORDER,
                            .border_edges = {.bottom = o.variant == CUI_MARKER_BORDER ? 1 : 0}});
    cui_begin_box(ui, cui_status_child_id(id, 103),
                  (cui_box){.row = true,
                            .width = o.width,
                            .gap = 8,
                            .align_y = CUI_ALIGN_CENTER,
                            .height = slots ? 0 : 16});
    if (o.role != CUI_ROLE_NONE) {
        cui_interact(ui, id, o.role, o.name, false, false, 0);
        cui_set_tab_stop(ui, id, false);
    }
    if (o.variant == CUI_MARKER_SEPARATOR && p.alignment != CUI_MARKER_ALIGN_START) {
        cui_begin_box(ui, cui_status_child_id(id, 100),
                      (cui_box){.width = fmaxf(0, line - 8),
                                .height = 1,
                                .fixed_width = true,
                                .background = t->border});
        cui_end_box(ui);
    } else if (o.variant != CUI_MARKER_SEPARATOR && p.alignment != CUI_MARKER_ALIGN_START)
        cui_status_spacer(
            ui, cui_status_child_id(id, 100),
            fmaxf(0, remaining / (p.alignment == CUI_MARKER_ALIGN_CENTER ? 2 : 1) - 8));
    if (p.spinner)
        cui_spinner(ui, cui_status_child_id(id, 101), t, 16, p.phase, o.reduced_motion);
    for (size_t i = 0; i < count; i++) {
        const cui_marker_child *c = &children[i];
        cui_id child = cui_status_child_id(id, i);
        cui_begin_box(ui, child,
                      (cui_box){.width = widths[i],
                                .fixed_width = widths[i] > 0,
                                .height = c->kind == CUI_MARKER_ICON ? 16 : 0,
                                .row = true,
                                .align_x = p.alignment == CUI_MARKER_ALIGN_END ? CUI_ALIGN_END
                                           : p.alignment == CUI_MARKER_ALIGN_CENTER
                                               ? CUI_ALIGN_CENTER
                                               : CUI_ALIGN_START,
                                .align_y = CUI_ALIGN_CENTER});
        if (c->kind == CUI_MARKER_TEXT) {
            cui_status_line(ui, c->text, font, t->muted, line_height, style);
            cui_track_bounds(ui, child, &state->text_bounds[i]);
            if (o.loading && !o.reduced_motion && o.loading_style == CUI_MARKER_SHIMMER) {
                bool dark = t->background.r + t->background.g + t->background.b < 384;
                cui_color highlight =
                    o.custom_highlight ? o.highlight : cui_status_highlight(t, t->muted, dark);
                cui_status_shimmer(ui, cui_status_child_id(child, 50), widths[i], c->text, font,
                                   highlight, p.phase, o.shimmer_spread, o.absolute_spread, dark,
                                   line_height, style);
            }
        } else if (c->render)
            c->render(ui, cui_status_child_id(child, 49), c->user, font, t->muted,
                      c->kind == CUI_MARKER_CONTENT ? p.rich_opacity : 1);
        else if (c->text.length)
            cui_text(ui, c->text, font, t->muted);
        cui_end_box(ui);
    }
    if (o.variant == CUI_MARKER_SEPARATOR && p.alignment != CUI_MARKER_ALIGN_END) {
        cui_begin_box(ui, cui_status_child_id(id, 102),
                      (cui_box){.width = fmaxf(0, line - 8),
                                .height = 1,
                                .fixed_width = true,
                                .background = t->border});
        cui_end_box(ui);
    }
    if (o.variant != CUI_MARKER_SEPARATOR && p.alignment == CUI_MARKER_ALIGN_CENTER)
        cui_status_spacer(ui, cui_status_child_id(id, 102), fmaxf(0, remaining / 2 - 8));
    cui_end_box(ui);
    if (o.variant == CUI_MARKER_BORDER) {
        cui_begin_box(ui, cui_status_child_id(id, 104), (cui_box){.height = 8, .width = 1});
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return true;
}
bool cui_marker(cui_context *ui, cui_id id, const cui_theme *t, cui_marker_state *state,
                const cui_marker_child *children, size_t count, cui_marker_options o) {
    if (!ui || !t)
        return false;
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_control_label_type type =
        cui_control_label_typography(ui, defaults, t->font_size, 0, true);
    const cui_text_style *style = defaults.fields & ~CUI_TEXT_DEFAULT_COLOR ? &type.style : NULL;
    cui_theme scoped = *t;
    scoped.font_size = type.size;
    if (defaults.fields & CUI_TEXT_DEFAULT_COLOR)
        scoped.muted = defaults.color;
    return cui_marker_styled(ui, id, &scoped, state, children, count, o, type.line_height, style);
}
#include "cui/cui_components.h"
typedef struct {
    const cui_theme *theme;
    cui_id id;
    cui_str name;
    cui_color ink;
} cui_status_close_icon;
static void cui_status_notification_close_content(cui_context *ui, void *user) {
    const cui_status_close_icon *icon = user;
    (void)cui_icon_named(
        ui, icon->id, icon->theme, icon->name,
        (cui_icon_options){.size = CUI_ICON_XSMALL, .custom_color = true, .color = icon->ink});
}
static cui_id cui_status_notification_element(cui_id id, cui_notification_id n) {
    return cui_status_child_id(id, (size_t)(n.type ^ (n.key + UINT64_C(0x9e3779b97f4a7c15) +
                                                      (n.type << 6) + (n.type >> 2))));
}
cui_id cui_notification_part_id(cui_id id, cui_notification_id logical,
                                cui_notification_part part) {
    if (!id || (!logical.type && !logical.key))
        return 0;
    cui_id card = cui_status_notification_element(id, logical);
    switch (part) {
    case CUI_NOTIFICATION_PART_CARD:
        return card;
    case CUI_NOTIFICATION_PART_CONTENT:
        return cui_status_child_id(card, 302);
    case CUI_NOTIFICATION_PART_ACTION:
        return cui_status_child_id(card, 301);
    case CUI_NOTIFICATION_PART_CLOSE:
        return cui_status_child_id(card, 300);
    default:
        return 0;
    }
}
static bool cui_status_notification_bottom(cui_notification_anchor a) {
    return a >= CUI_NOTIFICATION_BOTTOM_LEFT && a <= CUI_NOTIFICATION_BOTTOM_RIGHT;
}
static cui_color cui_status_notification_color(cui_color c, float alpha) {
    c.a = (uint8_t)(c.a * fmaxf(0, fminf(alpha, 1)));
    return c;
}
static void cui_status_notification_close_fill(void *user, const cui_button_style_info *info,
                                               const cui_button_style_paint *current,
                                               cui_button_paint_patch *patch) {
    (void)current;
    const cui_color *fills = user;
    patch->fields = CUI_BUTTON_PAINT_BACKGROUND;
    patch->paint.root.background = fills[info->phase];
}

static bool cui_status_notification_close_button(cui_context *ui, cui_id card,
                                                 const cui_theme *theme, float width, float height,
                                                 const cui_notification_close_style *style,
                                                 float alpha) {
    cui_status_close_icon icon = {theme, cui_status_child_id(card, 315), cui_string("close"),
                                  theme->muted};
    cui_button_options options = {.variant = CUI_BUTTON_GHOST,
                                  .size = CUI_CONTROL_XSMALL,
                                  .width = width,
                                  .height = height,
                                  .content = cui_status_notification_close_content,
                                  .content_user = &icon};
    cui_id id = cui_status_child_id(card, 300);
    cui_str label = cui_string("Close");
    if (!style)
        return cui_button_ex(ui, id, theme, label, options);

    if (style->icon.length)
        icon.name = style->icon;
    if (style->custom_icon_color)
        icon.ink = cui_status_notification_color(style->icon_color, alpha);
    cui_theme focused_theme;
    if (style->custom_focus_color) {
        focused_theme = *theme;
        focused_theme.focus = cui_status_notification_color(style->focus_color, alpha);
        theme = &focused_theme;
    }
    options.custom_cursor = style->custom_cursor;
    options.cursor = style->cursor;
    options.custom_corners = style->custom_corners;
    options.corner_radii = style->corners;
    /* Only Button's instance, hover and active callbacks index these fills. */
    cui_color fills[3] = {
        [CUI_BUTTON_STYLE_INSTANCE] = cui_status_notification_color(style->fill[0], alpha),
        [CUI_BUTTON_STYLE_HOVER] = cui_status_notification_color(style->fill[1], alpha),
        [CUI_BUTTON_STYLE_ACTIVE] = cui_status_notification_color(style->fill[2], alpha)};
    cui_button_styles styles = {
        .instance = style->custom_fill[0] ? cui_status_notification_close_fill : NULL,
        .hovered = style->custom_fill[1] ? cui_status_notification_close_fill : NULL,
        .active = style->custom_fill[2] ? cui_status_notification_close_fill : NULL,
        .user = fills};
    return cui_button_styled_focus_ex(ui, id, theme, label, options, styles, style->focus_mode);
}

static cui_theme cui_status_notification_theme(const cui_theme *t, float alpha) {
    cui_theme copy = *t;
    cui_color *colors[] = {&copy.background,
                           &copy.surface,
                           &copy.popover,
                           &copy.text,
                           &copy.muted,
                           &copy.border,
                           &copy.primary,
                           &copy.on_primary,
                           &copy.secondary,
                           &copy.secondary_foreground,
                           &copy.accent,
                           &copy.accent_foreground,
                           &copy.link,
                           &copy.link_hover,
                           &copy.link_active,
                           &copy.input,
                           &copy.input_background};
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
        *colors[i] = cui_status_notification_color(*colors[i], alpha);
    for (size_t i = 0; i < CUI_THEME_BUTTON_COUNT; i++) {
        cui_theme_button_colors *p = &copy.buttons[i];
        cui_color *palette[] = {&p->normal,         &p->hover,
                                &p->active,         &p->foreground,
                                &p->outline_normal, &p->outline_hover,
                                &p->outline_active, &p->border,
                                &p->outline_border, &p->outline_foreground};
        for (size_t j = 0; j < sizeof(palette) / sizeof(palette[0]); j++)
            *palette[j] = cui_status_notification_color(*palette[j], alpha);
    }
    return copy;
}
static float cui_status_notification_ease(float phase) {
    float u = phase;
    for (int i = 0; i < 6; i++) {
        float x = 3 * (1 - u) * (1 - u) * u * .25f + 3 * (1 - u) * u * u * .25f + u * u * u;
        float dx =
            .75f * (1 - u) * (1 - u) + 6 * (1 - u) * u * (.25f - .25f) + 3 * u * u * (1 - .25f);
        if (dx < .00001f)
            break;
        u = fmaxf(0, fminf(1, u - (x - phase) / dx));
    }
    return 3 * (1 - u) * (1 - u) * u * .1f + 3 * (1 - u) * u * u + u * u * u;
}
static float cui_status_notification_source_ease(float phase) {
    /* Pinned gpui-base unit-Bezier solver for (.25,.1,.25,1).
     * Eight Newton steps and bounded bisection preserve finite sampling. */
    const float cx = 3 * .25f, cy = 3 * .1f;
    const float bx = 3 * (.25f - .25f) - cx, by = 3 * (1 - .1f) - cy;
    const float ax = 1 - cx - bx, ay = 1 - cy - by;
    float u = phase;
    for (int i = 0; i < 8; i++) {
        float error = ((ax * u + bx) * u + cx) * u - phase;
        if (fabsf(error) < 1e-6f)
            return fmaxf(0, fminf(1, ((ay * u + by) * u + cy) * u));
        float slope = (3 * ax * u + 2 * bx) * u + cx;
        if (fabsf(slope) < 1e-6f)
            break;
        u = fmaxf(0, fminf(1, u - error / slope));
    }
    float low = 0, high = 1;
    u = phase;
    for (int i = 0; i < 32; i++) {
        float x = ((ax * u + bx) * u + cx) * u;
        if (fabsf(x - phase) < 1e-6f)
            break;
        if (x < phase)
            low = u;
        else
            high = u;
        u = (low + high) / 2;
    }
    return fmaxf(0, fminf(1, ((ay * u + by) * u + cy) * u));
}
static void cui_status_notification_spring(float *position, float *velocity, float target,
                                           double dt, float epsilon) {
    /* Closed-form critically damped response, stable for large frame intervals. */
    float omega = 15.7079632679f, delta = *position - target, step = (float)fmin(dt, 1),
          decay = expf(-omega * step), c = *velocity + omega * delta;
    *position = target + (delta + c * step) * decay;
    *velocity = (*velocity - omega * c * step) * decay;
    if (fabsf(*position - target) < epsilon && fabsf(*velocity) < epsilon) {
        *position = target;
        *velocity = 0;
    }
}
static void cui_status_notification_shadow(cui_context *ui, cui_id id, cui_rect b,
                                           cui_corner_radii corners, float opacity, int16_t layer) {
    for (size_t shadow = 0; shadow < 2; shadow++)
        for (size_t ring = 0; ring < 8; ring++) {
            float blur = shadow ? 3 : 7.5f, spread = shadow ? -4 : -3, offset = shadow ? 4 : 10,
                  extent = spread + blur * (1 - (float)ring / 8);
            float width = fmaxf(0, b.w + 2 * extent), height = fmaxf(0, b.h + 2 * extent);
            if (width <= 0 || height <= 0)
                continue;
            cui_color ink = {0, 0, 0, (uint8_t)(255 * .1f * opacity / 8)};
            if (!ink.a)
                continue;
            cui_begin_portal(ui, cui_status_child_id(id, shadow * 8 + ring),
                             (cui_box){.width = width,
                                       .height = height,
                                       .custom_corners = true,
                                       .corner_radii = {fmaxf(0, corners.top_left + extent),
                                                        fmaxf(0, corners.top_right + extent),
                                                        fmaxf(0, corners.bottom_left + extent),
                                                        fmaxf(0, corners.bottom_right + extent)},
                                       .background = ink,
                                       .inert = true},
                             (cui_rect){b.x - extent, b.y - extent + offset, width, height}, layer);
            cui_end_box(ui);
        }
}
enum {
    CUI_STATUS_NOTIFICATION_PADDING = 14,
    CUI_STATUS_NOTIFICATION_GAP = 12,
    CUI_STATUS_NOTIFICATION_CLOSE_INSET = 4,
    CUI_STATUS_NOTIFICATION_CLOSE_SIZE = 28,
    CUI_STATUS_NOTIFICATION_CLOSE_LANE = 24
};
static void cui_status_notification_icon(cui_context *ui, cui_id id, const cui_theme *t,
                                         const cui_notification *n, float alpha, float size) {
    cui_color color = n->kind == CUI_NOTIFICATION_SUCCESS   ? t->success
                      : n->kind == CUI_NOTIFICATION_WARNING ? t->warning
                      : n->kind == CUI_NOTIFICATION_ERROR   ? t->danger
                      : n->kind == CUI_NOTIFICATION_INFO    ? t->info
                                                            : t->muted;
    color = cui_status_notification_color(color, alpha);
    if (n->kind == CUI_NOTIFICATION_UNTYPED) {
        cui_begin_box(ui, id, (cui_box){.width = size, .fixed_width = true, .clip = true});
        cui_text_line(ui, n->icon, t->font_size, color, 0, (cui_text_style){0});
        cui_end_box(ui);
        return;
    }
    const char *icon = n->kind == CUI_NOTIFICATION_SUCCESS   ? "circle-check"
                       : n->kind == CUI_NOTIFICATION_WARNING ? "triangle-alert"
                       : n->kind == CUI_NOTIFICATION_ERROR   ? "circle-x"
                                                             : "info";
    (void)cui_icon_named(
        ui, id, t, cui_string(icon),
        (cui_icon_options){
            .size = CUI_ICON_CUSTOM, .custom_size = size, .custom_color = true, .color = color});
}
static void cui_status_notification_slot(cui_context *ui, cui_id id, float width, float alpha,
                                         cui_notification_retained_slot_fn render, void *user) {
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .fixed_width = true,
                            .clip = true,
                            .custom_opacity = true,
                            .opacity = alpha});
    render(user, width);
    cui_end_box(ui);
}
typedef struct {
    cui_id scope;
    cui_notification_activation_handler handler;
} cui_status_activation_dispatch;
static bool cui_status_notification_activation(cui_context *ui,
                                               cui_status_activation_dispatch dispatch,
                                               cui_notification_id id, cui_id trigger,
                                               cui_notification_activation_kind kind,
                                               cui_notification_activation_event *out) {
    if (!dispatch.scope)
        return false;
    uint64_t frame = cui_frame_sequence(ui);
    if (!frame)
        return false;
    size_t count = 0;
    cui_frame_events(ui, &count);
    cui_notification_activation_event event = {.id = id, .kind = kind, .trigger = trigger};
    cui_activation_snapshot first = {0};
    for (size_t i = 0; i < count; ++i) {
        if (cui_event_accepted_activation(ui, i) != trigger)
            continue;
        if (!event.activation_count)
            (void)cui_event_activation_snapshot(ui, i, &first);
        event.activation_count++;
    }
    if (event.activation_count == 0)
        return false;
    if (event.activation_count != 1 || !cui_component_event_from_activation(
                                           &event.metadata, CUI_COMPONENT_EVENT_ACTIVATE, &first)) {
        cui_component_event_init(&event.metadata, CUI_COMPONENT_EVENT_ACTIVATE, dispatch.scope,
                                 CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        event.metadata.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
        event.metadata.frame_sequence = frame;
    }
    event.metadata.target = dispatch.scope;
    *out = event;
    return true;
}
static void cui_status_notification_action(cui_context *ui, cui_id trigger, const cui_theme *theme,
                                           const cui_notification *note, float width,
                                           cui_status_activation_dispatch dispatch) {
    if (!cui_button_ex(ui, trigger, theme, note->action_label,
                       (cui_button_options){.size = CUI_CONTROL_SMALL,
                                            .variant = CUI_BUTTON_PRIMARY,
                                            .width = width}))
        return;
    cui_notification_activation_event event;
    bool observed = dispatch.handler.fn &&
                    cui_status_notification_activation(ui, dispatch, note->id, trigger,
                                                       CUI_NOTIFICATION_ACTIVATION_ACTION, &event);
    if (note->on_action)
        note->on_action(note->user, note->id);
    if (observed)
        dispatch.handler.fn(dispatch.handler.user, &event);
}
static void cui_status_notification_text(cui_context *ui, const cui_theme *theme,
                                         const cui_notification *note, float alpha,
                                         bool responsive) {
    cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    cui_color ink = (defaults.fields & CUI_TEXT_DEFAULT_COLOR)
                        ? cui_status_notification_color(defaults.color, alpha)
                        : theme->text;
    const cui_str copy[] = {note->title, note->message};
    for (size_t i = 0; i < sizeof copy / sizeof *copy; ++i) {
        if (!copy[i].length)
            continue;
        cui_text_defaults_v2 role = defaults;
        if (i == 0 && responsive && !(role.fields & CUI_TEXT_DEFAULT_WEIGHT))
            role.style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
        cui_control_label_type type =
            cui_control_label_typography(ui, role, theme->font_size, 0, true);
        if (responsive)
            (void)cui_text_paragraph_colored(ui, copy[i], type.size, ink, type.line_height,
                                             type.style, true, NULL, 0);
        else
            cui_text_ex(ui, copy[i], type.size, ink, type.line_height, type.style);
    }
}

static void cui_status_notification_body(cui_context *ui, cui_id card, const cui_theme *t,
                                         const cui_theme *theme, const cui_notification *n,
                                         float alpha, float card_width,
                                         cui_notification_retained_slot_fn retained_body,
                                         cui_notification_retained_slot_fn retained_action,
                                         cui_status_activation_dispatch dispatch) {
    float row_width = fmaxf(1, card_width - 2 * CUI_STATUS_NOTIFICATION_PADDING -
                                   CUI_STATUS_NOTIFICATION_CLOSE_LANE);
    bool has_icon = n->kind != CUI_NOTIFICATION_UNTYPED || n->icon.length;
    float icon_width = n->kind == CUI_NOTIFICATION_UNTYPED && has_icon
                           ? cui_measure_text(ui, n->icon, t->font_size).width
                           : t->font_size;
    float icon_size = has_icon ? fminf(icon_width, row_width / 3) : 0;
    float icon_gap = has_icon ? fminf(CUI_STATUS_NOTIFICATION_GAP, row_width / 6) : 0;
    float body_width = row_width - icon_size - icon_gap;
    cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    float action_width =
        n->action ? 80
        : n->action_label.length
            ? cui_measure_text_ex(ui, n->action_label, t->font_size * .8f, defaults.style).width +
                  2 * t->padding * .8f + 12
            : 0;
    float copy_size = defaults.font_size > 0 ? defaults.font_size : t->font_size;
    float inline_width = body_width - action_width - CUI_STATUS_NOTIFICATION_GAP;
    bool action_below = retained_action || (action_width > 0 && inline_width < 6 * copy_size);
    float content_width = !action_below && action_width > 0 ? inline_width : body_width;
    cui_begin_box(ui, cui_status_child_id(card, 311), (cui_box){.row = true, .gap = icon_gap});
    if (has_icon)
        cui_status_notification_icon(ui, cui_status_child_id(card, 314), t, n, alpha, icon_size);
    cui_begin_box(ui, cui_status_child_id(card, 316),
                  (cui_box){.row = !action_below,
                            .width = body_width,
                            .fixed_width = true,
                            .gap = action_below ? 8 : CUI_STATUS_NOTIFICATION_GAP});
    cui_begin_box(ui, cui_status_child_id(card, 302),
                  (cui_box){.width = content_width, .fixed_width = true, .gap = 4, .clip = true});
    if (n->title.length || n->message.length) {
        /* Clay's clip viewport leaves its contents unconstrained. Give built-in
         * paragraphs a fixed-width inner box so they wrap inside that viewport. */
        cui_begin_box(ui, cui_status_child_id(card, 318),
                      (cui_box){.width = content_width, .fixed_width = true, .gap = 4});
        cui_status_notification_text(ui, theme, n, alpha, true);
        cui_end_box(ui);
    }
    if (retained_body)
        cui_status_notification_slot(ui, cui_status_child_id(card, 319), content_width, alpha,
                                     retained_body, n->content_user);
    else if (n->content)
        n->content(ui, cui_status_child_id(card, 303), n->content_user, t->font_size, theme->text,
                   alpha);
    cui_end_box(ui);
    if (retained_action) {
        cui_status_notification_slot(ui, cui_status_child_id(card, 317), body_width, alpha,
                                     retained_action, n->action_user);
    } else if (action_width > 0) {
        action_width = action_below && n->action ? body_width : fminf(action_width, body_width);
        cui_begin_box(ui, cui_status_child_id(card, 317),
                      (cui_box){.width = action_width, .fixed_width = true, .clip = true});
        if (n->action)
            n->action(ui, cui_status_child_id(card, 301), n->action_user, t->font_size, theme->text,
                      alpha);
        else
            cui_status_notification_action(ui, cui_status_child_id(card, 301), theme, n,
                                           action_width, dispatch);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    cui_end_box(ui);
}

static void cui_status_notification_legacy_body(cui_context *ui, cui_id card, const cui_theme *t,
                                                const cui_theme *theme, cui_notification n,
                                                float alpha, float card_width,
                                                cui_status_activation_dispatch dispatch) {
    cui_status_spacer(ui, cui_status_child_id(card, 310), 2);
    cui_begin_box(ui, cui_status_child_id(card, 311), (cui_box){.row = true, .gap = 12});
    bool has_icon = n.kind != CUI_NOTIFICATION_UNTYPED || n.icon.length;
    if (has_icon) {
        cui_color color = n.kind == CUI_NOTIFICATION_SUCCESS   ? t->success
                          : n.kind == CUI_NOTIFICATION_WARNING ? t->warning
                          : n.kind == CUI_NOTIFICATION_ERROR   ? t->danger
                          : n.kind == CUI_NOTIFICATION_INFO    ? t->info
                                                               : t->muted;
        const char *icon = n.kind == CUI_NOTIFICATION_SUCCESS   ? "circle-check"
                           : n.kind == CUI_NOTIFICATION_WARNING ? "triangle-alert"
                           : n.kind == CUI_NOTIFICATION_ERROR   ? "circle-x"
                                                                : "info";
        if (n.kind == CUI_NOTIFICATION_UNTYPED)
            cui_text(ui, n.icon, t->font_size, cui_status_notification_color(color, alpha));
        else
            (void)cui_icon_named(
                ui, cui_status_child_id(card, 314), t, cui_string(icon),
                (cui_icon_options){.custom_color = true,
                                   .color = cui_status_notification_color(color, alpha)});
    }
    float action_width = n.action ? 80
                         : n.action_label.length
                             ? cui_measure_text(ui, n.action_label, t->font_size * .8f).width +
                                   2 * t->padding * .8f + 12
                             : 0;
    float content_width = fmaxf(1, card_width - 32 - (has_icon ? 28 : 0) - action_width - 24);
    cui_begin_box(ui, cui_status_child_id(card, 302),
                  (cui_box){.width = content_width, .gap = 4, .clip = true});
    cui_status_notification_text(ui, theme, &n, alpha, false);
    if (n.content)
        n.content(ui, cui_status_child_id(card, 303), n.content_user, t->font_size, theme->text,
                  alpha);
    cui_end_box(ui);
    if (n.action)
        n.action(ui, cui_status_child_id(card, 301), n.action_user, t->font_size, theme->text,
                 alpha);
    else if (n.action_label.length)
        cui_status_notification_action(ui, cui_status_child_id(card, 301), theme, &n, 0, dispatch);
    /* Keep action content clear of the independent close hit target.
     * Reserve this lane even when Close is hidden to avoid hover reflow. */
    cui_begin_box(ui, cui_status_child_id(card, 316), (cui_box){.width = 24, .height = 1});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_status_spacer(ui, cui_status_child_id(card, 312), 2);
}

typedef struct {
    cui_notification_close_handler handler;
    uint64_t frame;
} cui_status_notification_observation;
static void cui_status_observe_close(void *user, const cui_notification_close_event *event) {
    const cui_status_notification_observation *observation = user;
    cui_notification_close_event copy = *event;
    if (observation->frame) {
        copy.metadata.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
        copy.metadata.frame_sequence = observation->frame;
    }
    observation->handler.fn(observation->handler.user, &copy);
}
static cui_notification_advance
cui_status_notifications_render(cui_context *ui, cui_id id, const cui_theme *t,
                                cui_notification_state *s, cui_rect viewport, double now,
                                bool responsive, cui_notification_retained_hooks hooks,
                                cui_notification_handlers observers, bool *submitted) {
    cui_notification_advance result = {0};
    if (!ui || !t || !s || !isfinite(now) || now < 0 || !isfinite(viewport.x) ||
        !isfinite(viewport.y) || !isfinite(viewport.w) || viewport.w <= 0 ||
        !isfinite(viewport.h) || viewport.h <= 0 || !isfinite(viewport.x + viewport.w) ||
        !isfinite(viewport.y + viewport.h))
        return result;
    bool expanded[8] = {0}, paused = false;
    cui_id focused = cui_focused(ui);
    for (size_t anchor = 0; anchor < 8; anchor++) {
        cui_id stack = cui_status_child_id(id, anchor + 500);
        expanded[anchor] = cui_hovered(ui, stack) || cui_focus_within(ui, stack);
        for (size_t i = 0; i < s->count; i++) {
            cui_notification *n = &s->entries[i].notification;
            cui_notification_anchor a = n->custom_placement ? n->placement : s->settings.placement;
            if (a != (cui_notification_anchor)anchor)
                continue;
            cui_id card = cui_status_notification_element(id, n->id);
            expanded[anchor] |= cui_hovered(ui, card) || focused == card ||
                                focused == cui_status_child_id(card, 300) ||
                                focused == cui_status_child_id(card, 301);
        }
        paused |= expanded[anchor];
    }
    size_t event_count;
    const cui_event *events = cui_frame_events(ui, &event_count);
    for (size_t ev = 0; ev < event_count; ev++)
        if (events[ev].pointer_button == CUI_POINTER_MIDDLE) {
            if (events[ev].type == CUI_EVENT_POINTER_DOWN) {
                s->middle_pressed = false;
                for (size_t i = s->count; i > 0; i--) {
                    cui_notification_entry *e = &s->entries[i - 1];
                    cui_rect b = e->bounds;
                    if (cui_notification_visible(s, i - 1) && e->phase != CUI_NOTIFICATION_ENDING &&
                        events[ev].x >= b.x && events[ev].x < b.x + b.w && events[ev].y >= b.y &&
                        events[ev].y < b.y + b.h) {
                        s->middle_capture = e->notification.id;
                        s->middle_pressed = true;
                        break;
                    }
                }
            } else if (events[ev].type == CUI_EVENT_POINTER_UP && s->middle_pressed) {
                s->middle_pressed = false;
                for (size_t i = 0; i < s->count; i++) {
                    cui_notification_entry *e = &s->entries[i];
                    cui_rect b = e->bounds;
                    if (e->notification.id.type == s->middle_capture.type &&
                        e->notification.id.key == s->middle_capture.key &&
                        cui_notification_visible(s, i) && events[ev].x >= b.x &&
                        events[ev].x < b.x + b.w && events[ev].y >= b.y &&
                        events[ev].y < b.y + b.h) {
                        cui_notification_dismiss(s, e->notification.id, now);
                        cui_invalidate(ui);
                        break;
                    }
                }
            }
        }
    cui_status_notification_observation observation = {observers.close, cui_frame_sequence(ui)};
    cui_notification_close_handler close_handler = {0};
    if (observers.close.fn)
        close_handler = (cui_notification_close_handler){cui_status_observe_close, &observation};
    result = cui_notification_update_retained(s, id, now, paused, close_handler, hooks.closed);
    cui_status_activation_dispatch dispatch = {observers.activation.fn || hooks.activation ? id : 0,
                                               observers.activation};
    bool source_reduced =
        s->motion_policy == CUI_NOTIFICATION_MOTION_SOURCE && s->settings.reduced_motion;
    if (source_reduced)
        result.next_wake_seconds = 0;
    double dt = fmax(0, now - s->last_render);
    s->last_render = fmax(now, s->last_render);
    for (size_t anchor = 0; anchor < 8; anchor++) {
        size_t indices[CUI_NOTIFICATION_MAX_ITEMS], count = 0;
        float heights[CUI_NOTIFICATION_MAX_ITEMS];
        for (size_t i = 0; i < s->count; i++) {
            cui_notification_entry *e = &s->entries[i];
            cui_notification_anchor a = e->notification.custom_placement ? e->notification.placement
                                                                         : s->settings.placement;
            if (cui_notification_visible(s, i) && a == (cui_notification_anchor)anchor) {
                indices[count] = i;
                heights[count] = e->notification.height > 0 ? e->notification.height
                                 : e->bounds.h > 0          ? e->bounds.h
                                                            : 64;
                count++;
            }
        }
        if (!count) {
            s->stack_bounds[anchor] = (cui_rect){0};
            continue;
        }
        bool bottom = cui_status_notification_bottom((cui_notification_anchor)anchor);
        cui_notification_geometry geometry;
        cui_notification_stack_geometry(heights, count, 0, bottom, &geometry);
        float target_height =
            expanded[anchor] ? geometry.expanded_height : geometry.collapsed_height;
        if (!s->stack_initialized[anchor] || s->settings.reduced_motion) {
            s->stack_height[anchor] = target_height;
            s->stack_initialized[anchor] = true;
        } else
            cui_status_notification_spring(&s->stack_height[anchor], &s->stack_velocity[anchor],
                                           target_height, dt, .1f);
        if (s->stack_height[anchor] != target_height) {
            cui_invalidate(ui);
            result.next_wake_seconds = now + 1.0 / 60;
        }
        float stack_height = s->stack_height[anchor];
        const float inner_width = viewport.w - s->settings.margin_left - s->settings.margin_right;
        const float width = fminf(s->settings.width, fminf(viewport.w, fmaxf(1, inner_width)));
        const float previous_width = s->stack_bounds[anchor].w;
        float x = viewport.x + s->settings.margin_left, y = viewport.y + s->settings.margin_top;
        if (anchor == CUI_NOTIFICATION_TOP_CENTER || anchor == CUI_NOTIFICATION_BOTTOM_CENTER)
            x = viewport.x + (viewport.w - width) / 2;
        else if (anchor == CUI_NOTIFICATION_TOP_RIGHT || anchor == CUI_NOTIFICATION_BOTTOM_RIGHT ||
                 anchor == CUI_NOTIFICATION_RIGHT_CENTER)
            x = viewport.x + viewport.w - s->settings.margin_right - width;
        x = fmaxf(viewport.x, fminf(x, viewport.x + viewport.w - width));
        if (bottom)
            y = viewport.y + viewport.h - s->settings.margin_bottom - stack_height;
        else if (anchor == CUI_NOTIFICATION_LEFT_CENTER || anchor == CUI_NOTIFICATION_RIGHT_CENTER)
            y = viewport.y + (viewport.h - stack_height) / 2;
        cui_id stack = cui_status_child_id(id, anchor + 500);
        cui_begin_portal(
            ui, stack,
            (cui_box){
                .width = width, .height = stack_height, .fixed_width = true, .fixed_height = true},
            (cui_rect){x, y, width, stack_height}, 20);
        cui_track_bounds(ui, stack, &s->stack_bounds[anchor]);
        cui_interact(ui, stack, CUI_ROLE_GROUP, cui_string("Notifications"), false, false, 0);
        cui_set_tab_stop(ui, stack, false);
        cui_begin_focus_scope_v1(ui, stack, (cui_focus_scope_options_v1){.pass_escape = true});
        for (size_t position = 0; position < count; position++) {
            cui_notification_entry *e = &s->entries[indices[position]];
            cui_notification n = e->notification;
            cui_notification_stack_geometry(heights, count, position, bottom, &geometry);
            float target_y = expanded[anchor] ? geometry.expanded_y : geometry.collapsed_y,
                  inset =
                      expanded[anchor] ? 0 : width * (.05f * fminf((float)geometry.rank, 2) / 2),
                  target_width = width - 2 * inset;
            if (!e->motion_initialized || s->settings.reduced_motion) {
                e->motion_y = target_y;
                e->motion_width = target_width;
                e->visibility = (!expanded[anchor] && geometry.rank >= 3) ? 0 : 1;
                e->motion_initialized = true;
            } else {
                cui_status_notification_spring(&e->motion_y, &e->velocity_y, target_y, dt, .1f);
                /* The spring animates stack depth. Rebase its width in the
                 * current viewport so resizing itself has no spring lag. */
                if (previous_width > 0 && previous_width != width) {
                    double scale = (double)width / previous_width;
                    e->motion_width = (float)(e->motion_width * scale);
                    e->velocity_width = (float)(e->velocity_width * scale);
                } else if (previous_width <= 0) {
                    e->motion_width = target_width;
                    e->velocity_width = 0;
                }
                cui_status_notification_spring(&e->motion_width, &e->velocity_width, target_width,
                                               dt, .1f);
            }
            bool hidden = !expanded[anchor] && geometry.rank >= 3;
            if (s->settings.reduced_motion)
                e->visibility = hidden ? 0 : 1;
            else
                cui_status_notification_spring(&e->visibility, &e->velocity_visibility,
                                               hidden ? 0 : 1, dt, .001f);
            bool moving = e->motion_y != target_y || e->motion_width != target_width ||
                          e->visibility != (hidden ? 0 : 1);
            float phase =
                (float)fmin(1, e->elapsed / (e->phase == CUI_NOTIFICATION_ENDING ? .2 : .4));
            float eased = s->settings.reduced_motion ? 1
                          : s->motion_policy == CUI_NOTIFICATION_MOTION_SOURCE
                              ? cui_status_notification_source_ease(phase)
                              : cui_status_notification_ease(phase);
            float distance = s->motion_policy == CUI_NOTIFICATION_MOTION_SOURCE ? 96 : 16;
            float alpha = e->phase == CUI_NOTIFICATION_STARTING ? eased
                          : e->phase == CUI_NOTIFICATION_ENDING ? 1 - eased
                                                                : 1,
                  slide = e->phase == CUI_NOTIFICATION_STARTING ? (1 - eased) * distance
                          : e->phase == CUI_NOTIFICATION_ENDING ? eased * distance
                                                                : 0;
            if (!bottom && anchor != CUI_NOTIFICATION_LEFT_CENTER &&
                anchor != CUI_NOTIFICATION_RIGHT_CENTER)
                slide = -slide;
            if (anchor == CUI_NOTIFICATION_LEFT_CENTER || anchor == CUI_NOTIFICATION_RIGHT_CENTER)
                slide = 0;
            float transition_alpha = alpha;
            alpha *= e->visibility;
            cui_theme theme = cui_status_notification_theme(t, alpha);
            cui_id card = cui_status_notification_element(id, n.id);
            float card_width = fminf(e->motion_width, width);
            float card_x = x + (width - card_width) / 2;
            float card_y = y + e->motion_y + slide;
            bool ending = e->phase == CUI_NOTIFICATION_ENDING;
            cui_notification_retained_slot_fn retained_body = n.content_user ? hooks.body : NULL;
            cui_notification_retained_slot_fn retained_action = n.action_user ? hooks.action : NULL;
            bool responsive_card = responsive || retained_body || retained_action;
            float radius = t->radius_lg;
            cui_box card_box = {.width = card_width,
                                .height = n.height,
                                .padding = CUI_STATUS_NOTIFICATION_PADDING,
                                .row = !responsive_card,
                                .custom_corners = true,
                                .corner_radii = {radius, radius, radius, radius},
                                .background = theme.popover,
                                .border = theme.border,
                                .border_width = 1,
                                .layout_only = hidden && e->visibility == 0,
                                .inert = hidden || ending};
            bool paint_overrides = (hooks.card_style || hooks.card_shadows) &&
                                   (!hidden || e->visibility > 0) && cui_frame_paint_enabled(ui);
            cui_notification_card_style style;
            if (paint_overrides && hooks.card_style && hooks.card_style(n.user, &style)) {
                if (style.custom_fill)
                    card_box.background = cui_status_notification_color(style.fill, alpha);
                if (style.custom_border_color)
                    card_box.border = cui_status_notification_color(style.border, alpha);
                if (style.custom_border_width)
                    card_box.border_width = style.border_width;
                if (style.custom_corners)
                    card_box.corner_radii = style.corners;
            }
            cui_notification_card_shadows shadows;
            bool custom_shadow =
                paint_overrides && hooks.card_shadows && hooks.card_shadows(n.user, &shadows);
            if (!custom_shadow && !hidden &&
                s->settings.shadow_policy == CUI_NOTIFICATION_SHADOW_LEGACY)
                cui_status_notification_shadow(
                    ui, cui_status_child_id(card, 320),
                    (cui_rect){card_x, card_y, card_width, heights[position]},
                    card_box.corner_radii, alpha * alpha * alpha, (int16_t)(21 + position));
            cui_begin_portal(ui, card, card_box, (cui_rect){card_x, card_y, card_width, n.height},
                             (int16_t)(21 + position));
            if (hooks.card_text_defaults) {
                cui_text_defaults_v2 type = hooks.card_text_defaults(n.user);
                if (type.fields && !cui_set_text_defaults_v2(ui, type))
                    *submitted = false;
            }
            if (custom_shadow) {
                for (size_t layer = 0; layer < shadows.count; ++layer)
                    shadows.layers[layer].layer.color =
                        cui_status_notification_color(shadows.layers[layer].layer.color, alpha);
                if (shadows.count &&
                    !cui_set_box_shadows(ui, shadows.layers, shadows.count, shadows.radii))
                    *submitted = false;
            } else if (!hidden && s->settings.shadow_policy == CUI_NOTIFICATION_SHADOW_SOURCE) {
                /* Source strength is alpha^3; source element opacity contributes
                 * once more. This path already fades its local theme colors. */
                float shadow_alpha = fmaxf(0, fminf(transition_alpha, 1));
                float visibility = fmaxf(0, fminf(e->visibility, 1));
                unsigned char ink = (unsigned char)lroundf(
                    25.5f * shadow_alpha * shadow_alpha * shadow_alpha * shadow_alpha * visibility);
                cui_drop_shadow layers[2] = {
                    {.offset_y = 10, .sigma = 7.5f, .spread = -3, .color = {0, 0, 0, ink}},
                    {.offset_y = 4, .sigma = 3, .spread = -4, .color = {0, 0, 0, ink}}};
                if (!cui_set_drop_shadows(ui, layers, 2, card_box.corner_radii))
                    *submitted = false;
            }
            cui_track_bounds(ui, card, &e->bounds);
            bool clickable = n.on_click || hooks.activation;
            cui_interaction interaction =
                cui_interact(ui, card, clickable ? CUI_ROLE_BUTTON : CUI_ROLE_ALERT,
                             n.message.length ? n.message : n.title, false, false, 0);
            cui_notification_activation_event card_activation = {
                .id = n.id, .kind = CUI_NOTIFICATION_ACTIVATION_CARD};
            cui_notification_activation_event close_activation;
            bool card_observed =
                interaction.activated &&
                cui_status_notification_activation(
                    ui, dispatch, n.id, card, CUI_NOTIFICATION_ACTIVATION_CARD, &card_activation);
            bool close_observed = false;
            cui_set_tab_stop(ui, card, clickable);
            if (n.title.length)
                cui_set_semantic_details(ui, card, (cui_semantic_details){.description = n.title});
            if (responsive_card)
                cui_status_notification_body(ui, card, t, &theme, &n, alpha, card_width,
                                             retained_body, retained_action, dispatch);
            else
                cui_status_notification_legacy_body(ui, card, t, &theme, n, alpha, card_width,
                                                    dispatch);
            bool close = false;
            /* The top card is independently dismissible before hover, including
             * for a passive alert with no other keyboard or touch target. */
            bool show_close = responsive_card ? !hidden && (geometry.rank == 0 || expanded[anchor])
                                              : cui_hovered(ui, card) || expanded[anchor];
            if (show_close) {
                cui_rect close_bounds = {card_x + card_width - 24, card_y + 4, 20, 20};
                float button_height = 0;
                if (responsive_card) {
                    float close_width = fminf(CUI_STATUS_NOTIFICATION_CLOSE_SIZE, card_width);
                    float close_height = n.height > 0
                                             ? fminf(CUI_STATUS_NOTIFICATION_CLOSE_SIZE, n.height)
                                             : CUI_STATUS_NOTIFICATION_CLOSE_SIZE;
                    float inset_x =
                        fminf(CUI_STATUS_NOTIFICATION_CLOSE_INSET, card_width - close_width);
                    float inset_y = n.height > 0 ? fminf(CUI_STATUS_NOTIFICATION_CLOSE_INSET,
                                                         n.height - close_height)
                                                 : CUI_STATUS_NOTIFICATION_CLOSE_INSET;
                    close_bounds = (cui_rect){card_x + card_width - close_width - inset_x,
                                              card_y + inset_y, close_width, close_height};
                    button_height = close_height;
                }
                cui_begin_portal(ui, cui_status_child_id(card, 313),
                                 (cui_box){.width = close_bounds.w,
                                           .height = close_bounds.h,
                                           .inert = responsive_card && ending},
                                 close_bounds, (int16_t)(21 + position));
                cui_notification_close_style close_style;
                bool custom_close = hooks.close_style && hooks.close_style(n.user, &close_style);
                close = cui_status_notification_close_button(
                    ui, card, &theme, close_bounds.w, button_height,
                    custom_close ? &close_style : NULL, alpha);
                close_observed = close && cui_status_notification_activation(
                                              ui, dispatch, n.id, cui_status_child_id(card, 300),
                                              CUI_NOTIFICATION_ACTIVATION_CLOSE, &close_activation);
                cui_end_box(ui);
            }
            cui_end_box(ui);
            if (close || interaction.activated) {
                cui_notification_dismiss(s, n.id, now);
                if (interaction.activated && n.on_click)
                    n.on_click(n.user, n.id);
                if (card_observed && dispatch.handler.fn)
                    dispatch.handler.fn(dispatch.handler.user, &card_activation);
                if (interaction.activated && hooks.activation)
                    hooks.activation(n.user, &card_activation);
                if (close_observed && dispatch.handler.fn)
                    dispatch.handler.fn(dispatch.handler.user, &close_activation);
                if (close_observed && hooks.activation)
                    hooks.activation(n.user, &close_activation);
                cui_invalidate(ui);
                result.changed = true;
            }
            if (moving) {
                cui_invalidate(ui);
                result.next_wake_seconds = now + 1.0 / 60;
            }
        }
        cui_end_focus_scope(ui);
        cui_end_box(ui);
    }
    for (size_t i = 0; i < s->count; i++) {
        if (s->entries[i].in_app && s->entries[i].phase != CUI_NOTIFICATION_PRESENT) {
            double wake =
                now + (source_reduced
                           ? fmax(0, (s->entries[i].phase == CUI_NOTIFICATION_ENDING ? .2 : .4) -
                                         s->entries[i].elapsed)
                           : 1.0 / 60);
            if (!result.next_wake_seconds || wake < result.next_wake_seconds)
                result.next_wake_seconds = wake;
        } else if (source_reduced && s->entries[i].in_app && !paused &&
                   s->entries[i].remaining >= 0) {
            double wake = now + fmin(.05, s->entries[i].remaining);
            if (!result.next_wake_seconds || wake < result.next_wake_seconds)
                result.next_wake_seconds = wake;
        }
    }
    if (result.changed)
        cui_invalidate(ui);
    return result;
}

static bool cui_status_notifications_checked(cui_context *ui, cui_id id, const cui_theme *theme,
                                             cui_notification_state *state, cui_rect viewport,
                                             double now, bool responsive,
                                             cui_notification_retained_hooks hooks,
                                             cui_notification_handlers observers,
                                             cui_notification_advance *out) {
    if (!ui || !theme || !state || !out || !state->entries || !state->capacity ||
        state->capacity > CUI_NOTIFICATION_MAX_ITEMS || state->count > state->capacity ||
        state->system_count > 100 || !cui_notification_settings_valid(state->settings) ||
        state->motion_policy < CUI_NOTIFICATION_MOTION_LEGACY ||
        state->motion_policy > CUI_NOTIFICATION_MOTION_SOURCE || !isfinite(now) || now < 0 ||
        !isfinite(viewport.x) || !isfinite(viewport.y) || !isfinite(viewport.w) ||
        viewport.w <= 0 || !isfinite(viewport.h) || viewport.h <= 0 ||
        !isfinite(viewport.x + viewport.w) || !isfinite(viewport.y + viewport.h) ||
        (state->settings.shadow_policy == CUI_NOTIFICATION_SHADOW_SOURCE &&
         (!isfinite(theme->radius_lg) || theme->radius_lg < 0 || theme->radius_lg > 16384)))
        return false;
    if (state->settings.shadow_policy == CUI_NOTIFICATION_SHADOW_SOURCE ||
        state->motion_policy == CUI_NOTIFICATION_MOTION_SOURCE) {
        if (!isfinite(state->last_render) || state->last_render < 0)
            return false;
        for (size_t i = 0; i < state->count; i++) {
            const cui_notification_entry *e = &state->entries[i];
            if (e->phase < CUI_NOTIFICATION_STARTING || e->phase > CUI_NOTIFICATION_ENDING ||
                !isfinite(e->elapsed) || e->elapsed < 0 || !isfinite(e->last_advance) ||
                !isfinite(e->visibility) || !isfinite(e->velocity_visibility))
                return false;
        }
    }
    bool submitted = true;
    cui_notification_advance next = cui_status_notifications_render(
        ui, id, theme, state, viewport, now, responsive, hooks, observers, &submitted);
    if (!submitted)
        return false;
    *out = next;
    return true;
}
bool cui_notifications_retained(cui_context *ui, cui_id id, const cui_theme *theme,
                                cui_notification_state *state, cui_rect viewport, double now,
                                bool responsive, cui_notification_retained_hooks hooks,
                                cui_notification_advance *out) {
    return cui_status_notifications_checked(ui, id, theme, state, viewport, now, responsive, hooks,
                                            (cui_notification_handlers){0}, out);
}
bool cui_notifications_observe(cui_context *ui, cui_id id, const cui_theme *theme,
                               cui_notification_state *state, cui_rect viewport, double now,
                               bool responsive, cui_notification_close_handler observer,
                               cui_notification_advance *out) {
    return cui_notifications_with_events(ui, id, theme, state, viewport, now, responsive,
                                         (cui_notification_handlers){.close = observer}, out);
}
bool cui_notifications_with_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                   cui_notification_state *state, cui_rect viewport, double now,
                                   bool responsive, cui_notification_handlers observers,
                                   cui_notification_advance *out) {
    return cui_frame_is_submitting(ui) &&
           cui_status_notifications_checked(ui, id, theme, state, viewport, now, responsive,
                                            (cui_notification_retained_hooks){0}, observers, out);
}
bool cui_notifications_checked(cui_context *ui, cui_id id, const cui_theme *theme,
                               cui_notification_state *state, cui_rect viewport, double now,
                               cui_notification_advance *out) {
    return cui_notifications_retained(ui, id, theme, state, viewport, now, false,
                                      (cui_notification_retained_hooks){0}, out);
}
bool cui_notifications_responsive(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_notification_state *state, cui_rect viewport, double now,
                                  cui_notification_advance *out) {
    return cui_notifications_retained(ui, id, theme, state, viewport, now, true,
                                      (cui_notification_retained_hooks){0}, out);
}
cui_notification_advance cui_notifications(cui_context *ui, cui_id id, const cui_theme *theme,
                                           cui_notification_state *state, cui_rect viewport,
                                           double now) {
    cui_notification_advance result = {0};
    (void)cui_notifications_checked(ui, id, theme, state, viewport, now, &result);
    return result;
}
