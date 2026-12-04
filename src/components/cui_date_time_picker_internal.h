/* SPDX-License-Identifier: MIT */
#ifndef CUI_DATE_TIME_PICKER_INTERNAL_H
#define CUI_DATE_TIME_PICKER_INTERNAL_H
#include "cui/cui_date_time_picker.h"

cui_str cui_picker_date_time_caption(cui_date_time_value, cui_date_time_picker_options,
                                     cui_str formatted, char text[240]);
cui_date_time_picker_present_result cui_picker_date_time_present_scrollable(
    cui_context *, cui_id, const cui_theme *, cui_str, cui_date_time_picker_state *,
    cui_date_time_value *, cui_date_time_picker_options, cui_date_picker_presentation_v1,
    const cui_scrollbar_style *, bool inline_popup, cui_date_time_picker_handlers);
#endif
