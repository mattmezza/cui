/* SPDX-License-Identifier: MIT */
#ifndef CUI_KBD_LAYOUT_INTERNAL_H
#define CUI_KBD_LAYOUT_INTERNAL_H
#include "cui/cui_kbd.h"

/* Content-sized keycap or plain shortcut hint. Parent-dependent keycaps are unknown. */
bool cui_kbd_preferred_width(cui_context *, const cui_theme *, cui_str, cui_kbd_options,
                             const cui_kbd_style *, bool literal, cui_text_defaults_v2, float *);
#endif
