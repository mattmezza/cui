/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_PAINT_INTERNAL_H
#define CUI_PICKER_PAINT_INTERNAL_H
#include "cui/cui_picker.h"
#include "cui/cui_scroll.h"

typedef struct {
    const cui_scrollbar_style *style;
    bool responsive, inline_popup;
} cui_picker_popup_view;

static inline bool cui_picker_inline_passive(cui_context *ui, cui_picker_popup_view view) {
    return view.inline_popup && cui_frame_is_submitting(ui) && !cui_frame_sequence(ui) &&
           cui_last_error(ui) == CUI_OK;
}
typedef struct {
    cui_size content;
    cui_scroll_options scroll;
    float minimum_height, gutter;
    bool usable, overflow;
} cui_picker_popup_layout;
typedef struct {
    cui_scroll_state *state;
    cui_scroll_options options;
    cui_id body;
} cui_picker_popup_scope;

cui_picker_popup_layout cui_picker_popup_resolve(const cui_theme *, cui_date_picker_options *,
                                                 cui_picker_popup_view, float minimum_width,
                                                 float extra_height);
bool cui_picker_popup_begin(cui_context *, cui_id trigger, const cui_theme *, cui_overlay *,
                            cui_str, cui_rect viewport, cui_picker_popup_layout, bool watch_anchor,
                            bool was_open, cui_picker_popup_scope *);
void cui_picker_popup_end(cui_context *, const cui_theme *, cui_picker_popup_scope *);
void cui_picker_popup_viewport_reason(cui_picker_popup_trace *, bool disabled_by_viewport);
float cui_picker_calendar_month_width(cui_calendar_options);
float cui_picker_calendar_height(const cui_theme *, cui_calendar_options, cui_calendar_view);
float cui_picker_color_content_width(float requested);
bool cui_picker_color_preferred_height(cui_context *, const cui_theme *, cui_color,
                                       cui_color_picker_options, float *);
bool cui_picker_date_picker_styled(cui_context *, cui_id, const cui_theme *, cui_str,
                                   cui_date_picker_state *, cui_date_selection *,
                                   cui_date_picker_options, cui_date_picker_calendar_options,
                                   cui_picker_trigger_format *, cui_date_picker_presentation_v1,
                                   bool track_anchor, cui_picker_popup_view,
                                   cui_picker_popup_trace *);
cui_str cui_picker_date_caption(cui_date_selection, cui_date_picker_options, cui_str formatted,
                                char text[200]);
void cui_picker_paint_date_button(cui_context *, cui_id, const cui_theme *, cui_str label,
                                  float width, bool disabled, bool clear,
                                  cui_date_picker_presentation_v1);
void cui_picker_watch_date_anchor(cui_context *, cui_id trigger, cui_rect previous);
typedef struct {
    cui_size size;
    cui_text_style style;
    float font, line_height, number_width, period_width, separator_width;
} cui_picker_time_presentation;

cui_picker_time_presentation cui_picker_time_prepare(cui_context *, const cui_theme *,
                                                     cui_time_options, cui_text_defaults_v2);
void cui_picker_time_paint_prepared(cui_context *, cui_id, const cui_theme *, const cui_time *,
                                    cui_time_options, const cui_picker_time_presentation *);
void cui_picker_time_paint(cui_context *, cui_id, const cui_theme *, const cui_time *,
                           cui_time_options);
bool cui_picker_time_preferred_width(cui_context *, const cui_theme *, cui_time_options,
                                     cui_text_defaults_v2, float *);
bool cui_picker_time_preferred_height(cui_context *, const cui_theme *, cui_time, cui_time_options,
                                      cui_text_defaults_v2, float *);
void cui_picker_actions_paint(cui_context *, cui_id, const cui_theme *, cui_calendar_state *,
                              cui_date_selection *, cui_calendar_options,
                              cui_calendar_presentation_options);
#endif
