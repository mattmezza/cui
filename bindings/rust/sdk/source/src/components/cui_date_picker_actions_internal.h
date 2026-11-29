/* SPDX-License-Identifier: MIT */
#ifndef CUI_DATE_PICKER_ACTIONS_INTERNAL_H
#define CUI_DATE_PICKER_ACTIONS_INTERNAL_H
#include "cui/cui_date_picker_actions.h"
#include "cui_picker_paint_internal.h"

cui_date_picker_actions_result
cui_picker_date_actions_styled(cui_context *, cui_id, const cui_theme *, cui_str,
                               cui_date_picker_actions_state *, cui_date_picker_value *,
                               cui_date_picker_actions_options, cui_picker_trigger_format *,
                               cui_date_picker_presentation_v1, bool track_anchor,
                               cui_picker_popup_view, cui_picker_popup_trace *);
#endif
