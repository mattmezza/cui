/* SPDX-License-Identifier: MIT */
#include "cui/cui_kbd.h"
#include "../base/cui_kbd_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_control_width_internal.h"
#include "cui_kbd_layout_internal.h"
#include <float.h>
#include <math.h>

static bool kbd_ready(cui_context *ui, cui_id id, const cui_theme *theme) {
    return ui && id && theme && cui_frame_is_submitting(ui) && isfinite(theme->font_size) &&
           theme->font_size > 0 && theme->font_size <= 512 && isfinite(theme->radius) &&
           theme->radius >= 0;
}

static cui_typography_token kbd_type(const cui_theme *theme, bool literal, bool plain,
                                     cui_text_defaults_v2 defaults,
                                     const cui_typography_token *custom_type) {
    float scale = theme->font_size / 16;
    cui_typography_token type = {.size = literal ? theme->font_size * .8f
                                         : plain ? theme->font_size
                                                 : 12 * scale,
                                 .line_height = literal || plain ? 0 : 12 * scale,
                                 .align = CUI_TEXT_ALIGN_CENTER,
                                 .wrap = true};
    if (custom_type)
        type = *custom_type;
    if (plain) {
        if (defaults.font_size > 0)
            type.size = defaults.font_size;
        type.line_height = defaults.line_height;
        type.style = defaults.style;
    }
    return type;
}

static cui_box kbd_box(cui_context *ui, const cui_theme *theme, cui_str label,
                       cui_kbd_options options, const cui_kbd_style *style, bool literal,
                       cui_typography_token type) {
    float scale = theme->font_size / 16;
    float border = !options.plain && options.outline ? 1 : 0;
    cui_box box = {0};
    if (style && style->box)
        box = *style->box;
    else if (literal) {
        box = (cui_box){.padding = CUI_KBD_LITERAL_PADDING,
                        .radius = theme->radius * .5f,
                        .background = theme->background,
                        .border = theme->border,
                        .border_width = 1};
    } else if (!options.plain) {
        cui_size measured = cui_measure_text_ex(ui, label, type.size, type.style);
        float line = type.line_height > 0 ? type.line_height : measured.height;
        box = (cui_box){.width = fmaxf(20 * scale, measured.width + 8 * scale + 2 * border),
                        .height = (style && style->typography ? line + 4 * scale : 16 * scale) +
                                  2 * border,
                        .fixed_width = true,
                        .fixed_height = true,
                        .align_x = CUI_ALIGN_CENTER,
                        .align_y = CUI_ALIGN_CENTER,
                        .background = options.outline ? theme->background : theme->muted_background,
                        .border = theme->border,
                        .border_width = border,
                        .radius = theme->radius * .5f};
    }
    return box;
}

bool cui_kbd_measure_label(cui_context *ui, const cui_theme *theme, cui_str label,
                           cui_kbd_options options, const cui_kbd_style *style, bool literal,
                           cui_text_defaults_v2 defaults, float available, float *preferred,
                           float *height) {
    if (options.plain)
        style = NULL;
    const cui_typography_token *custom_type = style ? style->typography : NULL;
    const cui_typography_token type =
        kbd_type(theme, literal, options.plain, defaults, custom_type);
    if (!cui_typography_token_valid(type))
        return false;
    const cui_box box = kbd_box(ui, theme, label, options, style, literal, type);
    if (box.width_percent)
        return false;
    const float padding_x = box.custom_padding
                                ? truncf(box.padding_edges.left) + truncf(box.padding_edges.right)
                                : 2 * truncf(box.padding);
    const bool paragraph = custom_type || (style && style->text_paint);
    if (preferred) {
        if (box.width < 0)
            return false;
        float content = box.width;
        if (box.width == 0 && !box.fixed_width) {
            if (label.length &&
                !(paragraph
                      ? cui_core_preferred_paragraph_width(ui, label, type.size, type.line_height,
                                                           type.style, type.wrap, &content)
                      : cui_core_preferred_wrapped_text_width(
                            ui, label, type.size, type.line_height, type.style, &content)))
                return false;
            content += padding_x;
        }
        *preferred = box.max_width > 0 ? fminf(content, box.max_width) : content;
    }
    if (height) {
        if (box.height_percent || box.height < 0)
            return false;
        *height = box.height;
        if (box.height == 0 && !box.fixed_height) {
            float width = box.width > 0 || box.fixed_width ? box.width : available;
            if (box.max_width > 0)
                width = fminf(width, box.max_width);
            width = fmaxf(FLT_MIN, width - padding_x);
            if (label.length &&
                !(paragraph
                      ? cui_core_measure_paragraph_height(
                            ui, label, type.size, type.line_height, type.style,
                            type.wrap ? CUI_TEXT_WRAP_WORDS : CUI_TEXT_WRAP_NONE, width, height)
                      : cui_core_measure_wrapped_text_height(ui, label, type.size, type.line_height,
                                                             type.style, width, height)))
                return false;
            *height += box.custom_padding
                           ? truncf(box.padding_edges.top) + truncf(box.padding_edges.bottom)
                           : 2 * truncf(box.padding);
        }
    }
    return (!preferred || isfinite(*preferred)) && (!height || isfinite(*height));
}

