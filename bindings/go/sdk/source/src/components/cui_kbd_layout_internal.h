/* SPDX-License-Identifier: MIT */
#ifndef CUI_KBD_LAYOUT_INTERNAL_H
#define CUI_KBD_LAYOUT_INTERNAL_H
#include "cui/cui_kbd.h"

/* A fixed or fitting keycap has a preferred width. A growing keycap can
 * supply a height once its parent width is known. */
bool cui_kbd_measure_label(cui_context *, const cui_theme *, cui_str, cui_kbd_options,
                           const cui_kbd_style *, bool literal, cui_text_defaults_v2,
                           float available, float *preferred, float *height);
#endif
