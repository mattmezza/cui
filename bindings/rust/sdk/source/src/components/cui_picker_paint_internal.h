/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_PAINT_INTERNAL_H
#define CUI_PICKER_PAINT_INTERNAL_H
#include "cui/cui_picker.h"
bool cui_picker_date_picker_styled(cui_context *, cui_id, const cui_theme *, cui_str,
                                   cui_date_picker_state *, cui_date_selection *,
                                   cui_date_picker_options, cui_date_picker_calendar_options,
                                   cui_picker_trigger_format *, cui_date_picker_presentation_v1,
                                   bool track_anchor, cui_picker_popup_trace *);
void cui_picker_paint_date_button(cui_context *, cui_id, const cui_theme *, cui_str label,
                                  float width, bool disabled, bool clear,
                                  cui_date_picker_presentation_v1);
void cui_picker_watch_date_anchor(cui_context *, cui_id trigger, cui_rect previous);
void cui_picker_time_paint(cui_context *, cui_id, const cui_theme *, const cui_time *,
                           cui_time_options);
void cui_picker_actions_paint(cui_context *, cui_id, const cui_theme *, cui_calendar_state *,
                              cui_date_selection *, cui_calendar_options,
                              cui_calendar_presentation_options);
#endif