static bool kbd_draw_label(cui_context *ui, cui_id id, const cui_theme *theme, cui_str label,
                           cui_kbd_options options, const cui_kbd_style *style, bool literal) {
    cui_text_defaults_v2 defaults = {0};
    if (options.plain) {
        style = NULL;
        defaults = cui_get_text_defaults_v2(ui);
    }
    const cui_typography_token *custom_type = style ? style->typography : NULL;
    const cui_text_paint *custom_paint = style ? style->text_paint : NULL;
    const cui_typography_token type =
        kbd_type(theme, literal, options.plain, defaults, custom_type);
    if (!cui_typography_token_valid(type) ||
        (type.style.letter_spacing && !(cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING)) ||
        (custom_paint && !cui_text_paint_valid(*custom_paint, false)))
        return false;
    const cui_box box = kbd_box(ui, theme, label, options, style, literal, type);
    cui_begin_box(ui, id, box);
    cui_interact(ui, id, CUI_ROLE_LABEL,
                 options.accessible_name.length ? options.accessible_name : label, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_color color = literal || options.plain ? theme->text : theme->muted;
    if (defaults.fields & CUI_TEXT_DEFAULT_COLOR)
        color = defaults.color;
    bool submitted = true;
    if (label.length) {
        if (custom_paint)
            submitted = cui_typography_text_painted(ui, label, type, *custom_paint);
        else if (custom_type)
            submitted = cui_typography_text(ui, label, type, color);
        else if (type.style.letter_spacing)
            submitted = cui_text_paragraph_colored(ui, label, type.size, color, type.line_height,
                                                   type.style, true, NULL, 0);
        else
            cui_text_ex(ui, label, type.size, color, type.line_height, type.style);
    }
    cui_end_box(ui);
    return submitted;
}

bool cui_kbd_styled(cui_context *ui, cui_id id, const cui_theme *theme, cui_kbd_stroke stroke,
                    cui_kbd_options options, const cui_kbd_style *style) {
    char text[CUI_KBD_TEXT_CAPACITY];
    if (!kbd_ready(ui, id, theme) || options.accessible_name.length > CUI_KBD_NAME_MAX_BYTES ||
        !cui_kbd_line_valid(options.accessible_name) ||
        cui_kbd_format_stroke(stroke, options.mac_symbols, text, sizeof text) == SIZE_MAX)
        return false;
    return kbd_draw_label(ui, id, theme, cui_string(text), options, style, false);
}

bool cui_kbd_label_styled(cui_context *ui, cui_id id, const cui_theme *theme, cui_str label,
                          const cui_kbd_style *style) {
    if (!kbd_ready(ui, id, theme) || !cui_text_line_source_valid((cui_text_line_source){
                                         .paragraph = label, .byte_end = label.length}))
        return false;
    return kbd_draw_label(ui, id, theme, label, (cui_kbd_options){0}, style, true);
}

bool cui_kbd_ex(cui_context *ui, cui_id id, const cui_theme *theme, cui_kbd_stroke stroke,
                cui_kbd_options options) {
    return cui_kbd_styled(ui, id, theme, stroke, options, NULL);
}
