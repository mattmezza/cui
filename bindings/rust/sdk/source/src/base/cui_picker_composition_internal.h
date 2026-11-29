/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_COMPOSITION_INTERNAL_H
#define CUI_PICKER_COMPOSITION_INTERNAL_H
#include "cui/cui_date_picker_calendar.h"
typedef enum { CUI_PICKER_ACCEPT_CONTINUE, CUI_PICKER_ACCEPT_STOP } cui_picker_accept_flow;
typedef cui_picker_accept_flow (*cui_picker_accept_visitor)(void *, size_t, cui_date_selection);
typedef struct {
    cui_str pattern;
    char text[2 * CUI_DATE_PATTERN_OUTPUT_LIMIT + sizeof(" / ")];
    size_t length;
} cui_picker_trigger_format;
#define CUI_DATE_RANGE_NUMERIC_SEPARATOR " .. "
enum {
    CUI_DATE_NUMERIC_SEPARATOR_LIMIT = 16,
    CUI_DATE_NUMERIC_CAPACITY = 8 + 2 * CUI_DATE_NUMERIC_SEPARATOR_LIMIT + 1,
    CUI_DATE_RANGE_NUMERIC_CAPACITY = 2 * (CUI_DATE_NUMERIC_CAPACITY - 1) +
        sizeof(CUI_DATE_RANGE_NUMERIC_SEPARATOR)
};
bool cui_picker_date_numeric(cui_str *separator, const cui_date_locale *);
void cui_picker_format_dates(cui_picker_trigger_format *, cui_date first, cui_date last,
                             const cui_date_locale *);
static inline cui_str cui_picker_trigger_text(const cui_picker_trigger_format *format) {
    return format && format->length ? (cui_str){format->text, format->length} : (cui_str){0};
}
typedef struct {
    cui_date_picker_popup_reason reason;
    size_t index;
    bool entry_open;
} cui_picker_popup_trace;
static inline void cui_picker_trace_popup(cui_picker_popup_trace *trace,
                                          cui_date_picker_popup_reason reason, size_t index) {
    if (trace) {
        trace->reason = reason;
        trace->index = index;
    }
}
cui_calendar_result cui_picker_date_reduce_present(cui_context *, cui_id, cui_id, cui_str,
                                                   cui_date_picker_state *, cui_date_selection *,
                                                   cui_date_picker_options,
                                                   cui_date_picker_calendar_options,
                                                   cui_picker_trigger_format *,
                                                   cui_picker_popup_trace *);
/* Private value composition; legacy public factories still reduce+submit/close. */
cui_calendar_result cui_picker_datetime_reduce(cui_context *, cui_id, cui_id,
                                               cui_date_picker_state *, cui_date_selection *,
                                               cui_date_picker_options,
                                               cui_date_picker_calendar_options,
                                               bool *open_after_trigger, cui_picker_accept_visitor,
                                               void *, cui_picker_popup_trace *);
bool cui_picker_time_reduce(cui_context *, cui_id, cui_str, cui_time_state *, cui_time *,
                            cui_time_options);
void cui_picker_time_submit(cui_context *, cui_id, cui_str, cui_time_state *, cui_time *,
                            cui_time_options);
#endif
