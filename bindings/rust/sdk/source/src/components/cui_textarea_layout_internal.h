/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXTAREA_LAYOUT_INTERNAL_H
#define CUI_TEXTAREA_LAYOUT_INTERNAL_H
#include "cui/cui_textarea.h"

/* Measure committed display at a known width before reducing this frame's input. */
bool cui_textarea_intrinsic_height(cui_context *, const cui_theme *, const cui_edit *,
                                   const cui_textarea_state *, cui_textarea_options,
                                   cui_text_defaults_v2, float parent_width, float *height);
#endif
