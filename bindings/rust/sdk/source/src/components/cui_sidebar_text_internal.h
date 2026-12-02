/* SPDX-License-Identifier: MIT */
#ifndef CUI_SIDEBAR_TEXT_INTERNAL_H
#define CUI_SIDEBAR_TEXT_INTERNAL_H
#include "cui_text_defaults_internal.h"
#include <math.h>

/* The default Sidebar density is kept when a scope only supplies color. */
static inline cui_control_label_type cui_sidebar_label_typography(cui_context *ui,
                                                                  cui_text_defaults_v2 defaults,
                                                                  float size) {
    if (!(defaults.fields & ~CUI_TEXT_DEFAULT_COLOR))
        return (cui_control_label_type){0};
    cui_control_label_type type = cui_control_label_typography(ui, defaults, size, 0, true);
    type.line_height = fminf(65535, cui_control_label_line_extent(ui, type));
    return type;
}

static inline float cui_sidebar_menu_row_height(cui_control_label_type type, float padding_y) {
    return type.size > 0 ? fmaxf(28, ceilf(fmaxf(type.line_height, 20)) + padding_y) : 28;
}
#endif
