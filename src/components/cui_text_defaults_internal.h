/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_DEFAULTS_INTERNAL_H
#define CUI_TEXT_DEFAULTS_INTERNAL_H
#include "cui/cui.h"

static inline cui_text_style cui_text_style_with_defaults(cui_text_style style,
                                                          cui_text_style defaults) {
    if (!style.family)
        style.family = defaults.family;
    if (style.weight == CUI_TEXT_WEIGHT_NORMAL)
        style.weight = defaults.weight;
    style.italic |= defaults.italic;
    style.monospace |= defaults.monospace;
    if (!style.letter_spacing)
        style.letter_spacing = defaults.letter_spacing;
    return style;
}

static inline bool cui_text_style_matches(cui_text_style a, cui_text_style b) {
    return a.family == b.family && a.weight == b.weight && a.italic == b.italic &&
           a.monospace == b.monospace && a.letter_spacing == b.letter_spacing;
}

/* Apply line height after the component chooses its final size and face. */
static inline float cui_text_default_line_height(cui_context *ui, cui_text_defaults_v2 defaults,
                                                 float size, cui_text_style style, float preset) {
    if (!(defaults.fields & CUI_TEXT_DEFAULT_LINE_HEIGHT))
        return preset;
    if (defaults.line_height > 0)
        return defaults.line_height;
    cui_font_metrics font;
    float natural = cui_measure_font_metrics(ui, size, style, &font)
                        ? font.line_height
                        : cui_measure_text_ex(ui, cui_string("Mg"), size, style).height;
    return natural > 0 && natural <= 65535 ? natural : preset;
}

typedef struct {
    float size, line_height;
    cui_text_style style;
} cui_control_label_type;

static inline float cui_control_label_line_extent(cui_context *ui, cui_control_label_type type) {
    if (type.line_height > 0)
        return type.line_height;
    cui_font_metrics metrics;
    return cui_measure_font_metrics(ui, type.size, type.style, &metrics)
               ? metrics.line_height
               : cui_measure_text_ex(ui, cui_string("Mg"), type.size, type.style).height;
}

static inline cui_control_label_type cui_control_label_typography(cui_context *ui,
                                                                  cui_text_defaults_v2 defaults,
                                                                  float size, float line_height,
                                                                  bool inherit_size) {
    if (inherit_size && defaults.font_size > 0) {
        if (size > 0)
            line_height *= defaults.font_size / size;
        size = defaults.font_size;
    }
    return (cui_control_label_type){.size = size,
                                    .line_height = cui_text_default_line_height(
                                        ui, defaults, size, defaults.style, line_height),
                                    .style = defaults.style};
}

static inline cui_control_label_type cui_data_table_typography_internal(cui_context *ui,
                                                                        float size) {
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (!(defaults.fields & ~CUI_TEXT_DEFAULT_COLOR))
        return (cui_control_label_type){0};
    return cui_control_label_typography(ui, defaults, size, 0, true);
}

static inline void cui_data_table_text_internal(cui_context *ui, cui_str text, float size,
                                                cui_color tint, cui_control_label_type type) {
    if (type.size > 0)
        cui_text_line(ui, text, type.size, tint, type.line_height, type.style);
    else
        cui_text(ui, text, size, tint);
}
#endif
