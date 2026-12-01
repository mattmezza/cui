/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLOR_PICKER_POPUP_INTERNAL_H
#define CUI_COLOR_PICKER_POPUP_INTERNAL_H
#include "cui/cui_color_picker_popup.h"

typedef struct {
    bool round_bytes;
    bool inline_popup;
} cui_color_picker_popup_policy;

cui_color_picker_popup_result
cui_color_picker_popup_private(cui_context *, cui_id, const cui_theme *, cui_str,
                               cui_color_picker_popup_state *, cui_color_picker_popup_options,
                               cui_color_picker_popup_handler, cui_color_picker_popup_policy);
#endif
