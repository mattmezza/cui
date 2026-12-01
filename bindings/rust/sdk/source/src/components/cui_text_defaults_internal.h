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
#endif
