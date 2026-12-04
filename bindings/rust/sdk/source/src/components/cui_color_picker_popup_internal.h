/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLOR_PICKER_POPUP_INTERNAL_H
#define CUI_COLOR_PICKER_POPUP_INTERNAL_H
#include "cui/cui_color_picker_popup.h"

typedef struct {
    bool round_bytes;
    bool inline_popup;
} cui_color_picker_popup_policy;

bool cui_color_picker_popup_preferred_height(cui_context *, const cui_theme *, cui_str name,
                                             cui_color_hsla_value, cui_color_picker_popup_options,
                                             bool round_bytes, cui_text_defaults_v2, float *);

cui_color_picker_popup_result
cui_color_picker_popup_private(cui_context *, cui_id, const cui_theme *, cui_str,
                               cui_color_picker_popup_state *, cui_color_picker_popup_options,
                               cui_color_picker_popup_handler, cui_color_picker_popup_policy);
#endif
